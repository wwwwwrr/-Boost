#ifndef __APP_CONFIG_H__
#define __APP_CONFIG_H__

#ifdef __cplusplus
extern "C" {
#endif

/* Includes ------------------------------------------------------------------*/
#include "main.h"

#define APP_CONFIG_VOUT_SET_DEFAULT  50.0f   //v
#define APP_CONFIG_IOUT_SET_DEFAULT  2.0f    //A
#define APP_CONFIG_VOUT_OVP_DEFAULT  60.0f   //v
#define APP_CONFIG_DUTY_MIN_DEFAULT  0.0f    // 最小占空比，单位 %
#define APP_CONFIG_DUTY_MAX_DEFAULT  50.0f   // 最大占空比，单位 %


//系统状态
typedef enum {
    SYS_IDLE = 0,
    SYS_SOFT_START,
    SYS_RUN,
    SYS_FAULT
} SystemState_t;



//输出处于模式
typedef enum {
    POWER_MODE_CV = 0,   // 恒压
    POWER_MODE_CC        // 恒流
} PowerMode_t;


//故障标志
typedef enum {
    FAULT_NONE      = 0x00000000,
    FAULT_OVP       = 0x00000001,
    FAULT_IOUT_OCP  = 0x00000002,
    FAULT_PHASE_OCP = 0x00000004,
    FAULT_ADC       = 0x00000008
} FaultFlag_t;


typedef struct {
    float vout_set;        // 目标输出电压
    float iout_set;        // 恒流目标电流
    float vout_ovp;        // 输出过压阈值
    float iout_ocp;        // 输出严重过流阈值
    float phase_i_limit;   // 单相电感电流限制

    float duty_min;
    float duty_max;
    float pwm_freq_hz;


    float soft_start_step; // 软启动每周期电压增量
} PowerConfig_t;




#ifdef __cplusplus
}
#endif
#endif 
