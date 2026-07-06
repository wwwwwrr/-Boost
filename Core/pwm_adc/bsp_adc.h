#ifndef BSP_ADC_H
#define BSP_ADC_H

#include "main.h"
#include "adc.h"

// ADC 参考电压与满量程计数，STM32F103 12 位 ADC 为 0~4095。
#define BSP_ADC_REF_VOLTAGE        3.3f
#define BSP_ADC_FULL_SCALE         4096.0f

// VOUT = Vadc_uout * 26。
#define BSP_ADC_UOUT_GAIN          26.0f

// Vpow = Vadc_pow * 5。
#define BSP_ADC_POW_GAIN           5.0f

// 电流采样电阻，原理图中 IOUT 和相电流采样电阻均为 5mΩ。
#define BSP_ADC_CURRENT_RSENSE     0.005f

// Iout = Vadc_iout * 20。
#define BSP_ADC_IOUT_GAIN          (1.0f / (10.0f * BSP_ADC_CURRENT_RSENSE))

// Vadc_adca = VREF + 25 * Ia * 0.005，VREF = 1.1V。
// Ia = (Vadc_adca - VREF) * 8。
#define BSP_ADC_PHASE_VREF         1.1f
#define BSP_ADC_PHASE_GAIN         (1.0f / (25.0f * BSP_ADC_CURRENT_RSENSE))

typedef enum {
    ADC_UOUT = 0,
    ADC_IOUT,
    ADC_POW,
    ADC_A
} ADC_channel;

typedef struct {
    uint16_t raw;       // ADC 原始值
    float adc_voltage;  // ADC 引脚电压，单位 V
    float voltage;      // 换算后的实际电压，单位 V
    float current;      // 换算后的实际电流，单位 A
} ADC_ChannelData_t;

typedef struct {
    ADC_ChannelData_t uout;     // 输出电压通道
    ADC_ChannelData_t iout;     // 输出电流通道
    ADC_ChannelData_t power;    // 电源输入/功率相关电压通道
    ADC_ChannelData_t phase_a;  // A 相电感电流通道
} ADC_Data_t;

typedef struct {
    float uout;     // 输出电压，单位 V
    float iout;     // 输出电流，单位 A
    float power;    // 电源输入/功率相关电压，单位 V
    float phase_a;  // A 相电感电流，单位 A
} ADC_FinalData_t;

// 更新 ADC 数据，并返回当前最终换算值。
const ADC_FinalData_t *ADC_UpdateData(void);

// 获取当前 ADC 通道详细数据，包含 raw、ADC 引脚电压和最终换算值。
const ADC_Data_t *ADC_GetData(void);

// 获取上一时刻最终换算值。
const ADC_FinalData_t *ADC_GetLastValueData(void);

void ADC_Start(void);
void ADC_Stop(void);
void ADC_TIM_CC_IRQHandler(TIM_HandleTypeDef *htim);

#endif // BSP_ADC_H
