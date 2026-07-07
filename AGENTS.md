# Boost 固件项目说明

## 项目目标

本项目是基于 STM32F103C8 的 Boost 电源控制固件。当前代码围绕输出电压、输出电流、功率/输入相关电压和 A 相电感电流采样，驱动 TIM1 互补 PWM，并预留恒压/恒流双环 PID 控制、软启动、故障停机和按键/串口调试接口。

## 主控与时钟

- MCU：`STM32F103C8`。
- 系统时钟：外部 HSE，经 PLL x9 得到 72 MHz。
- APB1：36 MHz；APB2：72 MHz。
- ADC 时钟：PCLK2 / 6，即 12 MHz。

## 外设与引脚配置

- `TIM1`：Boost 主 PWM。使用 `PA8 = TIM1_CH1` 和 `PB13 = TIM1_CH1N`，互补输出；ARR 为 `719`，PSC 为 `0`，PWM 频率为 `100 kHz`。当前 PWM 配置默认占空比为 `20%`，死区为 `0 ns`。
- `TIM2`：ADC2 采样触发定时器。ARR 为 `719`，PSC 为 `0`，计数频率同为 `100 kHz`。TIM2 被 TIM1 的更新 TRGO 同步复位，`CCR1 = 360`，因此在 TIM1 周期中点附近产生比较中断。
- `TIM3`：控制环定时器。配置为 `10 kHz`，中断回调中执行 `APP_ControlFastTask()`。
- `ADC1`：连续扫描 + DMA 循环，通道顺序为 `PA3 ADC_IOUT`、`PA4 ADC_UOUT`、`PA5 ADC_POW`。
- `ADC2`：单次采样 `PA0 ADC_A`，用于 A 相电感电流。
- `DMA1_Channel1`：服务 ADC1，半字外设到内存，循环模式。
- `USART1`：`PB6/PB7`，115200，`printf` 重定向到 USART1。
- `USART3`：`PB10/PB11`，115200，当前主要是预留。
- GPIO：`PC13/PC14/PC15` 为 RGB LED；`PB8/PB9` 为软件 I2C；`PB12` 为 `SHUT_OFF` 输出；`PB5/PB4/PB3/PA15` 为四个上拉按键，低电平有效。中速任务中使用非阻塞扫描，KEY1 请求启动，KEY2 请求停止，KEY3 请求清故障，KEY4 预留。

## ADC 采样与触发关系

ADC1 用于慢速/连续量采样：输出电流、输出电压和功率相关电压。`ADC_Start()` 会启动 ADC1 DMA，但当前 `APP_ControlInit()` 和 `main()` 中尚未调用它，因此 ADC1 DMA 数据流还没有真正接入启动流程。

ADC2 用于相电流定点采样：TIM1 每次更新产生 TRGO，TIM2 收到 ITR0 后复位计数；TIM2 计到 `360` 产生 CC1 中断，`ADC_TIM_CC_IRQHandler()` 在中断里调用 `HAL_ADC_Start_IT(&hadc2)`，ADC2 转换完成后在 `HAL_ADC_ConvCpltCallback()` 中保存最新 `ADCA` 原始值。

采样换算关系在 `bsp_adc.h` 中定义：

- `Uout = ADC_UOUT 电压 x 26`
- `Power = ADC_POW 电压 x 5`
- `Iout = ADC_IOUT 电压 x 20`
- `PhaseA = (ADC_A 电压 - 1.1 V) x 8`

## 控制逻辑

控制模块状态机位于 `Core/user_control/app_control.c`，状态包括：

- `SYS_IDLE`：空闲，停止控制定时器并关闭 PWM。
- `SYS_SOFT_START`：软启动，`vref_now` 从 0 按 `0.01 V/ms` 上升到默认目标 `12 V`。
- `SYS_RUN`：正常闭环运行。
- `SYS_FAULT`：故障状态，强制关闭所有 PWM。

闭环计算流程为：先调用 `ADC_UpdateData()` 更新测量值，再计算电压误差 `vref_now - uout` 和电流误差 `1.0 A - iout`。电压环 PID 输出 `duty_cv`，电流环 PID 输出 `duty_cc`，最终占空比取两者较小值，并限制在 `0% ~ 70%`。目前只输出到 `TIM1_CH1`，`duty_a/b/c` 仍是同一个总占空比，三相均流/相电流限流逻辑还处于 TODO。

## 当前运行状态与待接入点

`main()` 初始化 GPIO、按键、DMA、ADC、TIM、USART 后调用 `APP_ControlInit()`，随后每秒通过 USART1 打印 `Hello`。当前主循环没有调用 `APP_ControlTask()`，按键扫描也没有接到 `APP_ControlStart()` / `APP_ControlStop()`，所以软启动和 10 kHz 控制状态机需要进一步接入主循环或事件调度。

另外，`APP_ControlInit()` 当前会执行 `PWM_init()` 和 `PWM_Start(TIM_CHANNEL_1)`，因此上电初始化后 TIM1 CH1/CH1N 会按默认 `20%` 占空比启动；如果希望由软启动统一接管，应在后续修改中调整这个启动时序。
