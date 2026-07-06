#ifndef BSP_PWM_H
#define BSP_PWM_H

#include "main.h"


#define PWM_CHANNEL_COUNT 1U
#define PWM_TIM1_CLOCK_HZ 72000000.0f
#define PWM_TIM1_PRESCALER 0U
#define PWM_TIM1_PERIOD 65535U
#define PWM_TIM1_FREQ_HZ (PWM_TIM1_CLOCK_HZ / ((float)(PWM_TIM1_PRESCALER + 1U) * (float)(PWM_TIM1_PERIOD + 1U)))

typedef struct {
    uint32_t timer_period; // TIM1 的 ARR/Period 固定设置值
    float pwm_freq_hz;     // PWM 固定频率，单位 Hz
    float pwm_duty;        // 当前占空比，单位 %，范围 0.0 ~ 100.0
    float duty_min;        // 占空比下限，单位 %，范围 0.0 ~ 100.0
    float duty_max;        // 占空比上限，单位 %，范围 0.0 ~ 100.0
    float DeadTime;        // 死区时长，单位 ns
} PWM_Config_t;

extern PWM_Config_t s_pwm_config[PWM_CHANNEL_COUNT];


// 应用指定 TIM1 通道的 PWM 配置，不改变运行时频率。
void PWM_ApplyConfig(uint32_t channel, const PWM_Config_t *config);

// 启动指定 TIM1 通道的 PWM 主输出和互补输出。
void PWM_Start(uint32_t channel);

// 停止指定 TIM1 通道的 PWM 主输出和互补输出。
void PWM_Stop(uint32_t channel);

void PWM_init(void);

// 停止所有已配置的 TIM1 PWM 通道。
void PWM_StopAll(void);

// 设置指定 TIM1 通道的占空比，单位 %，并按 duty_min/duty_max 限幅。
void PWM_SetDuty(uint32_t channel, float duty);

// 兼容旧语义：设置指定 TIM1 通道的占空比，单位 %。
void PWM_SetPhaseDuty(uint32_t channel, float duty);

// 显式设置 TIM1 死区时长，单位 ns。
void PWM_SetDeadTime(float dead_time_ns);

// 立即强制关闭指定 TIM1 PWM 通道。
void PWM_ForceOff(uint32_t channel);

// 立即强制关闭所有已配置的 TIM1 PWM 通道。
void PWM_ForceOffAll(void);

#endif // BSP_PWM_H
