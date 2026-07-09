#include "bsp_pwm.h"
#include "tim.h"



static const uint32_t s_pwm_channel[PWM_CHANNEL_COUNT] = {
    TIM_CHANNEL_1,
};

PWM_Config_t s_pwm_config[PWM_CHANNEL_COUNT] = {
    {PWM_TIM1_PERIOD, PWM_TIM1_FREQ_HZ, 00.0f, 0.0f, 100.0f, 0.0f},
};

// 根据 TIM_CHANNEL_x 查找内部配置下标。
static uint8_t PWM_ChannelToIndex(uint32_t channel, uint8_t *pwm_index)
{
    uint8_t index;

    for (index = 0U; index < PWM_CHANNEL_COUNT; index++) {
        if (s_pwm_channel[index] == channel) {
            if (pwm_index != NULL) {
                *pwm_index = index;
            }
            return 1U;
        }
    }

    return 0U;
}

// 判断指定 TIM1 通道是否支持互补输出。
static uint8_t PWM_ChannelHasComplementary(uint32_t channel)
{
    if ((channel == TIM_CHANNEL_1) ||
        (channel == TIM_CHANNEL_2) ||
        (channel == TIM_CHANNEL_3)) {
        return 1U;
    }

    return 0U;
}

// 将浮点数限制在指定范围内。
static float PWM_ClampFloat(float value, float min, float max)
{
    if (value != value) {
        return min;
    }
    if (value < min) {
        return min;
    }
    if (value > max) {
        return max;
    }
    return value;
}

// 将占空比限制为百分比，单位 %，范围 0.0 ~ 100.0。
static float PWM_ClampDutyPercent(float duty)
{
    return PWM_ClampFloat(duty, 0.0f, 100.0f);
}



// 根据百分比占空比计算 CCR 值。
static uint32_t PWM_DutyPercentToPulse(float duty_percent)
{
    
    uint32_t pulse;
    pulse = (uint32_t)((((float)(PWM_TIM1_PERIOD + 1U) * duty_percent) / 100.0f) + 0.5f);

    if (pulse > PWM_TIM1_PERIOD) {
        pulse = PWM_TIM1_PERIOD;
    }

    return pulse;
}

// 将死区时长 ns 转换为 STM32F1 TIM1 的 BDTR.DTG 编码。
static uint32_t PWM_DeadTimeNsToRegister(float dead_time_ns)
{
    uint32_t ticks;
    uint32_t value;

    dead_time_ns = PWM_ClampFloat(dead_time_ns, 0.0f, 1000000.0f);
    ticks = (uint32_t)((dead_time_ns * PWM_TIM1_CLOCK_HZ / 1000000000.0f) + 0.5f);

    if (ticks <= 127U) {
        return ticks;
    }
    if (ticks <= 254U) {
        value = (ticks + 1U) / 2U;
        if (value < 64U) {
            value = 64U;
        }
        return 0x80U | (value - 64U);
    }
    if (ticks <= 504U) {
        value = (ticks + 7U) / 8U;
        if (value < 32U) {
            value = 32U;
        }
        return 0xC0U | (value - 32U);
    }
    if (ticks <= 1008U) {
        value = (ticks + 15U) / 16U;
        if (value < 32U) {
            value = 32U;
        }
        return 0xE0U | (value - 32U);
    }

    return 0xFFU;
}

// 设置指定 TIM1 通道的占空比，输入单位为 %，并按上下限限幅。
static void PWM_SetDutyByChannel(uint32_t channel, float duty_percent)
{
    uint8_t pwm_index;

    if (PWM_ChannelToIndex(channel, &pwm_index) == 0U) {
        return;
    }

    //duty_percent = PWM_ClampDutyPercent(duty_percent);
    duty_percent = PWM_ClampFloat(duty_percent,
                                  s_pwm_config[pwm_index].duty_min,
                                  s_pwm_config[pwm_index].duty_max);

    s_pwm_config[pwm_index].pwm_duty = duty_percent;
    __HAL_TIM_SET_COMPARE(&htim1, channel, PWM_DutyPercentToPulse(duty_percent));
}

// 应用指定 TIM1 通道的 PWM 配置，不改变运行时频率。
void PWM_ApplyConfig(uint32_t channel, const PWM_Config_t *config)
{
    uint8_t pwm_index;

    if ((config == NULL) || (PWM_ChannelToIndex(channel, &pwm_index) == 0U)) {
        return;
    }

    s_pwm_config[pwm_index] = *config;
    if (s_pwm_config[pwm_index].timer_period == 0U) {
        s_pwm_config[pwm_index].timer_period = PWM_TIM1_PERIOD;
    }
    if (s_pwm_config[pwm_index].pwm_freq_hz <= 0.0f) {
        s_pwm_config[pwm_index].pwm_freq_hz = PWM_TIM1_FREQ_HZ;
    }

    PWM_SetDutyByChannel(channel, s_pwm_config[pwm_index].pwm_duty);
    //PWM_SetDeadTime(s_pwm_config[pwm_index].DeadTime);

}

// 启动指定 TIM1 通道的 PWM 主输出和互补输出。
void PWM_Start(uint32_t channel)
{
    uint8_t pwm_index;

    if (PWM_ChannelToIndex(channel, &pwm_index) == 0U) {
        return;
    }

    PWM_SetDutyByChannel(channel, s_pwm_config[pwm_index].pwm_duty);

    HAL_TIM_PWM_Start(&htim1, channel);
    if (PWM_ChannelHasComplementary(channel) != 0U) {
        HAL_TIMEx_PWMN_Start(&htim1, channel);
    }
    __HAL_TIM_MOE_ENABLE(&htim1);
    //使占空比在下一个周期生效
    __HAL_TIM_ENABLE_OCxPRELOAD(&htim1, TIM_CHANNEL_1);
    // __HAL_TIM_ENABLE_OCxPRELOAD(&htim1, TIM_CHANNEL_2);
    // __HAL_TIM_ENABLE_OCxPRELOAD(&htim1, TIM_CHANNEL_3);
}

//PWM 初始化函数，应用所有已配置的 TIM1 PWM 通道设置。
void PWM_init(void)
{
    uint8_t pwm_index;

    for (pwm_index = 0U; pwm_index < PWM_CHANNEL_COUNT; pwm_index++) {
        PWM_ApplyConfig(s_pwm_channel[pwm_index], &s_pwm_config[pwm_index]);
    }
}





// 停止指定 TIM1 通道的 PWM 主输出和互补输出。
void PWM_Stop(uint32_t channel)
{
    if (PWM_ChannelToIndex(channel, NULL) == 0U) {
        return;
    }

    if (PWM_ChannelHasComplementary(channel) != 0U) {
        HAL_TIMEx_PWMN_Stop(&htim1, channel);
    }
    HAL_TIM_PWM_Stop(&htim1, channel);
}

// 停止所有已配置的 TIM1 PWM 通道。
void PWM_StopAll(void)
{
    uint8_t pwm_index;

    for (pwm_index = 0U; pwm_index < PWM_CHANNEL_COUNT; pwm_index++) {
        PWM_Stop(s_pwm_channel[pwm_index]);
    }

    __HAL_TIM_MOE_DISABLE_UNCONDITIONALLY(&htim1);
}

// 设置指定 TIM1 通道的占空比，单位 %，并按 duty_min/duty_max 限幅。
void PWM_SetDuty(uint32_t channel, float duty)
{
    PWM_SetDutyByChannel(channel, duty);
}

// 兼容旧语义：设置指定 TIM1 通道的占空比，单位 %。
void PWM_SetPhaseDuty(uint32_t channel, float duty)
{
    PWM_SetDuty(channel, duty);
}

// 显式设置 TIM1 死区时长，单位 ns。
void PWM_SetDeadTime(float dead_time_ns)
{
    uint8_t pwm_index;
    uint32_t dead_time_raw = PWM_DeadTimeNsToRegister(dead_time_ns);

    for (pwm_index = 0U; pwm_index < PWM_CHANNEL_COUNT; pwm_index++) {
        s_pwm_config[pwm_index].DeadTime = dead_time_ns;
    }

    MODIFY_REG(htim1.Instance->BDTR, TIM_BDTR_DTG, dead_time_raw);
}

// 立即强制关闭指定 TIM1 PWM 通道。
void PWM_ForceOff(uint32_t channel)
{
    if (PWM_ChannelToIndex(channel, NULL) == 0U) {
        return;
    }

    __HAL_TIM_SET_COMPARE(&htim1, channel, 0U);
    PWM_Stop(channel);
}

// 立即强制关闭所有已配置的 TIM1 PWM 通道。
void  PWM_ForceOffAll(void)
{
    uint8_t pwm_index;

    for (pwm_index = 0U; pwm_index < PWM_CHANNEL_COUNT; pwm_index++) {
        PWM_ForceOff(s_pwm_channel[pwm_index]);
    }

    __HAL_TIM_MOE_DISABLE_UNCONDITIONALLY(&htim1);
}
