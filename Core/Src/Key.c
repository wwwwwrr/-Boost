#include "Key.h"

#define KEY_DEBOUNCE_COUNT 3U

static uint8_t KeyReadRaw(void)
{
  if (KEY1) return 1U;
  if (KEY2) return 2U;
  if (KEY3) return 3U;
  if (KEY4) return 4U;

  return 0U;
}

void KEY_Init(void)
{
  GPIO_InitTypeDef GPIO_InitStruct = {0};

  __HAL_RCC_GPIOC_CLK_ENABLE();
  __HAL_RCC_GPIOD_CLK_ENABLE();
  __HAL_RCC_GPIOA_CLK_ENABLE();
  __HAL_RCC_GPIOB_CLK_ENABLE();

  GPIO_InitStruct.Pin = KEY4_Pin;
  GPIO_InitStruct.Mode = GPIO_MODE_INPUT;
  GPIO_InitStruct.Pull = GPIO_PULLUP;
  HAL_GPIO_Init(KEY4_GPIO_Port, &GPIO_InitStruct);

  GPIO_InitStruct.Pin = KEY3_Pin | KEY2_Pin | KEY1_Pin;
  GPIO_InitStruct.Mode = GPIO_MODE_INPUT;
  GPIO_InitStruct.Pull = GPIO_PULLUP;
  HAL_GPIO_Init(GPIOB, &GPIO_InitStruct);
}

uint8_t KeyScan(uint8_t mode)
{
  static uint8_t key_up = 1;
  uint8_t keyvalue;

  if (mode) key_up = 1;

  keyvalue = 0;
  if (KEY1) keyvalue = 1;
  else if (KEY2) keyvalue = 2;
  else if (KEY3) keyvalue = 3;
  else if (KEY4) keyvalue = 4;

  if (key_up && keyvalue)
  {
    HAL_Delay(10);

    keyvalue = 0;
    if (KEY1) keyvalue = 1;
    else if (KEY2) keyvalue = 2;
    else if (KEY3) keyvalue = 3;
    else if (KEY4) keyvalue = 4;

    if (keyvalue)
    {
      key_up = 0;
      return keyvalue;
    }
  }
  else if (keyvalue == 0)
  {
    key_up = 1;
  }

  return 0;
}

uint8_t KeyScanNoDelay(void)
{
  static uint8_t last_raw_key = 0U;
  static uint8_t stable_count = 0U;
  static uint8_t key_released = 1U;
  uint8_t raw_key;

  raw_key = KeyReadRaw();

  if (raw_key == last_raw_key) {
    if (stable_count < KEY_DEBOUNCE_COUNT) {
      stable_count++;
    }
  } else {
    last_raw_key = raw_key;
    stable_count = 1U;
  }

  if (stable_count < KEY_DEBOUNCE_COUNT) {
    return 0U;
  }

  if (raw_key == 0U) {
    key_released = 1U;
    return 0U;
  }

  if (key_released != 0U) {
    key_released = 0U;
    return raw_key;
  }

  return 0U;
}
