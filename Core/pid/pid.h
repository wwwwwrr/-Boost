#ifndef __PID_H__
#define __PID_H__

#ifdef __cplusplus
extern "C" {
#endif

#include "main.h"
#include "tim.h"

// PID 运行周期，当前由 TIM3 10kHz 控制定时器决定，单位 s。
#define PID_DT_SEC                  (1.0f / (float)TIM3_CONTROL_FREQ_HZ)

// 电压环 PID 初始参数，后续根据实际波形微调。
#define PID_VOLTAGE_KP_DEFAULT      0.05f
#define PID_VOLTAGE_KI_DEFAULT      0.001f
#define PID_VOLTAGE_KD_DEFAULT      0.0f
#define PID_VOLTAGE_INTEGRAL_MIN   (-100.0f)
#define PID_VOLTAGE_INTEGRAL_MAX   100.0f

// 电流环 PID 初始参数，后续根据实际限流效果微调。
#define PID_CURRENT_KP_DEFAULT      1.0f
#define PID_CURRENT_KI_DEFAULT      0.0f
#define PID_CURRENT_KD_DEFAULT      0.0f
#define PID_CURRENT_INTEGRAL_MIN   (-100.0f)
#define PID_CURRENT_INTEGRAL_MAX   100.0f

typedef struct {
    float kp;              // 比例系数
    float ki;              // 积分系数
    float kd;              // 微分系数，暂时可以设置为 0

    float integral;        // 积分累计值
    float last_err;        // 上一次误差，用于微分项

    float integral_min;    // 积分下限，防止积分饱和
    float integral_max;    // 积分上限，防止积分饱和
} PID_t;

// 初始化指定 PID 控制器。
void PID_Init(PID_t *pid,
              float kp,
              float ki,
              float kd,
              float integral_min,
              float integral_max);

// 清除指定 PID 的积分和上一次误差。
void PID_Reset(PID_t *pid);

// 通用 PID 计算函数，输出不在 PID 内部限幅，由控制层统一限幅占空比。
float PID_Calculate(PID_t *pid, float err);

// 初始化电压环和电流环 PID。
void PID_ControlInit(void);

// 清除电压环和电流环 PID 状态。
void PID_ResetAll(void);

// 电压环 PID，输入为 vref_now - uout。
float PID_VoltageCalculate(float err);

// 电流环 PID，输入为 iout_ref - iout。
float PID_CurrentCalculate(float err);

#ifdef __cplusplus
}
#endif

#endif
