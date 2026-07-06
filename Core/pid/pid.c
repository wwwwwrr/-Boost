#include "pid.h"

// 电压环 PID 独立保存积分和上一次误差。
static PID_t s_voltage_pid;

// 电流环 PID 独立保存积分和上一次误差。
static PID_t s_current_pid;

// 将浮点数限制在指定范围内。
static float PID_LimitFloat(float value, float min, float max)
{
    if (value < min) {
        return min;
    }

    if (value > max) {
        return max;
    }

    return value;
}

void PID_Init(PID_t *pid,
              float kp,
              float ki,
              float kd,
              float integral_min,
              float integral_max)
{
    if (pid == NULL) {
        return;
    }

    pid->kp = kp;
    pid->ki = ki;
    pid->kd = kd;
    pid->integral_min = integral_min;
    pid->integral_max = integral_max;

    PID_Reset(pid);
}

void PID_Reset(PID_t *pid)
{
    if (pid == NULL) {
        return;
    }

    pid->integral = 0.0f;
    pid->last_err = 0.0f;
}

float PID_Calculate(PID_t *pid, float err)
{
    float p_out;
    float i_out;
    float d_out;
    float output;

    if (pid == NULL) {
        return 0.0f;
    }

    p_out = pid->kp * err;

    pid->integral += err * PID_DT_SEC;
    pid->integral = PID_LimitFloat(pid->integral,
                                   pid->integral_min,
                                   pid->integral_max);
    i_out = pid->ki * pid->integral;

    d_out = pid->kd * ((err - pid->last_err) / PID_DT_SEC);
    pid->last_err = err;

    output = p_out + i_out + d_out;

    return output;
}

void PID_ControlInit(void)
{
    PID_Init(&s_voltage_pid,
             PID_VOLTAGE_KP_DEFAULT,
             PID_VOLTAGE_KI_DEFAULT,
             PID_VOLTAGE_KD_DEFAULT,
             PID_VOLTAGE_INTEGRAL_MIN,
             PID_VOLTAGE_INTEGRAL_MAX);

    PID_Init(&s_current_pid,
             PID_CURRENT_KP_DEFAULT,
             PID_CURRENT_KI_DEFAULT,
             PID_CURRENT_KD_DEFAULT,
             PID_CURRENT_INTEGRAL_MIN,
             PID_CURRENT_INTEGRAL_MAX);
}

void PID_ResetAll(void)
{
    PID_Reset(&s_voltage_pid);
    PID_Reset(&s_current_pid);
}

float PID_VoltageCalculate(float err)
{
    return PID_Calculate(&s_voltage_pid, err);
}

float PID_CurrentCalculate(float err)
{
    return PID_Calculate(&s_current_pid, err);
}
