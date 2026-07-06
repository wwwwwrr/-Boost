#ifndef __APP_CONTROL_H__
#define __APP_CONTROL_H__

#ifdef __cplusplus
extern "C" {
#endif

/* Includes ------------------------------------------------------------------*/
#include "main.h"
#include "bsp_adc.h"
#include "app_config.h"


typedef struct {
    SystemState_t state;
    PowerMode_t mode;
    FaultFlag_t fault_flags;

    float vref_now;     // 软启动当前目标电压

    float duty_cv;      // 恒压环输出 duty
    float duty_cc;      // 恒流环输出 duty
    float duty_total;   // min(duty_cv, duty_cc)

    float duty_a;
    float duty_b;
    float duty_c;
} PowerControl_t;

typedef struct {
    float uout;     // 输出电压V
    float iout;     // 输出电流A
    float power;    // 电源输入/功率相关电压
    float phase_a;  // A 相电感电流
} ADC_Control_Data_t;



// 初始化控制模块内部状态，系统默认进入空闲状态。
void APP_ControlInit(void);

// 控制模块总调度函数。
void APP_ControlTask(void);

// 高实时控制任务，每次 APP_ControlTask 调用都会执行一次。
void APP_ControlFastTask(void);

// 中速管理任务，当前由 APP_ControlTask 按 10ms 周期调用。
void APP_ControlMediumTask(void);

// 低速人机任务，当前由 APP_ControlTask 按 200ms 周期调用。
void APP_ControlSlowTask(void);

// 请求启动电源控制，实际状态切换在中速任务中执行。
void APP_ControlStart(void);

// 请求停止电源控制，实际状态切换在中速任务中执行。
void APP_ControlStop(void);

// 请求清除故障，只有在故障状态下才会回到空闲状态。
void APP_ControlClearFault(void);

// 获取当前控制状态数据，只读使用，不要在外部直接修改。
const PowerControl_t *APP_ControlGet(void);


#ifdef __cplusplus
}
#endif
#endif 
