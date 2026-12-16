#ifndef __BSP_BEEP_H
#define __BSP_BEEP_H

/* ============================================================================
 * 文件：bsp_beep.h
 * 作用：蜂鸣器的引脚定义与控制接口
 *
 * 硬件（野火 F103 指南者原理图）：
 *   PA8 -> R19(1K) -> Q4(S8050 NPN) 基极 -> 驱动有源蜂鸣器 BEEP1。
 *   NPN 三极管：基极为高导通 -> 蜂鸣器响；基极为低截止 -> 停。
 *   板载是【有源】蜂鸣器（内部自带振荡），给高电平就一直响，
 *   不需要 PWM，也不能用它演奏不同音高。
 * ==========================================================================*/

#include "stm32f10x.h"

#define BEEP_GPIO_CLK    RCC_APB2Periph_GPIOA
#define BEEP_GPIO_PORT   GPIOA
#define BEEP_GPIO_PIN    GPIO_Pin_8

void BEEP_GPIO_Config(void);   /* 初始化 PA8 为推挽输出并先静音 */
void BEEP_On(void);            /* 高电平 -> 响                   */
void BEEP_Off(void);           /* 低电平 -> 停                   */

#endif /* __BSP_BEEP_H */