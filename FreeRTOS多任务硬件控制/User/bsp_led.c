#include "bsp_led.h"

/* ============================================================================
 * 文件：bsp_led.c
 * 作用：控制 PB5 / PB0 / PB1 三个引脚，点亮或熄灭板载 RGB LED
 *
 * 一句话记住极性：引脚低电平（0）-> 亮；高电平（1）-> 灭。
 * ==========================================================================*/

/**
  * @brief  初始化三个 LED 引脚为推挽输出，并先全部熄灭
  */
void LED_GPIO_Config(void)
{
    GPIO_InitTypeDef GPIO_InitStructure;

    RCC_APB2PeriphClockCmd(LED_GPIO_CLK, ENABLE);

    GPIO_InitStructure.GPIO_Pin   = LED_ALL_PIN;
    GPIO_InitStructure.GPIO_Mode  = GPIO_Mode_Out_PP;
    GPIO_InitStructure.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_Init(LED_GPIO_PORT, &GPIO_InitStructure);

    LED_AllOff();   /* 上电默认电平不确定，先明确熄灭 */
}

/**
  * @brief  点亮指定颜色（低电平点亮，所以用 ResetBits 清 0）
  * @param  pins: LED_R_PIN / LED_G_PIN / LED_B_PIN 或它们的按位或
  */
void LED_On(uint16_t pins)
{
    GPIO_ResetBits(LED_GPIO_PORT, pins);
}

/**
  * @brief  熄灭指定颜色（高电平熄灭）
  */
void LED_Off(uint16_t pins)
{
    GPIO_SetBits(LED_GPIO_PORT, pins);
}

void LED_AllOn(void)
{
    LED_On(LED_ALL_PIN);
}

void LED_AllOff(void)
{
    LED_Off(LED_ALL_PIN);
}

/*********************************************END OF FILE**********************/