/* ============================================================================
 * 工程：FreeRTOS 多任务控制硬件（野火 F103 指南者 / STM32F103VET6）
 * 文件：main.c
 *
 * ── 功能概览 ────────────────────────────────────────────────────────────
 *   7 个 FreeRTOS 任务同时"并行"工作（单核轮流跑，靠调度器切换）：
 *     KeyTask    按键扫描（K1=PA0 控灯、K2=PC13 控蜂鸣器）
 *     CmdTask    串口命令接收（115200 8N1，发单字符即可，不用回车）
 *     Dht11Task  每 2 秒读一次 DHT11 温湿度（PE6）
 *     CtrlTask   中央控制：收事件、判断报警、下发模式
 *     LedTask    RGB LED：自动换色 / 全亮 / 全灭 / 报警红灯闪
 *     BeepTask   蜂鸣器：静音 / 持续响 / 报警"两长一短"
 *     ReportTask 串口打印温湿度与报警提示（和 CmdTask 共用串口，有互斥量）
 *
 * ── 串口命令（115200 8N1，发单个字符）──────────────────────────────────
 *     '1' = LED 三色全亮        '2' = LED 全灭
 *     '3' = 蜂鸣器持续响        '4' = 蜂鸣器停
 *     '5' = LED 自动换色（红->绿->蓝，每 500ms）
 *     '0' = 全停（灯灭 + 蜂鸣器停）
 *
 * ── 上电默认状态 ────────────────────────────────────────────────────────
 *   LED 自动换色（500ms 一种颜色）；蜂鸣器静音；
 *   上电约 1 秒后每 2 秒打印一行：HUM:52%RH  TEMP:24C
 *   温度 >= 30℃ 或湿度 >= 80%RH 时自动进入声光报警（红灯快闪 + 两长一短）；
 *   回到阈值以下自动解除，恢复用户之前设定的灯/蜂鸣器状态。
 *
 * ── main() 只做三件事 ───────────────────────────────────────────────────
 *   ① 配好 NVIC 优先级分组，初始化 5 个硬件模块
 *   ② 打印启动提示并调用 App_Init() 创建队列、互斥量和 7 个任务
 *   ③ 调用 vTaskStartScheduler() 把 CPU 交给 FreeRTOS，永不返回
 * ==========================================================================*/

#include "stm32f10x.h"
#include "FreeRTOS.h"
#include "task.h"

#include "app_tasks.h"
#include "bsp_led.h"
#include "bsp_beep.h"
#include "bsp_key.h"
#include "bsp_usart.h"
#include "bsp_dht11.h"

/**
  * @brief  主函数：初始化硬件 -> 创建任务 -> 启动调度器
  */
int main(void)
{
    /* ① NVIC 优先级分组必须设为 Group_4（4 位全部作抢占优先级），
     *    这是 FreeRTOS Cortex-M3 移植层的要求，必须在启动调度器前设好。 */
    NVIC_PriorityGroupConfig(NVIC_PriorityGroup_4);

    /* ② 硬件外设初始化（此时还没有任务在跑） */
    BEEP_GPIO_Config();
    LED_GPIO_Config();
    KEY_GPIO_Config();
    DHT11_Init();
    USART1_Config();

    /* ③ 启动提示（调度器还没开始，直接用轮询串口发） */
    USART1_SendString("\r\nFreeRTOS multi-task demo start (USART1 115200 8N1)\r\n");
    USART1_SendString("CMD: 1=LED on 2=LED off 3=BEEP on 4=BEEP off 5=LED auto 0=ALL off\r\n");
    USART1_SendString("KEY1(PA0): LED toggle  KEY2(PC13): BEEP toggle\r\n");

    /* ④ 创建队列、互斥量和 7 个任务 */
    App_Init();

    /* ⑤ 启动调度器：FreeRTOS 接管 CPU，按优先级调度各个任务。
     *    正常情况下永远不会返回这里。 */
    vTaskStartScheduler();

    /* 只有堆内存不够、调度器启动失败才会走到这里 */
    while (1)
    {
    }
}

/**
  * @brief  堆内存不够时的钩子函数（configUSE_MALLOC_FAILED_HOOK = 1 时由内核调用）
  * @note   一般是 configTOTAL_HEAP_SIZE 设小了，或者任务栈/队列开得太大。
  *         停在这里方便 Keil 调试时发现。
  */
void vApplicationMallocFailedHook(void)
{
    taskDISABLE_INTERRUPTS();
    for (;;)
    {
    }
}

/**
  * @brief  任务栈溢出时的钩子函数（configCHECK_FOR_STACK_OVERFLOW = 2 时调用）
  * @param  xTask    出问题的任务句柄
  * @param  pcTaskName 任务名称（可在 Keil Watch 窗口里看）
  */
void vApplicationStackOverflowHook(TaskHandle_t xTask, char *pcTaskName)
{
    (void)xTask;
    (void)pcTaskName;
    taskDISABLE_INTERRUPTS();
    for (;;)
    {
    }
}

/*********************************************END OF FILE**********************/