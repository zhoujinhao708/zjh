/**
  ******************************************************************************
  * @file    beep_pwm.c
  * @brief   无源蜂鸣器 PWM 驱动（备用方案）
  * @note    仅当开发板/外接模块用的是“无源蜂鸣器”时才需要：
  *          无源蜂鸣器不能靠电平驱动，必须给 2 kHz 左右的方波。
  *          本例用 TIM3_CH2（PB5），2 kHz、50% 占空比。
  *          两长一短的时序仍放在 main.c 的 Beep_TwoLongOneShort() 里，
  *          把 BEEP_ON()/BEEP_OFF() 换成 BEEP_PWM_ON()/BEEP_PWM_OFF() 即可。
  * @author  周金灏
  ******************************************************************************
  */

#include "stm32f10x.h"

#define BEEP_PWM_ON()    TIM_Cmd(TIM3, ENABLE)
#define BEEP_PWM_OFF()   TIM_Cmd(TIM3, DISABLE)

void BEEP_PWM_Init(void)
{
    GPIO_InitTypeDef       GPIO_InitStructure;
    TIM_TimeBaseInitTypeDef TIM_TimeBaseStructure;
    TIM_OCInitTypeDef      TIM_OCInitStructure;

    RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOB, ENABLE);
    RCC_APB1PeriphClockCmd(RCC_APB1Periph_TIM3, ENABLE);

    /* PB5 复用推挽输出，对应 TIM3_CH2 */
    GPIO_InitStructure.GPIO_Pin   = GPIO_Pin_5;
    GPIO_InitStructure.GPIO_Mode  = GPIO_Mode_AF_PP;
    GPIO_InitStructure.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_Init(GPIOB, &GPIO_InitStructure);

    /* 72MHz / 72 = 1MHz 计数，1MHz / 500 = 2kHz 发声频率 */
    TIM_TimeBaseStructure.TIM_Period        = 499;
    TIM_TimeBaseStructure.TIM_Prescaler     = 71;
    TIM_TimeBaseStructure.TIM_ClockDivision = 0;
    TIM_TimeBaseStructure.TIM_CounterMode   = TIM_CounterMode_Up;
    TIM_TimeBaseInit(TIM3, &TIM_TimeBaseStructure);

    TIM_OCInitStructure.TIM_OCMode      = TIM_OCMode_PWM1;
    TIM_OCInitStructure.TIM_OutputState = TIM_OutputState_Enable;
    TIM_OCInitStructure.TIM_Pulse       = 250;              /* 50% 占空比 */
    TIM_OCInitStructure.TIM_OCPolarity  = TIM_OCPolarity_High;
    TIM_OC2Init(TIM3, &TIM_OCInitStructure);

    BEEP_PWM_OFF();                                          /* 默认不响 */
}
