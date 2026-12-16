#ifndef __DHT11_H
#define __DHT11_H

/* ============================================================================
 * 文件：dht11.h
 * 作用：DHT11 温湿度传感器（单总线）驱动 —— 引脚定义 + 对外接口
 *
 * 硬件：野火 F103 指南者（STM32F103VET6）+ DHT11
 *   VCC  -> 3.3V   （★ PE6 不是 5V 容忍脚，VCC 和上拉都只能接 3.3V）
 *   GND  -> GND
 *   DATA -> PE6    （单总线：一根线既发命令又收数据，双向通信）
 *   上拉 -> DATA 与 3.3V 之间接 4.7kΩ（成品模块一般已焊好；裸传感器必须外接）
 *
 * 用法：
 *   DHT11_Init();                        // 上电初始化一次
 *   DHT11_Data d;
 *   if (DHT11_Read(&d) == DHT11_OK) { ... 用 d.hum_int / d.temp_int ... }
 *   两次 DHT11_Read 之间至少间隔 1 秒（示例里用 2 秒）。
 * ==========================================================================*/

#include "stm32f10x.h"

/* ── 引脚定义（换引脚只改这三行）───────────────────────────────────────── */
#define DHT11_GPIO_CLK    RCC_APB2Periph_GPIOE
#define DHT11_GPIO_PORT   GPIOE
#define DHT11_GPIO_PIN    GPIO_Pin_6

/* ── DHT11_Read 的返回值 ────────────────────────────────────────────────── */
#define DHT11_OK               0U   /* 读取成功，校验通过                     */
#define DHT11_ERR_NO_RESPONSE  1U   /* 传感器没有应答：接线/供电/上拉有问题   */
#define DHT11_ERR_TIMEOUT      2U   /* 读位过程中等电平超时：时序被打断       */
#define DHT11_ERR_CHECKSUM     3U   /* 校验和不符：这一帧作废，重读即可       */

/* ── 一次读取得到的温湿度 ───────────────────────────────────────────────── */
typedef struct
{
    uint8_t hum_int;    /* 湿度整数部分，单位 %RH，如 52                     */
    uint8_t hum_dec;    /* 湿度小数部分（DHT11 固定为 0）                    */
    uint8_t temp_int;   /* 温度整数部分，单位 ℃，如 24                       */
    uint8_t temp_dec;   /* 温度小数部分低 4 位（DHT11 固定为 0）             */
} DHT11_Data;

void    DHT11_Init(void);
uint8_t DHT11_Read(DHT11_Data *data);

#endif /* __DHT11_H */
