#ifndef __BSP_DHT11_H
#define __BSP_DHT11_H

/* ============================================================================
 * 文件：bsp_dht11.h
 * 作用：DHT11 温湿度传感器（单总线）引脚定义 + 对外接口
 *
 * 硬件（野火 F103 指南者 + DHT11）：
 *   VCC  -> 3.3V   （★ PE6 不是 5V 容忍脚，VCC 和上拉都只能接 3.3V）
 *   GND  -> GND
 *   DATA -> PE6
 *   DATA 与 3.3V 之间接 4.7kΩ 上拉（成品模块一般已焊好）
 *
 * 与上一版 dht11.c（裸机版）的区别：
 *   1) 起始信号的 20ms 低电平改用 vTaskDelay() 等待，让出 CPU 给其他任务；
 *   2) 读位期间用 taskENTER_CRITICAL()/taskEXIT_CRITICAL() 保护时序，
 *      这是 FreeRTOS 提供的临界区，退出时能正确恢复中断状态。
 *
 * 用法：
 *   DHT11_Init();                                   // 上电调用一次
 *   DHT11_Data d;
 *   if (DHT11_Read(&d) == DHT11_OK) { ... }         // 两次读取至少间隔 1 秒
 * ==========================================================================*/

#include "stm32f10x.h"

#define DHT11_GPIO_CLK     RCC_APB2Periph_GPIOE
#define DHT11_GPIO_PORT    GPIOE
#define DHT11_GPIO_PIN     GPIO_Pin_6

/* DHT11_Read 返回值 */
#define DHT11_OK               0U   /* 成功且校验通过                         */
#define DHT11_ERR_NO_RESPONSE  1U   /* 传感器没应答：查接线 / 供电 / 上拉     */
#define DHT11_ERR_TIMEOUT      2U   /* 等电平超时：时序被干扰或传感器异常     */
#define DHT11_ERR_CHECKSUM     3U   /* 校验和不对：这一帧丢弃                 */

typedef struct
{
    uint8_t hum_int;    /* 湿度整数部分，单位 %RH，如 52  */
    uint8_t hum_dec;    /* 湿度小数部分（DHT11 一般为 0）  */
    uint8_t temp_int;   /* 温度整数部分，单位 ℃，如 24     */
    uint8_t temp_dec;   /* 温度小数部分（DHT11 一般为 0）  */
} DHT11_Data;

void    DHT11_Init(void);
uint8_t DHT11_Read(DHT11_Data *data);

#endif /* __BSP_DHT11_H */