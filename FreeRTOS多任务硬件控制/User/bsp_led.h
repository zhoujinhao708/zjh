#ifndef __BSP_LED_H
#define __BSP_LED_H

/* ============================================================================
 * 文件：bsp_led.h
 * 作用：板载 RGB 三色 LED 的引脚定义与控制接口
 *
 * 硬件（野火 F103 指南者原理图 D3）：
 *   三只 LED 阳极公共接 3V3，阴极各经限流电阻接 MCU：
 *       LED_R -> PB5     LED_G -> PB0     LED_B -> PB1
 *   所以【引脚输出低电平 = 亮，输出高电平 = 灭】，和蜂鸣器正好相反。
 * ==========================================================================*/

#include "stm32f10x.h"

#define LED_GPIO_CLK     RCC_APB2Periph_GPIOB
#define LED_GPIO_PORT    GPIOB

#define LED_R_PIN        GPIO_Pin_5
#define LED_G_PIN        GPIO_Pin_0
#define LED_B_PIN        GPIO_Pin_1
#define LED_ALL_PIN      (uint16_t)(LED_R_PIN | LED_G_PIN | LED_B_PIN)

void LED_GPIO_Config(void);   /* 初始化 PB5/PB0/PB1，并先全灭 */
void LED_AllOn(void);         /* 三色全亮（混成偏白）          */
void LED_AllOff(void);        /* 三色全灭                      */
void LED_On(uint16_t pins);   /* 点亮指定颜色（可多个用 | 拼）  */
void LED_Off(uint16_t pins);  /* 熄灭指定颜色                  */

#endif /* __BSP_LED_H */