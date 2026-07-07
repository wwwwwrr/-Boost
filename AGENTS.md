# Boost 固件执行流程

## 1. 系统初始化

上电后 `main()` 依次初始化 HAL、系统时钟、GPIO、按键、DMA、ADC1/ADC2、TIM1/TIM2/TIM3、USART，最后调用 `APP_ControlInit()`。

`APP_ControlInit()` 负责初始化控制器状态、PID、ADC 和 PWM。当前代码中，它会直接启动 ADC1 DMA、TIM1 PWM 和 TIM2 比较中断，但不会启动 TIM3 控制中断。初始化完成后系统状态为 `SYS_IDLE`。

## 2. 主循环任务调度

初始化结束后，主循环一直执行：

```c
APP_ControlTask();
```

`APP_ControlTask()` 按时间调度两个任务：

- `APP_ControlMediumTask()`：10 ms 一次，处理中速逻辑和按键。
- `APP_ControlSlowTask()`：200 ms 一次，目前主要预留给显示、串口打印等低实时任务。

## 3. 中速任务与按键

`APP_ControlMediumTask()` 每 10 ms 调用一次 `KeyScanNoDelay()`，按键扫描为非阻塞消抖。

按键映射如下：

- KEY1：置位 `s_start_cmd`，请求启动。
- KEY2：置位 `s_stop_cmd`，请求停止。
- KEY3：置位 `s_clear_fault_cmd`，请求清故障。
- KEY4：当前预留。

## 4. KEY1 启动控制

按下 KEY1 后，中速任务检测到启动命令。如果当前状态是 `SYS_IDLE`，则执行：

```text
清软启动和 PID
状态切换到 SYS_SOFT_START
启动 TIM3 中断
```

也就是从这里开始，TIM3 周期中断会执行高速控制任务。

## 5. TIM3 高速控制任务

TIM3 是控制环定时器。TIM3 中断中调用 `APP_ControlFastTask()`，它根据当前状态切换执行：

- `SYS_IDLE`：空闲处理。
- `SYS_SOFT_START`：软启动控制。
- `SYS_RUN`：正常闭环控制。
- `SYS_FAULT`：故障状态。

软启动和运行状态中，主要执行：

```text
更新 ADC 数据
计算电压环 PID
计算电流环 PID
取较小占空比
占空比限幅
更新 TIM1 PWM
```

软启动阶段还会逐步增加 `vref_now`，直到目标电压 `12 V`，然后切换到 `SYS_RUN`。

## 6. PWM 与 ADC 触发关系

TIM1 负责输出 Boost PWM，当前使用 `TIM1_CH1 / TIM1_CH1N` 互补输出。

TIM2 用来触发 ADC2 采样：

```text
TIM1 update 触发 TIM2 复位
TIM2 计到 CCR1 后进入比较中断
TIM2 中断中启动 ADC2 单次采样
ADC2 完成后保存相电流数据
```

ADC1 则通过 DMA 连续采样输出电压、输出电流和功率相关通道。

## 7. KEY2 停止

按下 KEY2 后，中速任务执行停止流程：

```text
停止 TIM3 控制中断
停止 TIM1 PWM
清软启动和 PID
状态回到 SYS_IDLE
```

当前停止流程没有显式停止 TIM2 比较中断和 ADC1 DMA。

## 8. KEY3 清故障

如果当前处于 `SYS_FAULT`，按下 KEY3 后会清除故障标志，清软启动和 PID，并切回 `SYS_IDLE`。

## 总结

整体流程是：初始化后主循环调度中速任务；中速任务扫描按键；KEY1 切入软启动并启动 TIM3；TIM3 中断执行高速控制，完成 ADC 更新、PID 计算和 PWM 更新；KEY2 停止控制和 PWM；KEY3 清除故障。
