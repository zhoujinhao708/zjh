/**
  ******************************************************************************
  * @file    main.c
  * @brief   野火 STM32F103 开发板 蜂鸣器“两长一短”报警（Keil MDK5 + 标准库）
  * @note    硬件：有源蜂鸣器，接 PC1（野火 F103-MINI，J7 31-32 跳帽盖好，
  *          J7 1-2 电位器跳帽必须拔掉，二者共用 PC1）。
  *          有源蜂鸣器经三极管驱动：PC1 低电平响、高电平停。
  *          若实际相反（上电长响或不响），互换 BEEP_ON / BEEP_OFF 即可。
  * @author  周金灏
  ******************************************************************************
  */

#include "stm32f10x.h"

/* ======================== 硬件配置 ======================== */
#define BEEP_PORT      GPIOC
#define BEEP_PIN       GPIO_Pin_1

#define BEEP_ON()      GPIO_ResetBits(BEEP_PORT, BEEP_PIN)   /* 低电平响 */
#define BEEP_OFF()     GPIO_SetBits(BEEP_PORT, BEEP_PIN)     /* 高电平停 */

/* ==================== 毫秒延时（SysTick，72MHz） ==================== */
static void delay_ms(uint32_t ms)
{
    SysTick->LOAD = 72000 - 1;                 /* 计数 72000 次 = 1 ms */
    SysTick->VAL  = 0;
    SysTick->CTRL = SysTick_CTRL_CLKSOURCE_Msk | SysTick_CTRL_ENABLE_Msk;
    while (ms--)
    {
        while (!(SysTick->CTRL & SysTick_CTRL_COUNTFLAG_Msk)) { }
    }
    SysTick->CTRL = 0;                         /* 用完关掉 */
}

/* ======================== 蜂鸣器初始化 ======================== */
static void BEEP_Init(void)
{
    GPIO_InitTypeDef GPIO_InitStructure;

    RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOC, ENABLE);

    GPIO_InitStructure.GPIO_Pin   = BEEP_PIN;
    GPIO_InitStructure.GPIO_Mode  = GPIO_Mode_Out_PP;   /* 推挽输出 */
    GPIO_InitStructure.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_Init(BEEP_PORT, &GPIO_InitStructure);

    BEEP_OFF();                                /* 上电先静音 */
}

/* ======================== 两长一短 ======================== */
static void Beep_TwoLongOneShort(void)
{
    BEEP_ON();  delay_ms(1000);  BEEP_OFF();  delay_ms(500);   /* 第 1 声：长 1 s */
    BEEP_ON();  delay_ms(1000);  BEEP_OFF();  delay_ms(500);   /* 第 2 声：长 1 s */
    BEEP_ON();  delay_ms(300);   BEEP_OFF();  delay_ms(2000);  /* 第 3 声：短 0.3 s，停 2 s */
}

/* ======================== 主函数 ======================== */
int main(void)
{
    BEEP_Init();

    while (1)
    {
        Beep_TwoLongOneShort();                /* 循环报警 */
    }
}
