#ifndef __APP_CONTROL_H__
#define __APP_CONTROL_H__

#ifdef __cplusplus
extern "C" {
#endif

#include "main.h"
#include "bsp_adc.h"
#include "app_config.h"

typedef struct {
    SystemState_t state;
    PowerMode_t mode;
    FaultFlag_t fault_flags;

    float vref_now;
    float duty_cv;
    float duty_cc;
    float duty_total;

    float duty_a;
    float duty_b;
    float duty_c;
} PowerControl_t;

typedef struct {
    float uout;
    float iout;
    float power;
    float phase_a;
} ADC_Control_Data_t;

void APP_ControlInit(void);
void APP_ControlTask(void);

void Control_10k_IRQHandler(void);

void APP_ControlStart(void);
void APP_ControlStop(void);
void APP_ControlClearFault(void);

const PowerControl_t *APP_ControlGet(void);

#ifdef __cplusplus
}
#endif

#endif
