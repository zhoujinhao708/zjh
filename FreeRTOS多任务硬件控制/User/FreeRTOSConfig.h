#ifndef FREERTOS_CONFIG_H
#define FREERTOS_CONFIG_H

/* ============================================================================
 * 文件：FreeRTOSConfig.h
 * 作用：FreeRTOS 内核的"配置单"——裁剪哪些功能、给内核多少内存、
 *       系统节拍多快、中断优先级怎么分，全部在这里一次定死。
 *
 * 硬件：野火 F103 指南者（STM32F103VET6，Cortex-M3，72MHz）
 * 内核：FreeRTOS Kernel V10.5.1，移植层 portable/RVDS/ARM_CM3（Keil ARMCC 用）
 * ==========================================================================*/

#include "stm32f10x.h"   /* 为了拿到 SystemCoreClock（启动后为 72000000） */

/* ── 调度器基本配置 ───────────────────────────────────────────────────── */
#define configUSE_PREEMPTION                    1   /* 抢占式调度：高优先级就绪就立刻切换 */
#define configUSE_PORT_OPTIMISED_TASK_SELECTION 1   /* 用 CLZ 指令找最高优先级任务          */
#define configUSE_TICKLESS_IDLE                 0   /* 不用低功耗无节拍模式                 */
#define configCPU_CLOCK_HZ                      ( SystemCoreClock )
#define configTICK_RATE_HZ                      ( ( TickType_t ) 1000 )  /* 1ms 一个节拍 */
#define configMAX_PRIORITIES                    ( 7 )   /* 优先级范围 0~6，数字越大越高      */
#define configMINIMAL_STACK_SIZE                ( ( uint16_t ) 128 )    /* 空闲任务栈：128 字 */
#define configTOTAL_HEAP_SIZE                   ( ( size_t ) ( 10 * 1024 ) )  /* heap_4 堆 10KB */
#define configMAX_TASK_NAME_LEN                 ( 12 )  /* 任务名字符串最大长度              */
#define configUSE_16_BIT_TICKS                  0       /* 32 位节拍计数（72MHz 下 1ms 一次也会很久才溢出）*/
#define configIDLE_SHOULD_YIELD                 1       /* 空闲任务与同优先级用户任务礼让    */
#define configUSE_TIME_SLICING                  1       /* 同优先级任务按时间片轮转          */

/* ── 任务间通信 / 同步功能开关 ───────────────────────────────────────── */
#define configUSE_TASK_NOTIFICATIONS            1   /* 任务通知                          */
#define configUSE_MUTEXES                       1   /* 互斥量（本工程保护串口打印）      */
#define configUSE_RECURSIVE_MUTEXES             0
#define configUSE_COUNTING_SEMAPHORES           0
#define configUSE_QUEUE_SETS                    0   /* 不用队列集                        */
#define configQUEUE_REGISTRY_SIZE               0

/* ── 内存与应用钩子 ───────────────────────────────────────────────────── */
#define configSUPPORT_STATIC_ALLOCATION         0   /* 只用动态内存分配（heap_4）        */
#define configSUPPORT_DYNAMIC_ALLOCATION        1
#define configUSE_MALLOC_FAILED_HOOK            1   /* 堆不够时进 vApplicationMallocFailedHook */
#define configCHECK_FOR_STACK_OVERFLOW          2   /* 每次切换检查栈有没有溢出          */
#define configUSE_IDLE_HOOK                     0
#define configUSE_TICK_HOOK                     0
#define configUSE_TIMERS                        0   /* 不用软件定时器（不编译 timers.c） */
#define configUSE_CO_ROUTINES                   0   /* 不用协程（不编译 croutine.c）     */
#define configGENERATE_RUN_TIME_STATS           0
#define configUSE_TRACE_FACILITY                0
#define configUSE_STATS_FORMATTING_FUNCTIONS    0

/* ── Cortex-M3 中断优先级 ───────────────────────────────────────────────
 * STM32F1 的 NVIC 只实现高 4 位优先级（configPRIO_BITS = 4），共 0~15 级，
 * 数字越小优先级越高。main() 里已调用 NVIC_PriorityGroupConfig(NVIC_PriorityGroup_4)，
 * 4 位全部用作抢占优先级（没有子优先级）。
 *
 * configKERNEL_INTERRUPT_PRIORITY：
 *   SysTick / PendSV 用于 FreeRTOS 切换任务，设成最低的 15 级，
 *   这样任何硬件中断都能抢占它们。
 * configMAX_SYSCALL_INTERRUPT_PRIORITY：
 *   优先级数值 >= 5 的中断，才可以调用 xxxFromISR() 的 FreeRTOS API；
 *   优先级 0~4 的中断"不受内核临界区屏蔽"，但绝不能在里调用 FreeRTOS 函数。
 *   本工程只有轮询式 USART 和 DHT11，没有开任何外设中断。 */
#define configPRIO_BITS                         4
#define configKERNEL_INTERRUPT_PRIORITY         ( 15 << ( 8 - configPRIO_BITS ) )
#define configMAX_SYSCALL_INTERRUPT_PRIORITY    ( 5  << ( 8 - configPRIO_BITS ) )

/* ── 中断向量映射 ───────────────────────────────────────────────────────
 * 启动文件 startup_stm32f10x_hd.s 里的 SVC_Handler / PendSV_Handler /
 * SysTick_Handler 都是 [WEAK] 空函数。这里用宏把 port.c 里的三个移植函数
 * 改名成向量表里的名字，链接时就会覆盖弱定义，任务切换和节拍才能跑起来。
 * ★ 工程里不能再有别的源文件定义这三个同名函数（比如旧的 bsp_systick.c）。 */
#define vPortSVCHandler                         SVC_Handler
#define xPortPendSVHandler                      PendSV_Handler
#define xPortSysTickHandler                     SysTick_Handler

/* ── 断言 ───────────────────────────────────────────────────────────────
 * 参数非法 / 栈溢出 / 优先级配错时停在这里，方便 Keil 调试时看出问题位置。 */
#define configASSERT( x ) \
    if( ( x ) == 0 ) { portDISABLE_INTERRUPTS(); for( ;; ); }

#endif /* FREERTOS_CONFIG_H */