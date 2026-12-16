#ifndef __BSP_KEY_H
#define __BSP_KEY_H

/* ============================================================================
 * 文件：bsp_key.h
 * 作用：按键引脚定义 + 读取接口
 *
 * 硬件（野火 F103 指南者原理图）：
 *   K1（丝印 KEY1）-> PA0      外部 4.7K 下拉，按下接 3V3 -> 【高电平有效】
 *   K2（丝印 KEY2）-> PC13     同上，高电平有效
 *
 * 和旧版 bsp_key.c 的区别：
 *   旧版 KEY_Scan() 里用 Delay_ms 死等松手，会把整个任务卡住；
 *   本工程把"消抖"搬到 KeyTask 里用 vTaskDelay 采样完成，
 *   这里只保留一个"立刻读电平"的 KEY_IsPressed()，不阻塞。
 * ==========================================================================*/

#include "stm32f10x.h"

#define KEY1_GPIO_CLK    RCC_APB2Periph_GPIOA
#define KEY1_GPIO_PORT   GPIOA
#define KEY1_GPIO_PIN    GPIO_Pin_0

#define KEY2_GPIO_CLK    RCC_APB2Periph_GPIOC
#define KEY2_GPIO_PORT   GPIOC
#define KEY2_GPIO_PIN    GPIO_Pin_13

#define KEY_ON_LEVEL     Bit_SET     /* 按下 = 高电平（外部下拉、按下接 3V3） */

void    KEY_GPIO_Config(void);   /* 初始化 PA0 / PC13 为浮空输入 */
uint8_t KEY_IsPressed(GPIO_TypeDef *GPIOx, uint16_t GPIO_Pin);  /* 1=按着 0=松开 */

#endif /* __BSP_KEY_H */