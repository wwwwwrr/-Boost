#include "Key.h"
#include "app_control.h"

#define KEY_DEBOUNCE_COUNT     3U
#define KEY_DEBOUNCE_MS        20U

#define KEY_ID_1               1U
#define KEY_ID_2               2U
#define KEY_ID_3               3U
#define KEY_ID_4               4U

static volatile uint8_t key1_event;
static volatile uint8_t key2_event;
static volatile uint8_t key3_event;
static volatile uint8_t key4_event;

static volatile uint32_t key1_tick;
static volatile uint32_t key2_tick;
static volatile uint32_t key3_tick;
static volatile uint32_t key4_tick;

static uint8_t KeyReadRaw(void)
{
  if (KEY1) return KEY_ID_1;
  if (KEY2) return KEY_ID_2;
  if (KEY3) return KEY_ID_3;
  if (KEY4) return KEY_ID_4;

  return 0U;
}

static uint8_t Key_IsStillPressed(uint8_t key_id)
{
  switch (key_id) {
    case KEY_ID_1:
      return KEY1 ? 1U : 0U;

    case KEY_ID_2:
      return KEY2 ? 1U : 0U;

    case KEY_ID_3:
      return KEY3 ? 1U : 0U;

    case KEY_ID_4:
      return KEY4 ? 1U : 0U;

    default:
      return 0U;
  }
}

void KEY_Init(void)
{
  GPIO_InitTypeDef GPIO_InitStruct = {0};

  __HAL_RCC_GPIOC_CLK_ENABLE();
  __HAL_RCC_GPIOD_CLK_ENABLE();
  __HAL_RCC_GPIOA_CLK_ENABLE();
  __HAL_RCC_GPIOB_CLK_ENABLE();

  GPIO_InitStruct.Pin = KEY4_Pin;
  GPIO_InitStruct.Mode = GPIO_MODE_IT_FALLING;
  GPIO_InitStruct.Pull = GPIO_PULLUP;
  HAL_GPIO_Init(KEY4_GPIO_Port, &GPIO_InitStruct);

  GPIO_InitStruct.Pin = KEY3_Pin | KEY2_Pin | KEY1_Pin;
  GPIO_InitStruct.Mode = GPIO_MODE_IT_FALLING;
  GPIO_InitStruct.Pull = GPIO_PULLUP;
  HAL_GPIO_Init(GPIOB, &GPIO_InitStruct);

  HAL_NVIC_SetPriority(EXTI3_IRQn, 2, 0);
  HAL_NVIC_EnableIRQ(EXTI3_IRQn);

  HAL_NVIC_SetPriority(EXTI4_IRQn, 2, 0);
  HAL_NVIC_EnableIRQ(EXTI4_IRQn);

  HAL_NVIC_SetPriority(EXTI9_5_IRQn, 2, 0);
  HAL_NVIC_EnableIRQ(EXTI9_5_IRQn);

  HAL_NVIC_SetPriority(EXTI15_10_IRQn, 2, 0);
  HAL_NVIC_EnableIRQ(EXTI15_10_IRQn);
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

void Key_Task_10ms(void)
{
  uint32_t now_tick;

  now_tick = HAL_GetTick();

  if ((key1_event != 0U) && ((now_tick - key1_tick) >= KEY_DEBOUNCE_MS)) {
    key1_event = 0U;

    if (Key_IsStillPressed(KEY_ID_1) != 0U) {
      APP_ControlStart();
    }
  }

  if ((key2_event != 0U) && ((now_tick - key2_tick) >= KEY_DEBOUNCE_MS)) {
    key2_event = 0U;

    if (Key_IsStillPressed(KEY_ID_2) != 0U) {
      APP_ControlStop();
    }
  }

  if ((key3_event != 0U) && ((now_tick - key3_tick) >= KEY_DEBOUNCE_MS)) {
    key3_event = 0U;

    if (Key_IsStillPressed(KEY_ID_3) != 0U) {
      APP_ControlClearFault();
    }
  }

  if ((key4_event != 0U) && ((now_tick - key4_tick) >= KEY_DEBOUNCE_MS)) {
    key4_event = 0U;

    if (Key_IsStillPressed(KEY_ID_4) != 0U) {
      /*
       * TODO:
       * Reserve KEY4 for mode switching or parameter adjustment.
       */
    }
  }
}

void HAL_GPIO_EXTI_Callback(uint16_t GPIO_Pin)
{
  uint32_t now_tick;

  now_tick = HAL_GetTick();

  if (GPIO_Pin == KEY1_Pin) {
    key1_event = 1U;
    key1_tick = now_tick;
  } else if (GPIO_Pin == KEY2_Pin) {
    key2_event = 1U;
    key2_tick = now_tick;
  } else if (GPIO_Pin == KEY3_Pin) {
    key3_event = 1U;
    key3_tick = now_tick;
  } else if (GPIO_Pin == KEY4_Pin) {
    key4_event = 1U;
    key4_tick = now_tick;
  }
}
