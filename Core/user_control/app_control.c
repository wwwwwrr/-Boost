#include "app_control.h"
#include "pid.h"
#include "tim.h"
#include "bsp_pwm.h"
#include "Key.h"

#define APP_KEY_TASK_PERIOD_MS      10U
#define APP_PRINT_TASK_PERIOD_MS    200U
#define APP_SOFT_START_STEP_V       0.001f

static volatile uint8_t cmd_start;
static volatile uint8_t cmd_stop;
static volatile uint8_t cmd_clear_fault;

static PowerControl_t power_ctrl;
ADC_Control_Data_t adc_ctrl_data;

static float APP_MinFloat(float a, float b)
{
    if (a < b) {
        return a;
    }

    return b;
}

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

static void APP_ResetControlData(void)
{
    power_ctrl.state = SYS_IDLE;
    power_ctrl.mode = POWER_MODE_CV;
    power_ctrl.fault_flags = FAULT_NONE;
    power_ctrl.vref_now = 0.0f;
    power_ctrl.duty_cv = 0.0f;
    power_ctrl.duty_cc = 0.0f;
    power_ctrl.duty_total = 0.0f;
    power_ctrl.duty_a = 0.0f;
    power_ctrl.duty_b = 0.0f;
    power_ctrl.duty_c = 0.0f;
}

static void APP_SoftStartReset(void)
{
    power_ctrl.vref_now = 0.0f;
    power_ctrl.duty_cv = 0.0f;
    power_ctrl.duty_cc = 0.0f;
    power_ctrl.duty_total = 0.0f;
    power_ctrl.duty_a = 0.0f;
    power_ctrl.duty_b = 0.0f;
    power_ctrl.duty_c = 0.0f;
    PID_ResetAll();
}

static void APP_SoftStartUpdate(void)
{
    power_ctrl.vref_now += APP_SOFT_START_STEP_V;

    if (power_ctrl.vref_now >= APP_CONFIG_VOUT_SET_DEFAULT) {
        power_ctrl.vref_now = APP_CONFIG_VOUT_SET_DEFAULT;
        power_ctrl.state = SYS_RUN;
    }
}

static void APP_PowerLoopUpdate(void)
{
    float v_err;
    float i_err;
    float duty_total;

    v_err = power_ctrl.vref_now - adc_ctrl_data.uout;
    i_err = APP_CONFIG_IOUT_SET_DEFAULT - adc_ctrl_data.iout;

    power_ctrl.duty_cv += PID_VoltageCalculate(v_err);
    power_ctrl.duty_cc += PID_CurrentCalculate(i_err);
    power_ctrl.duty_cv = APP_LimitFloat(power_ctrl.duty_cv,
                                           APP_CONFIG_DUTY_MIN_DEFAULT,
                                           APP_CONFIG_DUTY_MAX_DEFAULT);
    power_ctrl.duty_cc = APP_LimitFloat(power_ctrl.duty_cc,
                                           APP_CONFIG_DUTY_MIN_DEFAULT,
                                           APP_CONFIG_DUTY_MAX_DEFAULT);

    duty_total = APP_MinFloat(power_ctrl.duty_cv, power_ctrl.duty_cc);

    power_ctrl.duty_total = APP_LimitFloat(duty_total,
                                           APP_CONFIG_DUTY_MIN_DEFAULT,
                                           APP_CONFIG_DUTY_MAX_DEFAULT);
}

static void APP_PhaseCurrentLimitUpdate(void)
{
    /*
     * TODO:
     * Add per-phase current limiting/current sharing here.
     * The current STM32F103 version only drives TIM1_CH1.
     */
    power_ctrl.duty_a = power_ctrl.duty_total;
    power_ctrl.duty_b = power_ctrl.duty_total;
    power_ctrl.duty_c = power_ctrl.duty_total;
}

static void APP_PWMUpdate(void)
{
    PWM_SetDuty(TIM_CHANNEL_1, power_ctrl.duty_a);
}

static void APP_StateIdle(void)
{
    HAL_GPIO_WritePin(SHUT_OFF_Port, SHUT_OFF, GPIO_PIN_RESET);
}

static void ADC_ControlUpdate(void)
{
    ADC_FinalData_t adc_data;

    adc_data = ADC_UpdateData();
    adc_ctrl_data.uout = adc_data.uout;
    adc_ctrl_data.iout = adc_data.iout;
    adc_ctrl_data.power = adc_data.power;
    adc_ctrl_data.phase_a = adc_data.phase_a;
}

static void Protection_Check(void)
{
    if (adc_ctrl_data.uout > APP_CONFIG_VOUT_OVP_DEFAULT) {
        power_ctrl.fault_flags = FAULT_OVP;
    }

    /*
     * TODO:
     * Add output over-current, phase over-current, and ADC fault checks.
     * The fast phase-current hardware protection should still shut PWM first.
     */
}

static void APP_StateSoftStart(void)
{
    APP_SoftStartUpdate();
    APP_PowerLoopUpdate();
    APP_PhaseCurrentLimitUpdate();
    APP_PWMUpdate();
}

static void APP_StateRun(void)
{
    APP_PowerLoopUpdate();
    APP_PhaseCurrentLimitUpdate();
    APP_PWMUpdate();
}

static void APP_StateFault(void)
{
    PWM_ForceOffAll();
}

static void APP_SerialPrintTask(void)
{
    PowerControl_t power_snapshot;
    ADC_Control_Data_t adc_snapshot;

    //__disable_irq();
    power_snapshot = power_ctrl;
    adc_snapshot = adc_ctrl_data;
    //__enable_irq();

    printf("state:%u mode:%u fault:0x%08lX uout:%.2fV iout:%.2fA pow:%.2f phaseA:%.2fA duty:%.2f%% vref:%.2fV\r\n",
           (unsigned int)power_snapshot.state,
           (unsigned int)power_snapshot.mode,
           (unsigned long)power_snapshot.fault_flags,
           adc_snapshot.uout,
           adc_snapshot.iout,
           adc_snapshot.power,
           adc_snapshot.phase_a,
           power_snapshot.duty_total,
           power_snapshot.vref_now);
}

void APP_ControlInit(void)
{
    cmd_start = 0U;
    cmd_stop = 0U;
    cmd_clear_fault = 0U;

    APP_ResetControlData();

    PID_ControlInit();
    ADC_Start();

    PWM_init();
    //PWM_ForceOffAll();

    if (HAL_TIM_OC_Start_IT(&htim2, TIM_CHANNEL_1) != HAL_OK) {
        Error_Handler();
    }

    if (HAL_TIM_Base_Start_IT(&htim3) != HAL_OK) {
        Error_Handler();
    }
}

void APP_ControlStart(void)
{
    cmd_start = 1U;
}

void APP_ControlStop(void)
{
    cmd_stop = 1U;
}

void APP_ControlClearFault(void)
{
    cmd_clear_fault = 1U;
}

const PowerControl_t *APP_ControlGet(void)
{
    return &power_ctrl;
}

static void Control_HandleCommand(void)
{
    if (cmd_stop) {
        cmd_stop = 0U;
        cmd_start = 0U;
        PWM_StopAll();
        APP_SoftStartReset();
        power_ctrl.state = SYS_IDLE;
        return;
    }

    if (cmd_clear_fault) {
        cmd_clear_fault = 0U;

        if (power_ctrl.state == SYS_FAULT) {
            power_ctrl.fault_flags = FAULT_NONE;
            APP_SoftStartReset();
            power_ctrl.state = SYS_IDLE;
        }
        return;
    }

    if (cmd_start) {
        cmd_start = 0U;

        if (power_ctrl.state == SYS_IDLE) {
            APP_SoftStartReset();
            PWM_SetDuty(TIM_CHANNEL_1, 0.0f);
            PWM_Start(TIM_CHANNEL_1);
            power_ctrl.state = SYS_SOFT_START;
        }
    }
}

static void Control_StateMachine(void)
{
    switch (power_ctrl.state) {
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
            APP_StateFault();
            break;
    }
}

void Control_10k_IRQHandler(void)
{
    Control_HandleCommand();

    ADC_ControlUpdate();
    Protection_Check();

    if (power_ctrl.fault_flags != FAULT_NONE) {
        PWM_ForceOffAll();
        power_ctrl.state = SYS_FAULT;
        return;
    }

    Control_StateMachine();
}

void APP_ControlTask(void)
{
    static uint32_t key_task_tick;
    static uint32_t print_task_tick;
    uint32_t now_tick;

    now_tick = HAL_GetTick();
    if ((now_tick - key_task_tick) >= APP_KEY_TASK_PERIOD_MS) {
        key_task_tick = now_tick;
        Key_Task_10ms();
    }

    if ((now_tick - print_task_tick) >= APP_PRINT_TASK_PERIOD_MS) {
        print_task_tick = now_tick;
        APP_SerialPrintTask();
    }

    /* TODO: Add serial command processing and OLED refresh here. */
}
