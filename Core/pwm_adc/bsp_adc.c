#include "bsp_adc.h"

#define ADC1_DATA_SIZE 3

static uint16_t adc1_data[ADC1_DATA_SIZE] = {0};
static ADC_Data_t s_adc_data;
static ADC_FinalData_t s_adc_final_data;
static ADC_FinalData_t s_adc_last_value_data;

// ADC1 DMA 完成一组采样后的标志位，在 HAL_ADC_ConvCpltCallback 中置位。
static volatile uint8_t s_adc1_dma_ready_flag;

// ADC2 单次中断采样完成标志位，在 HAL_ADC_ConvCpltCallback 中置位。
static volatile uint8_t s_adc2_eoc_ready_flag;

// ADC2 最新一次中断采样的原始值。
static volatile uint16_t s_adc2_raw_latest;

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
    HAL_ADC_Start_DMA(&hadc1, (uint32_t *)adc1_data, ADC1_DATA_SIZE);
}

const ADC_FinalData_t *ADC_UpdateData(void)
{
    uint16_t iout_raw;
    uint16_t uout_raw;
    uint16_t power_raw;
    uint16_t phase_a_raw;

    if (s_adc1_dma_ready_flag != 0U) {
        s_adc1_dma_ready_flag = 0U;

        // 有新数据时先保存上一时刻最终换算值，没新数据时保持当前值不变。
        s_adc_last_value_data.iout = s_adc_final_data.iout;
        s_adc_last_value_data.uout = s_adc_final_data.uout;
        s_adc_last_value_data.power = s_adc_final_data.power;

        // ADC1 DMA 顺序：adc1_data[0] = ADC_IOUT。
        iout_raw = (uint16_t)adc1_data[0];

        // ADC1 DMA 顺序：adc1_data[1] = ADC_UOUT。
        uout_raw = (uint16_t)adc1_data[1];

        // ADC1 DMA 顺序：adc1_data[2] = ADC_POW。
        power_raw = (uint16_t)adc1_data[2];

        ADC_UpdateIoutChannel(&s_adc_data.iout, iout_raw);
        ADC_UpdateVoltageChannel(&s_adc_data.uout, uout_raw, BSP_ADC_UOUT_GAIN);
        ADC_UpdateVoltageChannel(&s_adc_data.power, power_raw, BSP_ADC_POW_GAIN);

        s_adc_final_data.iout = s_adc_data.iout.current;
        s_adc_final_data.uout = s_adc_data.uout.voltage;
        s_adc_final_data.power = s_adc_data.power.voltage;
    }

    if (s_adc2_eoc_ready_flag != 0U) {
        s_adc2_eoc_ready_flag = 0U;

        // 有新 ADCA 数据时保存上一时刻 A 相电流。
        s_adc_last_value_data.phase_a = s_adc_final_data.phase_a;

        phase_a_raw = s_adc2_raw_latest;
        ADC_UpdatePhaseChannel(&s_adc_data.phase_a, phase_a_raw);
        s_adc_final_data.phase_a = s_adc_data.phase_a.current;
    }

    return &s_adc_final_data;
}

const ADC_Data_t *ADC_GetData(void)
{
    return &s_adc_data;
}

const ADC_FinalData_t *ADC_GetLastValueData(void)
{
    return &s_adc_last_value_data;
}

void ADC_Stop(void)
{
    HAL_ADC_Stop_DMA(&hadc1);
    HAL_ADC_Stop_IT(&hadc2);
}

// ADC1 DMA 完成或 ADC2 单次转换完成后进入该回调。
void HAL_ADC_ConvCpltCallback(ADC_HandleTypeDef *hadc)
{
    if (hadc->Instance == ADC1) {
        s_adc1_dma_ready_flag = 1U;
    } else if (hadc->Instance == ADC2) {
        s_adc2_raw_latest = (uint16_t)HAL_ADC_GetValue(hadc);
        s_adc2_eoc_ready_flag = 1U;
    }
}

void ADC_TIM_CC_IRQHandler(TIM_HandleTypeDef *htim)
{
    if ((__HAL_TIM_GET_FLAG(htim, TIM_FLAG_CC1) != RESET) &&
        (__HAL_TIM_GET_IT_SOURCE(htim, TIM_IT_CC1) != RESET)) {
        __HAL_TIM_CLEAR_IT(htim, TIM_IT_CC1);

        if (htim->Instance == TIM2) {
            HAL_ADC_Start_IT(&hadc2);
        }
    }

    if ((__HAL_TIM_GET_FLAG(htim, TIM_FLAG_CC2) != RESET) &&
        (__HAL_TIM_GET_IT_SOURCE(htim, TIM_IT_CC2) != RESET)) {
        __HAL_TIM_CLEAR_IT(htim, TIM_IT_CC2);

        if (htim->Instance == TIM2) {
            HAL_ADC_Start_IT(&hadc2);
        }
    }
}
