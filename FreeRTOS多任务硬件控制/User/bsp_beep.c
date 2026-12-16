#include "bsp_beep.h"

/* ============================================================================
 * 文件：bsp_beep.c
 * 作用：控制 PA8 输出高/低电平，让有源蜂鸣器响或停（PA8 高电平有效）
 * ==========================================================================*/

/**
  * @brief  初始化 PA8 为推挽输出，并先拉低静音
  */
void BEEP_GPIO_Config(void)
{
    GPIO_InitTypeDef GPIO_InitStructure;

    RCC_APB2PeriphClockCmd(BEEP_GPIO_CLK, ENABLE);

    GPIO_InitStructure.GPIO_Pin   = BEEP_GPIO_PIN;
    GPIO_InitStructure.GPIO_Mode  = GPIO_Mode_Out_PP;
    GPIO_InitStructure.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_Init(BEEP_GPIO_PORT, &GPIO_InitStructure);

    BEEP_Off();   /* 上电先别响 */
}

void BEEP_On(void)
{
    GPIO_SetBits(BEEP_GPIO_PORT, BEEP_GPIO_PIN);
}

void BEEP_Off(void)
{
    GPIO_ResetBits(BEEP_GPIO_PORT, BEEP_GPIO_PIN);
}

/*********************************************END OF FILE**********************/