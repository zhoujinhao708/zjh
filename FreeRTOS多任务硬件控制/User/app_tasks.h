#ifndef __APP_TASKS_H
#define __APP_TASKS_H

/* ============================================================================
 * 文件：app_tasks.h
 * 作用：应用层对外接口 —— 消息类型定义 + App_Init()
 *
 * 本工程共有 7 个任务、4 个队列、1 个互斥量，数据流如下：
 *
 *   KeyTask  ──┐
 *   CmdTask  ──┼──► xAppQueue ──► CtrlTask ──┬──► xLedCmdQueue  ──► LedTask
 *   Dht11Task ─┘                （大脑）     ├──► xBeepCmdQueue ──► BeepTask
 *                                            └──► xPrintQueue   ──► ReportTask
 *
 *   串口是共享资源：CmdTask（回显）和 ReportTask（打印）都要用，
 *   用互斥量 xUsartMutex 保护，谁先拿到谁先发完。
 * ==========================================================================*/

#include "stm32f10x.h"

/* ── 送进 xAppQueue 的消息类型（CtrlTask 统一处理）───────────────────── */
#define EVT_KEY_LED          1U   /* K1：LED 亮/灭翻转                     */
#define EVT_KEY_BEEP         2U   /* K2：蜂鸣器 响/停翻转                  */
#define EVT_CMD_LED_ON       3U   /* 串口 '1'：LED 三色全亮                */
#define EVT_CMD_LED_OFF      4U   /* 串口 '2'：LED 全灭                    */
#define EVT_CMD_BEEP_ON      5U   /* 串口 '3'：蜂鸣器持续响                */
#define EVT_CMD_BEEP_OFF     6U   /* 串口 '4'：蜂鸣器停                    */
#define EVT_CMD_LED_AUTO     7U   /* 串口 '5'：LED 恢复自动换色            */
#define EVT_CMD_ALL_OFF      8U   /* 串口 '0'：全停（灯灭 + 蜂鸣器停）     */
#define EVT_SENSOR_OK        9U   /* DHT11 读成功：dat1=湿度 dat2=温度     */
#define EVT_SENSOR_ERR       10U  /* DHT11 读失败：dat1=错误码             */

/* ── LED 任务的工作模式 ──────────────────────────────────────────────── */
#define LED_MODE_AUTO        0U   /* 每 500ms 红->绿->蓝循环               */
#define LED_MODE_ON          1U   /* 三色全亮                              */
#define LED_MODE_OFF         2U   /* 全灭                                  */
#define LED_MODE_ALARM       3U   /* 报警：红灯每 100ms 闪一下             */

/* ── 蜂鸣器任务的工作模式 ────────────────────────────────────────────── */
#define BEEP_MODE_OFF        0U   /* 静音                                  */
#define BEEP_MODE_ON         1U   /* 持续响                                */
#define BEEP_MODE_ALARM      2U   /* 报警："两长一短"循环                  */

/* ── xPrintQueue 的打印消息类型 ──────────────────────────────────────── */
#define REPORT_SENSOR        1U   /* "HUM:xx%RH  TEMP:xxC"                 */
#define REPORT_SENSOR_ERR    2U   /* "DHT11 read error:x"                  */
#define REPORT_ALARM_ON      3U   /* 超阈值，进入声光报警                  */
#define REPORT_ALARM_OFF     4U   /* 恢复正常，退出声光报警                */

/* 所有队列共用的小消息结构（3 字节，结构简单、拷贝便宜） */
typedef struct
{
    uint8_t type;   /* 消息类型（上面那几组宏） */
    uint8_t dat1;   /* 附带数据 1：湿度 / 错误码 等 */
    uint8_t dat2;   /* 附带数据 2：温度 等         */
} AppMsg_t;

void App_Init(void);   /* 创建队列、互斥量并创建 7 个任务（调度器启动前调用） */

#endif /* __APP_TASKS_H */