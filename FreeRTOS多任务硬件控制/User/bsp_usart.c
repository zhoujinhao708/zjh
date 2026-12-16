#include "bsp_usart.h"

/* ============================================================================
 * 文件：bsp_usart.c
 * 作用：USART1 初始化和收发实现（115200 8N1，轮询方式）
 *
 * 注意：这里的发送函数内部是 while 等 TXE 标志，属于"忙等"。
 * 发一个字节约 87µs，发一行 30 字节约 2.6ms。调用方（CmdTask / ReportTask）
 * 会先拿互斥量 xUsartMutex，避免两个任务同时往串口塞字符导致输出串行错乱。
 * ==========================================================================*/

/**
  * @brief  初始化 USART1：PA9 复用推挽输出，PA10 浮空输入，115200 8N1
  */
void USART1_Config(void)
{
    GPIO_InitTypeDef  GPIO_InitStructure;
    USART_InitTypeDef USART_InitStructure;

    RCC_APB2PeriphClockCmd(USART1_GPIO_CLK | USART1_CLK, ENABLE);

    /* PA9 = TX */
    GPIO_InitStructure.GPIO_Pin   = USART1_TX_PIN;
    GPIO_InitStructure.GPIO_Mode  = GPIO_Mode_AF_PP;
    GPIO_InitStructure.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_Init(USART1_GPIO_PORT, &GPIO_InitStructure);

    /* PA10 = RX */
    GPIO_InitStructure.GPIO_Pin  = USART1_RX_PIN;
    GPIO_InitStructure.GPIO_Mode = GPIO_Mode_IN_FLOATING;
    GPIO_Init(USART1_GPIO_PORT, &GPIO_InitStructure);

    USART_InitStructure.USART_BaudRate            = USART1_BAUDRATE;
    USART_InitStructure.USART_WordLength          = USART_WordLength_8b;
    USART_InitStructure.USART_StopBits            = USART_StopBits_1;
    USART_InitStructure.USART_Parity              = USART_Parity_No;
    USART_InitStructure.USART_HardwareFlowControl = USART_HardwareFlowControl_None;
    USART_InitStructure.USART_Mode                = USART_Mode_Rx | USART_Mode_Tx;
    USART_Init(USART1, &USART_InitStructure);

    USART_Cmd(USART1, ENABLE);
}

/**
  * @brief  发送一个字节（等发送寄存器空再写）
  */
void USART1_SendByte(uint8_t ch)
{
    USART_SendData(USART1, ch);
    while (USART_GetFlagStatus(USART1, USART_FLAG_TXE) == RESET)
    {
    }
}

/**
  * @brief  发送一个以 '\0' 结尾的字符串
  */
void USART1_SendString(const char *str)
{
    while (*str != '\0')
    {
        USART1_SendByte((uint8_t)(*str));
        str++;
    }
}

/**
  * @brief  发送一个 0~255 的十进制数（不补前导 0）
  * @note   比如 52 发 "52"，7 发 "7"。省去 printf 占用的大段 Flash。
  */
void USART1_SendNum(uint8_t n)
{
    if (n >= 100U)
    {
        USART1_SendByte((uint8_t)('0' + (n / 100U)));
    }
    if (n >= 10U)
    {
        USART1_SendByte((uint8_t)('0' + ((n / 10U) % 10U)));
    }
    USART1_SendByte((uint8_t)('0' + (n % 10U)));
}

/**
  * @brief  轮询接收一个字节：收到返回 1，没收到立刻返回 0
  * @param  pByte: 收到后存到这里
  */
uint8_t USART1_ReceiveByte(uint8_t *pByte)
{
    if (USART_GetFlagStatus(USART1, USART_FLAG_RXNE) != RESET)
    {
        *pByte = (uint8_t)USART_ReceiveData(USART1);
        return 1U;
    }
    return 0U;
}

/*********************************************END OF FILE**********************/