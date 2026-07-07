#include "app_control.h"
#include "bsp_pwm.h"
#include "Key.h"
#include "pid.h"
#include "tim.h"
// 中速任务周期，单位 ms，用于启动/停止/清故障等状态管理。
#define APP_MEDIUM_TASK_PERIOD_MS 10U

// 慢速任务周期，单位 ms，用于 OLED 显示和串口打印等低实时性任务。
#define APP_SLOW_TASK_PERIOD_MS   200U

// 电源控制运行状态数据。
static PowerControl_t s_power_ctrl;

// 启动请求标志，由 APP_ControlStart 置位。
static uint8_t s_start_cmd;

// 停止请求标志，由 APP_ControlStop 置位。
static uint8_t s_stop_cmd;

// 清故障请求标志，由 APP_ControlClearFault 置位。
static uint8_t s_clear_fault_cmd;

// 上一次执行中速任务的 HAL tick 时间。
static uint32_t s_last_medium_tick;

// 上一次执行慢速任务的 HAL tick 时间。
static uint32_t s_last_slow_tick;

// TIM3 高实时控制定时器运行标志，避免重复启动或重复关闭。
static uint8_t s_control_timer_running;


static uint32_t s_last_SoftStart_tick;


static const float soft_start_step_per_ms = 0.01f; // 软启动每毫秒增加的目标电压，单位 V/ms。


ADC_Control_Data_t s_adc_ctrl_data;

// 返回两个浮点数中的较小值，用于电压环和电流环占空比仲裁。
static float APP_MinFloat(float a, float b)
{
    if (a < b) {
        return a;
    }

    return b;
}

// 将浮点数限制在指定范围内，防止占空比超过安全上下限。
static float APP_LimitFloat(float value, float min, float max)
{
    if (value < min) {
        return min;
    }

    if (value > max) {
        return max;
    }

    return value;
}

// 启动 TIM3 10kHz 控制定时器中断，用于高实时控制节拍。
static void APP_ControlTimerStart(void)
{
    if (s_control_timer_running == 0U) {
        if (HAL_TIM_Base_Start_IT(&htim3) != HAL_OK) {
            Error_Handler();
        }
        s_control_timer_running = 1U;
    }
}

// 关闭 TIM3 控制定时器中断，故障或停机时停止高实时控制节拍。
static void APP_ControlTimerStop(void)
{
    if (s_control_timer_running != 0U) {
        if (HAL_TIM_Base_Stop_IT(&htim3) != HAL_OK) {
            Error_Handler();
        }
        s_control_timer_running = 0U;
    }
}

// 设置系统状态，统一收口状态切换入口。
static void APP_SetState(SystemState_t state)
{
    s_power_ctrl.state = state;
    if (state == SYS_IDLE) {
        HAL_GPIO_WritePin(SHUT_OFF_Port, SHUT_OFF, GPIO_PIN_RESET);
    }
}

// 清空控制数据，恢复占空比、模式、故障标志等默认值。
static void APP_ResetControlData(void)
{
    s_power_ctrl.mode = POWER_MODE_CV;
    s_power_ctrl.fault_flags = FAULT_NONE;
    s_power_ctrl.vref_now = 0.0f;
    s_power_ctrl.duty_cv = 0.0f;
    s_power_ctrl.duty_cc = 0.0f;
    s_power_ctrl.duty_total = 0.0f;
    s_power_ctrl.duty_a = 0.0f;
    s_power_ctrl.duty_b = 0.0f;
    s_power_ctrl.duty_c = 0.0f;
}

// 复位软启动相关变量，准备从 0 开始爬升目标电压。
static void APP_SoftStartReset(void)
{
    s_power_ctrl.vref_now = 0.0f;
    s_power_ctrl.duty_cv = 0.0f;
    s_power_ctrl.duty_cc = 0.0f;
    s_power_ctrl.duty_total = 0.0f;
    PID_ResetAll();
}

// 软启动更新函数，后续在这里逐步增加 vref_now。
static void APP_SoftStartUpdate(void)
{
    uint32_t now = HAL_GetTick();

    if (now - s_last_medium_tick >= 1) {
        s_last_SoftStart_tick = now;

        s_power_ctrl.vref_now += soft_start_step_per_ms;

        if (s_power_ctrl.vref_now >= APP_CONFIG_VOUT_SET_DEFAULT) {
            s_power_ctrl.vref_now = APP_CONFIG_VOUT_SET_DEFAULT;
            APP_SetState(SYS_RUN);
        }
    }
}

// 判断软启动是否完成，完成后进入正常运行状态。
static uint8_t APP_SoftStartIsDone(void)
{
    /*
     * TODO:
     * return vref_now >= vout_set;
     */
    return 0U;
}

// 电压环/电流环计算入口，后续在这里计算 duty_cv、duty_cc 和 duty_total。
static void APP_PowerLoopUpdate(void)
{
    float v_err;
    float i_err;
    float duty_total;

    // 电压误差 = 软启动当前目标电压 - 实际输出电压。
    v_err = s_power_ctrl.vref_now - s_adc_ctrl_data.uout;

    // 电流误差 = 默认输出电流目标 - 实际输出电流。
    i_err = APP_CONFIG_IOUT_SET_DEFAULT - s_adc_ctrl_data.iout;

    // 电压环 PID 输出恒压占空比，单位 %。
    s_power_ctrl.duty_cv = PID_VoltageCalculate(v_err);

    // 电流环 PID 输出恒流/限流占空比，单位 %。
    s_power_ctrl.duty_cc = PID_CurrentCalculate(i_err);

    // 最终占空比取两者较小值，使电流环可以限制电压环输出。
    duty_total = APP_MinFloat(s_power_ctrl.duty_cv, s_power_ctrl.duty_cc);

    // 对最终占空比做安全限幅。
    s_power_ctrl.duty_total = APP_LimitFloat(duty_total,
                                             APP_CONFIG_DUTY_MIN_DEFAULT,
                                             APP_CONFIG_DUTY_MAX_DEFAULT);
}

// 相电流限流/均流入口，后续在这里修正每一相 duty。
static void APP_PhaseCurrentLimitUpdate(void)
{
    /*
     * TODO:
     * Adjust duty_a/duty_b/duty_c according to phase current.
     */
    s_power_ctrl.duty_a = s_power_ctrl.duty_total;
    s_power_ctrl.duty_b = s_power_ctrl.duty_total;
    s_power_ctrl.duty_c = s_power_ctrl.duty_total;
}

// 将最终 duty 输出到 PWM 模块。
static void APP_PWMUpdate(void)
{
    PWM_SetDuty(TIM_CHANNEL_1, s_power_ctrl.duty_a);
}

// 空闲状态处理：关闭所有 PWM 输出。
static void APP_StateIdle(void)
{
    HAL_GPIO_WritePin(SHUT_OFF_Port, SHUT_OFF, GPIO_PIN_RESET);
    // APP_ControlTimerStop();
    // PWM_StopAll();
}


static void ADC_ControlUpdate(void)
{
    const ADC_FinalData_t *adc_data;

    adc_data = ADC_UpdateData();//adc数据更新
    s_adc_ctrl_data.uout = adc_data->uout;
    s_adc_ctrl_data.iout = adc_data->iout;
    s_adc_ctrl_data.power = adc_data->power;
    s_adc_ctrl_data.phase_a = adc_data->phase_a;

}

// 软启动状态处理：更新软启动、环路(pid)、限流和 PWM。
static void APP_StateSoftStart(void)
{
    ADC_ControlUpdate();//adc数据更新
    APP_SoftStartUpdate();
    APP_PowerLoopUpdate();
    APP_PhaseCurrentLimitUpdate();
    APP_PWMUpdate();

    if (APP_SoftStartIsDone() != 0U) {
        APP_SetState(SYS_RUN);
    }
}

// 正常运行状态处理：执行环路计算、相电流修正和 PWM 更新。
static void APP_StateRun(void)
{
   
    ADC_ControlUpdate();//adc数据更新

    APP_PowerLoopUpdate();
    APP_PhaseCurrentLimitUpdate();
    APP_PWMUpdate();
}

// 故障状态处理：强制关闭 PWM。
static void APP_StateFault(void)
{
    // APP_ControlTimerStop();
    PWM_ForceOffAll();
}

// 初始化控制模块，设置初始状态和任务调度时间基准。
void APP_ControlInit(void)
{
    APP_ResetControlData();
    APP_SetState(SYS_IDLE);
    s_start_cmd = 0U;
    s_stop_cmd = 0U;
    s_clear_fault_cmd = 0U;
    s_control_timer_running = 0U;
    s_last_medium_tick = HAL_GetTick();
    s_last_slow_tick = s_last_medium_tick;
    PID_ControlInit();
    ADC_Start();

    //开启pwm输出
    PWM_init();
    PWM_Start(TIM_CHANNEL_1);// 先启动TIM1通道1的PWM输出，后续加其他通道
    if (HAL_TIM_OC_Start_IT(&htim2, TIM_CHANNEL_1) != HAL_OK)
    {
         Error_Handler();
    }
}

// 控制总任务：Medium/Slow 按 HAL_GetTick 分频运行，Fast 由 TIM3 中断调用。
void APP_ControlTask(void)
{
    uint32_t now = HAL_GetTick();

    if ((now - s_last_medium_tick) >= APP_MEDIUM_TASK_PERIOD_MS) {
        s_last_medium_tick = now;
        APP_ControlMediumTask();
    }

    if ((now - s_last_slow_tick) >= APP_SLOW_TASK_PERIOD_MS) {
        s_last_slow_tick = now;
        APP_ControlSlowTask();
    }
}

// 高实时任务：只执行状态机的实时动作，不放 OLED/printf/Delay。
void APP_ControlFastTask(void)
{
    switch (s_power_ctrl.state) {
        case SYS_IDLE:
            APP_StateIdle();
            break;

        case SYS_SOFT_START:
            APP_StateSoftStart();
            break;

        case SYS_RUN:
            APP_StateRun();
            break;

        case SYS_FAULT:
        default:
            /*
             * 故障状态下 TIM3 会由非高实时流程关闭。
             * 这里避免在 TIM3 中断中 Stop 自己。
             */
            break;
    }
}

// 中速任务：处理启动、停止、清故障等低频状态管理动作。
void APP_ControlMediumTask(void)
{
    uint8_t key_value;

    key_value = KeyScanNoDelay();
    if (key_value == 1U) {
        s_start_cmd = 1U;
    } else if (key_value == 2U) {
        s_stop_cmd = 1U;
    } else if (key_value == 3U) {
        s_clear_fault_cmd = 1U;
    }

    if (s_power_ctrl.state == SYS_FAULT) {
        APP_ControlTimerStop();
    }

    if (s_stop_cmd != 0U) {
        s_stop_cmd = 0U;
        APP_ControlTimerStop();
        PWM_StopAll();
        APP_SoftStartReset();
        APP_SetState(SYS_IDLE);
    }

    if (s_clear_fault_cmd != 0U) {
        s_clear_fault_cmd = 0U;
        if (s_power_ctrl.state == SYS_FAULT) {
            s_power_ctrl.fault_flags = FAULT_NONE;
            APP_SoftStartReset();
            APP_SetState(SYS_IDLE);
        }
    }

    if (s_start_cmd != 0U) {
        s_start_cmd = 0U;
        if (s_power_ctrl.state == SYS_IDLE) {
            APP_SoftStartReset();
            APP_SetState(SYS_SOFT_START);
            APP_ControlTimerStart();
        }
    }
}

// 慢速任务：后续放 OLED 和串口打印，避免影响高实时控制。
void APP_ControlSlowTask(void)
{
    /*
     * TODO:
     * OLED update and UART print belong here.
     * Keep printf/OLED out of APP_ControlFastTask().
     */
    printf("Uout: %.2f V, Iout: %.2f A, Power: %.2f W, Duty: %.2f %%\r\n",
           s_adc_ctrl_data.uout,
           s_adc_ctrl_data.iout,
           s_adc_ctrl_data.power,
           s_power_ctrl.duty_total);
           printf("Phase A Current: %.2f A\r\n", s_adc_ctrl_data.phase_a);
}

// 外部调用该函数请求启动，真正启动动作由中速任务执行。
void APP_ControlStart(void)
{
    s_start_cmd = 1U;
}

// 外部调用该函数请求停止，真正停止动作由中速任务执行。
void APP_ControlStop(void)
{
    s_stop_cmd = 1U;
}

// 外部调用该函数请求清故障，真正清除动作由中速任务执行。
void APP_ControlClearFault(void)
{
    s_clear_fault_cmd = 1U;
}

// 返回当前控制数据指针，用于显示、打印或调试读取。
const PowerControl_t *APP_ControlGet(void)
{
    return &s_power_ctrl;
}
