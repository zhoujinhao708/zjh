# FreeRTOS 多任务硬件控制（STM32F103 · 标准外设库 · Keil5）

基于野火 F103 指南者（STM32F103VET6）+ STM32F10x 标准外设库 V3.5.0 + **FreeRTOS Kernel V10.5.1** 的多任务示例。
7 个任务同时"并行"控制板载硬件：按键、串口、RGB LED、蜂鸣器、DHT11 温湿度传感器，并带超阈值声光报警。

## 功能一览

| 输入 / 来源 | 动作 |
|---|---|
| **上电默认** | LED 每 500ms 自动换色（红→绿→蓝→红…）；蜂鸣器静音；约 1 秒后每 2 秒串口打印一行温湿度 |
| **串口发 `1` / `2`** | LED 三色全亮 / 全灭 |
| **串口发 `3` / `4`** | 蜂鸣器持续响 / 停 |
| **串口发 `5`** | LED 恢复自动换色 |
| **串口发 `0`** | 全停：灯灭 + 蜂鸣器停 |
| **K1（PA0）** | LED 亮/灭翻转（自动模式按一下先变全灭，再按变全亮） |
| **K2（PC13）** | 蜂鸣器 响/停翻转 |
| **DHT11（PE6）** | 每 2 秒读一次：成功打印 `HUM:52%RH  TEMP:24C`；失败打印 `DHT11 read error:n`（n=1 无应答 / 2 超时 / 3 校验错） |
| **超阈值报警** | 温度 ≥ 30℃ 或湿度 ≥ 80%RH 时：LED 红灯每 100ms 闪 + 蜂鸣器循环"两长一短"（1s 响 0.5s 停 ×2，再 0.3s 响 + 2s 停）；串口打印 `!! ALARM...`。回到阈值以下自动解除，恢复用户之前设定的灯/蜂鸣器状态 |

## 硬件连接（依据野火 F103 指南者原理图）

| 功能 | 引脚 | 有效电平 / 说明 |
|---|---|---|
| KEY1（K1） | **PA0** | **高电平有效**：外部 4.7K 下拉，按下接 3V3 |
| KEY2（K2） | **PC13** | **高电平有效** |
| 蜂鸣器 BEEP1 | **PA8** | **高电平响**：经 Q4(NPN) 驱动有源蜂鸣器 |
| 串口 USART1 | **PA9** TX / **PA10** RX | 板载 CH340 转 USB，115200 8N1 |
| RGB LED 红 | **PB5** | **低电平亮**（共阳接 3V3） |
| RGB LED 绿 | **PB0** | **低电平亮** |
| RGB LED 蓝 | **PB1** | **低电平亮** |
| DHT11 DATA | **PE6** | VCC 接 **3.3V**（PE6 不耐 5V），DATA 用 4.7kΩ 上拉到 3.3V |

> ★ LED 低电平亮，蜂鸣器高电平响，按键高电平有效——三者极性不同，别写反。

## 任务与任务间通信（重点）

```
                 ┌──────────────┐
  K1/K2 ───────► │   KeyTask    │──┐
                 └──────────────┘  │
                 ┌──────────────┐  │  xAppQueue        ┌──────────────┐
  串口命令 ─────► │   CmdTask    │──┼─────────────────► │   CtrlTask   │
                 └──────────────┘  │  （事件 + 传感器） │   （大脑）    │
                 ┌──────────────┐  │                   └──────┬───────┘
  DHT11 ────────► │  Dht11Task   │──┘                          │
                 └──────────────┘         ┌───────────────────┼────────────────────┐
                                          ▼                   ▼                    ▼
                                  xLedCmdQueue        xBeepCmdQueue         xPrintQueue
                                  （只留最新模式）      （只留最新模式）       （打印消息）
                                          │                   │                    │
                                          ▼                   ▼                    ▼
                                   ┌────────────┐      ┌────────────┐      ┌────────────┐
                                   │  LedTask   │      │  BeepTask  │      │ ReportTask │
                                   └────────────┘      └────────────┘      └─────┬──────┘
                                                                                │ 拿 xUsartMutex
                                                                                ▼
                                                                           USART1 打印
```

| 任务 | 优先级 | 栈（字/字节） | 职责 | 什么时候让出 CPU |
|---|---|---|---|---|
| `KeyTask` | 2 | 128 / 512 | 每 10ms 采样 K1/K2；连续 3 次（30ms）一致才确认；只在"松→按"时发一次事件 | `vTaskDelay(10ms)` |
| `CmdTask` | 2 | 160 / 640 | 每 10ms 轮询串口；回显字符；`0~5` 转成事件送 `xAppQueue` | `vTaskDelay(10ms)` |
| `Dht11Task` | 1 | 160 / 640 | 每 2 秒读一次 DHT11，把 (湿度, 温度) 或错误码送 `xAppQueue` | `vTaskDelay(2000ms)`；读位临界区约 4~5ms |
| `CtrlTask` | 3 | 192 / 768 | 中央控制：处理事件、判断报警、下发 LED/蜂鸣器模式、发打印消息 | 阻塞在 `xQueueReceive(xAppQueue, portMAX_DELAY)` |
| `LedTask` | 2 | 128 / 512 | 自动换色 / 全亮 / 全灭 / 报警红灯闪 | `xQueueReceive(…, 20ms)` 小超时做节拍 |
| `BeepTask` | 2 | 128 / 512 | 静音 / 持续响 / 报警"两长一短"状态机 | `xQueueReceive(…, 20ms)` 小超时做节拍 |
| `ReportTask` | 1 | 192 / 768 | 从 `xPrintQueue` 取消息，拿互斥量独占串口打印 | 阻塞在 `xQueueReceive(…, portMAX_DELAY)` |

| 内核对象 | 类型 | 长度 | 作用 |
|---|---|---|---|
| `xAppQueue` | 队列 | 8 | KeyTask / CmdTask / Dht11Task → CtrlTask |
| `xLedCmdQueue` | 队列 | 1 | CtrlTask → LedTask，`xQueueOverwrite` 只保留最新模式 |
| `xBeepCmdQueue` | 队列 | 1 | CtrlTask → BeepTask，只保留最新模式 |
| `xPrintQueue` | 队列 | 4 | CtrlTask → ReportTask 的打印消息（满了就丢，不阻塞控制） |
| `xUsartMutex` | 互斥量 | — | CmdTask（回显）和 ReportTask（打印）共用 USART1 |

**为什么这样设计**

- **单一控制中心**：所有输入（按键、串口、传感器）都变成事件送进 `xAppQueue`，只有 `CtrlTask` 决定"灯和蜂鸣器应该是什么模式"，再下发给执行任务。避免多个任务同时改同一个外设造成状态打架。
- **报警优先、可恢复**：`CtrlTask` 分别保存"用户设定"（`userLed` / `userBeep`）和"报警状态"（`alarm`）。只要 `alarm=1`，下发 `LED_MODE_ALARM` / `BEEP_MODE_ALARM` 覆盖用户设定；报警解除后自动还原用户之前的设定。
- **模式队列长度 1 + `xQueueOverwrite`**：执行任务只关心最新模式，连续按几次键也只执行最后状态，不会积压。
- **串口加互斥量**：两个任务都往同一个串口写，如果不加锁，一行 `HUM:52%RH` 可能被回显字符插到中间撕成两半。
- **优先级安排**：CtrlTask 最高（3），立即响应事件；Key / Cmd / Led / Beep 同一档（2）；DHT11 和 Report 最低（1）。DHT11 读取时关中断约 4~5ms，放低一档减少对控制任务的影响。

## 文件结构

```
FreeRTOS多任务硬件控制/
├── README.md
├── .gitignore
├── Project/
│   └── FreeRTOS_Demo.uvprojx       Keil5 工程（相对路径，打开即可编译）
├── User/
│   ├── main.c                      硬件初始化 → App_Init() → vTaskStartScheduler()
│   ├── FreeRTOSConfig.h            内核配置（节拍、堆、优先级、中断向量映射）
│   ├── app_config.h                任务优先级 / 栈 / 周期 / 报警阈值（改参数只改这里）
│   ├── app_tasks.c / app_tasks.h   7 个任务 + 4 个队列 + 1 个互斥量 + 消息类型定义
│   ├── bsp_led.c / .h              RGB LED：PB5/PB0/PB1，低电平亮
│   ├── bsp_beep.c / .h             蜂鸣器：PA8，高电平响
│   ├── bsp_key.c / .h              按键：PA0/PC13，高电平有效，只提供立即读电平
│   ├── bsp_usart.c / .h            USART1：115200 8N1，轮询收发 + 数字转字符串打印
│   ├── bsp_dht11.c / .h            DHT11：PE6 单总线 + DWT 微秒计时（FreeRTOS 版）
│   └── stm32f10x_conf.h            标准库裁剪配置（只开 GPIO/RCC/USART/misc）
├── Libraries/
│   ├── CMSIS/                      core_cm3、stm32f10x.h、system、startup_stm32f10x_hd.s
│   └── FWlib/                      inc 4 个 + src 4 个（misc/gpio/rcc/usart）
└── FreeRTOS/                       FreeRTOS Kernel V10.5.1（MIT License）
    ├── tasks.c  queue.c  list.c
    ├── include/                    FreeRTOS.h/task.h/queue.h/semphr.h 等必需头文件
    ├── portable/RVDS/ARM_CM3/      port.c、portmacro.h（Keil ARMCC 移植层）
    ├── portable/MemMang/heap_4.c   动态内存管理（带相邻空闲块合并）
    └── LICENSE.md
```

## 怎么跑起来

1. 用 Keil5（ARMCC V5，工程按 V5.06 配置）打开 `Project\FreeRTOS_Demo.uvprojx`。
   工程器件写的是 STM32F103ZE（与 VET6 同为高密度 512KB Flash / 64KB RAM），
   如果 Keil 提示器件不匹配，可在 Options → Device 里改成 `STM32F103VE`。
2. 按 F7 编译，输出文件为 `Output\FreeRTOS_Demo.hex`（首次编译自动创建 Output / Listing 目录）。
3. 烧录：Keil 下载按钮直接下；或 FlyMcu 串口 ISP（BOOT0 接 3V3 → 选 HEX → 烧完 BOOT0 拨回 GND → 按 RESET）。
4. 串口助手选板载 CH340 的 COM 口，**115200 8N1**，按一下板上 RESET，会看到：

```
FreeRTOS multi-task demo start (USART1 115200 8N1)
CMD: 1=LED on 2=LED off 3=BEEP on 4=BEEP off 5=LED auto 0=ALL off
KEY1(PA0): LED toggle  KEY2(PC13): BEEP toggle
HUM:52%RH  TEMP:24C
HUM:52%RH  TEMP:24C
...
```

串口发 `1`、`2`、`3`、`4`、`5`、`0` 即可控制；发过去的字符会原样回显。

> **说明**：本目录代码是按 Keil5 / ARMCC V5 + 标准库 V3.5.0 的接口与工程格式编写的，
> 编写环境没有安装 Keil，**没有在本地实际编译和烧录验证**。如果首次编译有报错，
> 先看"常见问题"一节，或把报错信息发出来即可定位。

## FreeRTOSConfig.h 关键配置

| 配置项 | 值 | 说明 |
|---|---|---|
| `configCPU_CLOCK_HZ` | `SystemCoreClock` = 72MHz | 系统主频 |
| `configTICK_RATE_HZ` | 1000 | 1ms 一个节拍；`pdMS_TO_TICKS(ms)` 直接等于 ms 数 |
| `configMAX_PRIORITIES` | 7 | 优先级 0~6，本工程用了 1、2、3 |
| `configTOTAL_HEAP_SIZE` | 10KB | `heap_4` 堆，7 个任务 + 队列 + 互斥量都从这里分配 |
| `configMINIMAL_STACK_SIZE` | 128 字 | 空闲任务栈 |
| `configSUPPORT_STATIC_ALLOCATION` | 0 | 只用动态分配 |
| `configCHECK_FOR_STACK_OVERFLOW` | 2 | 任务切换时检查栈溢出（进 `vApplicationStackOverflowHook`） |
| `configUSE_MALLOC_FAILED_HOOK` | 1 | 堆不够时进 `vApplicationMallocFailedHook` |
| `configUSE_TIMERS` / `configUSE_CO_ROUTINES` | 0 | 不用软件定时器和协程，省掉 `timers.c` / `croutine.c` |
| `configPRIO_BITS` | 4 | STM32F1 的 NVIC 只实现高 4 位优先级 |
| `configKERNEL_INTERRUPT_PRIORITY` | `15 << 4` | SysTick / PendSV 用最低优先级 15 |
| `configMAX_SYSCALL_INTERRUPT_PRIORITY` | `5 << 4` | 优先级数值 ≥5 的中断才能调 FreeRTOS 的 `FromISR` API |

**中断向量怎么接上的**：`startup_stm32f10x_hd.s` 里的 `SVC_Handler` / `PendSV_Handler` / `SysTick_Handler`
都是 `[WEAK]` 空函数。`FreeRTOSConfig.h` 里用三行宏把 `port.c` 的移植函数改名成同名：

```c
#define vPortSVCHandler     SVC_Handler
#define xPortPendSVHandler  PendSV_Handler
#define xPortSysTickHandler SysTick_Handler
```

链接时强符号覆盖弱定义，于是任务切换（PendSV）、第一次启动任务（SVC）、系统节拍（SysTick）都由 FreeRTOS 接管。

**中断优先级分组**：`main()` 一开始就调用 `NVIC_PriorityGroupConfig(NVIC_PriorityGroup_4)`，
把 4 位优先级全部作为抢占优先级（0~15），这是 Cortex-M3 移植层的硬性要求。

## 代码导读（建议阅读顺序）

1. `User/main.c`：看 `main()` 只做三件事——配 NVIC 分组和硬件 → `App_Init()` → `vTaskStartScheduler()`；
   末尾两个钩子函数（堆失败、栈溢出）不要删。
2. `User/app_tasks.c`：**核心**。先看文件头的任务表和数据流图，再按任务顺序读：
   - `vKeyTask`：每 10ms 采样 + 连续 3 次一致的消抖状态机（不阻塞、不丢 CPU）；
   - `vCmdTask`：轮询收字符、回显、转事件；
   - `vDht11Task`：每 2 秒读传感器送队列；
   - `vCtrlTask`：`switch` 处理事件 → 折算 `outLed / outBeep` → 只在模式变化时 `xQueueOverwrite` 下发；
   - `vLedTask` / `vBeepTask`：`xQueueReceive(…, 20ms)` 小超时 + 读 `xTaskGetTickCount()` 做非阻塞定时；
   - `vReportTask`：取打印消息 → 拿 `xUsartMutex` → 发送 → 释放。
3. `User/app_config.h`：想改任务周期、栈大小、优先级、报警阈值（`TEMP_HIGH_LIMIT` / `HUM_HIGH_LIMIT`），只改这里。
4. `User/FreeRTOSConfig.h`：对照上面"关键配置"表看每个宏。
5. `User/bsp_dht11.c`：**和裸机版最大的不同**：
   - 起始信号 20ms 低电平用 `vTaskDelay(pdMS_TO_TICKS(20))`，等待期间让出 CPU；
   - 应答 + 40bit 读位（约 4~5ms）用 `taskENTER_CRITICAL()` / `taskEXIT_CRITICAL()` 包住，
     屏蔽受 FreeRTOS 管理的低优先级中断（含 SysTick），保证 µs 级电平时序不被 1ms 节拍打断；
   - 计时仍用 DWT 周期计数器（`DWT->CYCCNT`，72MHz 下 1µs=72），不占 TIM 外设。
6. `User/bsp_led.c` / `bsp_beep.c` / `bsp_key.c` / `bsp_usart.c`：和裸机工程一致的底层驱动，逐个看引脚宏。

## 常见问题

- **`SysTick_Handler` / `PendSV_Handler` / `SVC_Handler` 重复定义**
  本工程是独立工程，不包含旧的 `bsp_systick.c`、`stm32f10x_it.c`。
  如果你把这套文件加进别的工程，务必把那里定义这三个函数的文件从工程里移除。
- **编译报 `FreeRTOS.h: No such file or directory`**
  检查 Include Path 是否包含 `..\FreeRTOS\include`、`..\FreeRTOS\portable\RVDS\ARM_CM3`、`..\User`
  （工程已经配好，若手动改过路径请核对）。
- **一进调度器就卡死、串口只打印了启动提示**
  先看是不是 `vApplicationMallocFailedHook` 或 `vApplicationStackOverflowHook` 的死循环：
  前者把 `configTOTAL_HEAP_SIZE` 调大（比如 12~14KB，F103VET6 有 64KB RAM），
  后者把对应任务的 `TASK_STACK_xxx` 调大。用 Keil 调试时在钩子函数里打断点就能确认。
- **DHT11 一直打印 `DHT11 read error:1`**
  没应答：查 DATA 是否接 PE6、VCC 是否 3.3V、DATA 是否 4.7kΩ 上拉到 3.3V、GND 是否共地。
  `error:2` 是等电平超时、`error:3` 是校验和错（受干扰，下一轮自动重读）。
- **怎么快速演示报警**
  把 `app_config.h` 里的 `TEMP_HIGH_LIMIT` / `HUM_HIGH_LIMIT` 临时改小（比如 20 / 50），
  或对着 DHT11 哈气让湿度升高，串口会打印 `!! ALARM...`，同时红灯快闪、蜂鸣器两长一短；
  恢复正常后打印 `ALARM cleared, back to normal`，灯和蜂鸣器回到你之前设定的状态。
- **为什么 LED/蜂鸣器任务用 20ms 超时的 `xQueueReceive`，而不是死等队列？**
  因为模式不变时它们还要按节拍动作（自动换色 500ms、报警闪 100ms、蜂鸣器节奏）。
  20ms 醒来一次看时间，实现简单直观，20ms 的响应延迟肉眼也感觉不到。
  也可以用“任务通知 + 定时器”做，但队列超时的写法对初学者最好理解。

## 许可

`FreeRTOS/` 目录下的内核文件来自 [FreeRTOS-Kernel V10.5.1](https://github.com/FreeRTOS/FreeRTOS-Kernel/tree/V10.5.1)，遵循 MIT License（见 `FreeRTOS/LICENSE.md`）；
`Libraries/` 下为 STMicroelectronics STM32F10x 标准外设库 V3.5.0 与 CMSIS；其余应用代码为本工程编写。
