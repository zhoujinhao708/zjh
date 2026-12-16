#ifndef __BSP_USART_H
#define __BSP_USART_H

/* ============================================================================
 * 文件：bsp_usart.h
 * 作用：串口 USART1 的引脚定义与收发接口
 *
 * 硬件：USART1 经板载 CH340 转 USB 接电脑
 *   PA9  = TX（复用推挽输出）   PA10 = RX（浮空输入）
 *   参数：115200 8N1，无硬件流控
 *
 * 本工程所有任务共用一个串口（CmdTask 回显字符、ReportTask 打印温湿度），
 * 所以驱动层只管"发字节/收字节"，"谁能用串口"由应用层的互斥量 xUsartMutex 管。
 * 接收采用轮询标志位（不用串口中断），由 CmdTask 每 10ms 查一次。
 * ==========================================================================*/

#include "stm32f10x.h"

#define USART1_GPIO_CLK      RCC_APB2Periph_GPIOA
#define USART1_CLK           RCC_APB2Periph_USART1
#define USART1_GPIO_PORT     GPIOA
#define USART1_TX_PIN        GPIO_Pin_9
#define USART1_RX_PIN        GPIO_Pin_10
#define USART1_BAUDRATE      115200U

void    USART1_Config(void);                    /* 初始化串口                 */
void    USART1_SendByte(uint8_t ch);            /* 发一个字节                 */
void    USART1_SendString(const char *str);     /* 发一个以 '\0' 结尾的字符串 */
void    USART1_SendNum(uint8_t n);              /* 发 0~255 的十进制数        */
uint8_t USART1_ReceiveByte(uint8_t *pByte);     /* 轮询收一个字节：1=收到了   */

#endif /* __BSP_USART_H */