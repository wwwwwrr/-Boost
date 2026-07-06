#include "bsp_adc.h"


#define ADC1_DATA_SIZE 3

static uint32_t adc1_data[ADC1_DATA_SIZE] = {0};
static ADC_Data_t s_adc_data;

// 将 ADC 原始值转换成 ADC 引脚电压，单位 V。
static float ADC_RawToVoltage(uint16_t raw)
{
    return ((float)raw * BSP_ADC_REF_VOLTAGE) / BSP_ADC_FULL_SCALE;
}

// 更新电压通道数据：保存 raw、ADC 引脚电压和实际电压。
static void ADC_UpdateVoltageChannel(ADC_ChannelData_t *channel, uint16_t raw, float voltage_gain)
{
    channel->raw = raw;
    channel->adc_voltage = ADC_RawToVoltage(raw);
    channel->voltage = channel->adc_voltage * voltage_gain;
    channel->current = 0.0f;
}

// 更新无偏置电流通道数据，例如 ADC_IOUT。
static void ADC_UpdateIoutChannel(ADC_ChannelData_t *channel, uint16_t raw)
{
    channel->raw = raw;
    channel->adc_voltage = ADC_RawToVoltage(raw);
    channel->voltage = channel->adc_voltage;
    channel->current = channel->adc_voltage * BSP_ADC_IOUT_GAIN;
}

// 更新带 VREF 偏置的相电流通道数据，例如 ADCA。
static void ADC_UpdatePhaseChannel(ADC_ChannelData_t *channel, uint16_t raw)
{
    channel->raw = raw;
    channel->adc_voltage = ADC_RawToVoltage(raw);
    channel->voltage = channel->adc_voltage;
    channel->current = (channel->adc_voltage - BSP_ADC_PHASE_VREF) * BSP_ADC_PHASE_GAIN;
}


void ADC_Start(void)
{
    HAL_ADC_Start_DMA(&hadc1, adc1_data, ADC1_DATA_SIZE);

    HAL_ADC_Start(&hadc2);
}

void ADC_UpdateData(void)
{
    // ADC1 DMA 顺序：adc1_data[0] = ADC_IOUT。
    ADC_UpdateIoutChannel(&s_adc_data.iout, (uint16_t)adc1_data[0]);

    // ADC1 DMA 顺序：adc1_data[1] = ADC_UOUT。
    ADC_UpdateVoltageChannel(&s_adc_data.uout,
                             (uint16_t)adc1_data[1],
                             BSP_ADC_UOUT_GAIN);

    // ADC1 DMA 顺序：adc1_data[2] = ADC_POW。
    ADC_UpdateVoltageChannel(&s_adc_data.power,
                             (uint16_t)adc1_data[2],
                             BSP_ADC_POW_GAIN);

    // 要改成中断
    // if (HAL_ADC_PollForConversion(&hadc2, 0U) == HAL_OK) {
    //     ADC_UpdatePhaseChannel(&s_adc_data.phase_a, (uint16_t)HAL_ADC_GetValue(&hadc2));
    // }
}

const ADC_Data_t *ADC_GetData(void)
{
    return &s_adc_data;
}




float ADC_Signl_GetValue(ADC_channel channel)
{
    switch (channel) {
        case ADC_IOUT:
            return s_adc_data.iout.current;
        case ADC_UOUT:
            return s_adc_data.uout.voltage;
        case ADC_POW:
            return s_adc_data.power.voltage;
        // case ADC_A:
        //     return s_adc_data.phase_a.current;
        default:
            return 0.0f;
    }
}





void ADC_Stop(void)
{
    HAL_ADC_Stop_DMA(&hadc1);

    HAL_ADC_Stop(&hadc2);
}


void ADC_TIM_CC_IRQHandler(TIM_HandleTypeDef *htim)
{
    if ((__HAL_TIM_GET_FLAG(htim, TIM_FLAG_CC1) != RESET) &&
        (__HAL_TIM_GET_IT_SOURCE(htim, TIM_IT_CC1) != RESET)) {
        __HAL_TIM_CLEAR_IT(htim, TIM_IT_CC1);

        if (htim->Instance == TIM2) {
            HAL_ADC_Start(&hadc2);
        }
    }

    if ((__HAL_TIM_GET_FLAG(htim, TIM_FLAG_CC2) != RESET) &&
        (__HAL_TIM_GET_IT_SOURCE(htim, TIM_IT_CC2) != RESET)) {
        __HAL_TIM_CLEAR_IT(htim, TIM_IT_CC2);

        if (htim->Instance == TIM2) {
            HAL_ADC_Start(&hadc2);
            /* Reserved for TIM2 CCR2 triggered ADC logic. */
        }
    }
}
