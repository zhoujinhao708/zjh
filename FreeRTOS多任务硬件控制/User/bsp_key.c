#include "bsp_key.h"

/* ============================================================================
 * 文件：bsp_key.c
 * 作用：按键 GPIO 初始化 + 立即读电平（不做消抖、不等待松手）
 *
 * 消抖放哪里了？
 *   放到 app_tasks.c 的 vKeyTask() 里：每 10ms 采一次，连续 3 次一样才认。
 *   这样等待期间用 vTaskDelay 让出 CPU，其他任务照常跑。
 * ==========================================================================*/

/**
  * @brief  初始化 KEY1(PA0) 和 KEY2(PC13) 为浮空输入
  * @note   板上已经有外部 4.7K 下拉，不需要内部上下拉。
  */
void KEY_GPIO_Config(void)
{
    GPIO_InitTypeDef GPIO_InitStructure;

    RCC_APB2PeriphClockCmd(KEY1_GPIO_CLK | KEY2_GPIO_CLK, ENABLE);

    GPIO_InitStructure.GPIO_Mode  = GPIO_Mode_IN_FLOATING;
    GPIO_InitStructure.GPIO_Speed = GPIO_Speed_50MHz;

    GPIO_InitStructure.GPIO_Pin = KEY1_GPIO_PIN;
    GPIO_Init(KEY1_GPIO_PORT, &GPIO_InitStructure);

    GPIO_InitStructure.GPIO_Pin = KEY2_GPIO_PIN;
    GPIO_Init(KEY2_GPIO_PORT, &GPIO_InitStructure);
}

/**
  * @brief  立即读一次按键电平
  * @retval 1 = 正按着（高电平），0 = 松开（低电平）
  */
uint8_t KEY_IsPressed(GPIO_TypeDef *GPIOx, uint16_t GPIO_Pin)
{
    return (GPIO_ReadInputDataBit(GPIOx, GPIO_Pin) == KEY_ON_LEVEL) ? 1U : 0U;
}

/*********************************************END OF FILE**********************/