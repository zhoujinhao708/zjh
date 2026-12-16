/* ============================================================================
 * 文件：main.c
 * 作用：DHT11 示例程序 —— 每 2 秒读一次温湿度，通过 USART1 打印到电脑
 *
 * 硬件：野火 F103 指南者（STM32F103VET6）
 *   DHT11  DATA -> PE6，VCC -> 3.3V，GND -> GND，
 *          DATA 用 4.7kΩ 上拉到 3.3V（成品模块一般已焊好）
 *   串口   USART1：PA9(TX) / PA10(RX)，板载 CH340 转 USB，115200 8N1
 *
 * 串口助手设成 115200 8N1，上电约 1 秒后每 2 秒看到一行：
 *   HUM:52%RH  TEMP:24C
 * 读失败时打印错误码：
 *   DHT11 read error:1  -> 传感器没应答（查接线 / 3.3V 供电 / 上拉电阻）
 *   DHT11 read error:2  -> 等电平超时
 *   DHT11 read error:3  -> 校验和错（受干扰，下一轮会重新读）
 * ==========================================================================*/

#include "stm32f10x.h"
#include "dht11.h"

/* 这一版 core_cm3.h 没定义 DWT 结构体，这里用地址访问周期计数器 */
#define MAIN_DWT_CYCCNT   (*(volatile uint32_t *)0xE0001004UL)

/**
  * @brief  毫秒级延时（忙等 DWT 周期计数；DWT 已在 DHT11_Init() 里启动）
  * @param  ms : 要延时的毫秒数
  */
static void Delay_Ms(uint32_t ms)
{
    uint32_t start = MAIN_DWT_CYCCNT;
    uint32_t ticks = ms * (SystemCoreClock / 1000UL);

    while ((uint32_t)(MAIN_DWT_CYCCNT - start) < ticks)
    {
    }
}

/**
  * @brief  USART1 初始化：PA9 复用推挽输出(TX)，PA10 浮空输入(RX)，115200 8N1
  */
static void USART1_Init(void)
{
    GPIO_InitTypeDef  GPIO_InitStructure;
    USART_InitTypeDef USART_InitStructure;

    /* ① 开 GPIOA 和 USART1 的时钟（USART1 挂在 APB2 上）*/
    RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOA | RCC_APB2Periph_USART1, ENABLE);

    /* ② PA9 -> TX：复用推挽输出 */
    GPIO_InitStructure.GPIO_Pin   = GPIO_Pin_9;
    GPIO_InitStructure.GPIO_Mode  = GPIO_Mode_AF_PP;
    GPIO_InitStructure.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_Init(GPIOA, &GPIO_InitStructure);

    /* ③ PA10 -> RX：浮空输入 */
    GPIO_InitStructure.GPIO_Pin  = GPIO_Pin_10;
    GPIO_InitStructure.GPIO_Mode = GPIO_Mode_IN_FLOATING;
    GPIO_Init(GPIOA, &GPIO_InitStructure);

    /* ④ 串口参数：115200 波特率、8 位数据、1 位停止、无校验、无硬件流控、收发 */
    USART_InitStructure.USART_BaudRate            = 115200;
    USART_InitStructure.USART_WordLength          = USART_WordLength_8b;
    USART_InitStructure.USART_StopBits            = USART_StopBits_1;
    USART_InitStructure.USART_Parity              = USART_Parity_No;
    USART_InitStructure.USART_HardwareFlowControl = USART_HardwareFlowControl_None;
    USART_InitStructure.USART_Mode                = USART_Mode_Tx | USART_Mode_Rx;
    USART_Init(USART1, &USART_InitStructure);

    /* ⑤ 使能 USART1 */
    USART_Cmd(USART1, ENABLE);
}

/**
  * @brief  通过 USART1 发一个字节
  */
static void USART1_SendByte(uint8_t ch)
{
    USART_SendData(USART1, ch);
    while (USART_GetFlagStatus(USART1, USART_FLAG_TXE) == RESET)
    {
    }
}

/**
  * @brief  通过 USART1 发一个字符串（以 '\0' 结尾）
  */
static void USART1_SendString(const char *s)
{
    while (*s != '\0')
    {
        USART1_SendByte((uint8_t)(*s));
        s++;
    }
}

/**
  * @brief  通过 USART1 打印一个 0~255 的十进制数（不补前导 0）
  */
static void USART1_SendNum(uint8_t n)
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
  * @brief  主函数
  */
int main(void)
{
    DHT11_Data data;
    uint8_t    ret;

    USART1_Init();                 /* 串口先初始化，方便看打印 */
    DHT11_Init();                  /* PE6 + DWT 周期计数器 */

    Delay_Ms(1000UL);              /* 上电后 DHT11 需要约 1 秒稳定，期间不要读 */

    USART1_SendString("\r\nDHT11 demo start (USART1 115200 8N1)\r\n");

    while (1)
    {
        ret = DHT11_Read(&data);

        if (ret == DHT11_OK)
        {
            USART1_SendString("HUM:");
            USART1_SendNum(data.hum_int);
            USART1_SendString("%RH  TEMP:");
            USART1_SendNum(data.temp_int);
            USART1_SendString("C\r\n");
        }
        else
        {
            USART1_SendString("DHT11 read error:");
            USART1_SendNum(ret);
            USART1_SendString("\r\n");
        }

        Delay_Ms(2000UL);          /* DHT11 两次读取至少间隔 1s，这里取 2s */
    }
}

/*********************************************END OF FILE**********************/
