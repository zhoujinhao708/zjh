#include "FreeRTOS.h"
#include "task.h"
#include "queue.h"
#include "semphr.h"

#include "app_config.h"
#include "app_tasks.h"
#include "bsp_led.h"
#include "bsp_beep.h"
#include "bsp_key.h"
#include "bsp_usart.h"
#include "bsp_dht11.h"

/* ============================================================================
 * 文件：app_tasks.c
 * 作用：FreeRTOS 多任务应用层 —— 7 个任务 + 4 个队列 + 1 个互斥量
 *
 * ┌──────────────┬────────┬────────────────────────────────────────────────┐
 * │ 任务          │ 优先级 │ 干什么                                          │
 * ├──────────────┼────────┼────────────────────────────────────────────────┤
 * │ KeyTask      │   2    │ 每 10ms 采样 K1/K2，消抖后把按键事件送入队列      │
 * │ CmdTask      │   2    │ 每 10ms 查串口接收，回显并把命令字符转成事件      │
 * │ Dht11Task    │   1    │ 每 2 秒读一次 DHT11，把温湿度/错误码送入队列      │
 * │ CtrlTask     │   3    │ 大脑：消费所有事件，决定 LED / 蜂鸣器该处于什么模式│
 * │ LedTask      │   2    │ 按模式控制 RGB LED（自动换色 / 全亮 / 全灭 / 报警闪）│
 * │ BeepTask     │   2    │ 按模式控制蜂鸣器（停 / 持续响 / 两长一短报警）    │
 * │ ReportTask   │   1    │ 从打印队列取消息，通过互斥量独占串口打印          │
 * └──────────────┴────────┴────────────────────────────────────────────────┘
 *
 * 为什么这样分？
 *   每个任务只做一件事，用队列传消息，互不直接改对方的状态。
 *   比如"按键被按下"和"串口收到 '2'"最终都变成事件送给 CtrlTask，
 *   由它统一决定发什么命令，避免多个任务抢着改同一个 LED 导致状态乱掉。
 * ==========================================================================*/

/* ── 全局任务间通信对象（只在本文件用，static 不让别的文件碰）─────────── */
static QueueHandle_t     xAppQueue;      /* 按键/命令/传感器结果 -> CtrlTask        */
static QueueHandle_t     xLedCmdQueue;   /* CtrlTask -> LedTask（长度 1，只存最新值）*/
static QueueHandle_t     xBeepCmdQueue;  /* CtrlTask -> BeepTask（长度 1）          */
static QueueHandle_t     xPrintQueue;    /* CtrlTask -> ReportTask（待打印内容）    */
static SemaphoreHandle_t xUsartMutex;    /* 串口互斥量：CmdTask 与 ReportTask 共享  */

/* ============================================================================
 * 任务 1：KeyTask —— 按键扫描 + 软件消抖
 * ==========================================================================*/
static void vKeyTask(void *pvParameters)
{
    GPIO_TypeDef *ports[2] = { KEY1_GPIO_PORT, KEY2_GPIO_PORT };
    uint16_t      pins[2]  = { KEY1_GPIO_PIN,  KEY2_GPIO_PIN };
    uint8_t       evts[2]  = { EVT_KEY_LED,    EVT_KEY_BEEP };

    uint8_t  lastRaw[2] = { 0U, 0U };   /* 上一次采样到的原始电平     */
    uint8_t  stable[2]  = { 0U, 0U };   /* 已经确认（消抖后）的电平   */
    uint8_t  count[2]   = { 0U, 0U };   /* 连续相同的采样次数         */
    uint8_t  i, raw;
    AppMsg_t msg;

    (void)pvParameters;

    for (;;)
    {
        for (i = 0U; i < 2U; i++)
        {
            raw = KEY_IsPressed(ports[i], pins[i]);

            if (raw != lastRaw[i])
            {
                /* 电平变了（可能是抖动）：重新计数 */
                lastRaw[i] = raw;
                count[i]   = 0U;
            }
            else if (count[i] < KEY_DEBOUNCE_SAMPLES)
            {
                count[i]++;
                if ((count[i] == KEY_DEBOUNCE_SAMPLES) && (raw != stable[i]))
                {
                    /* 连续 3 次（30ms）都一样 -> 确认电平真的变了 */
                    stable[i] = raw;
                    if (stable[i] == 1U)
                    {
                        /* 只在"松开 -> 按下"的瞬间发一次事件，按住不放不会连发 */
                        msg.type = evts[i];
                        msg.dat1 = 0U;
                        msg.dat2 = 0U;
                        (void)xQueueSend(xAppQueue, &msg, 0U);
                    }
                }
            }
        }

        vTaskDelay(pdMS_TO_TICKS(KEY_SCAN_PERIOD_MS));
    }
}

/* ============================================================================
 * 任务 2：CmdTask —— 串口命令接收
 *   收到 '0'~'5' 就回显并转成事件；其他字符只回显不处理。
 *   每 10ms 查一次接收寄存器（轮询，不用串口中断）。
 * ==========================================================================*/
static void vCmdTask(void *pvParameters)
{
    uint8_t  ch;
    AppMsg_t msg;

    (void)pvParameters;

    for (;;)
    {
        while (USART1_ReceiveByte(&ch) != 0U)
        {
            /* 回显：串口是共享的，先拿互斥量再发 */
            (void)xSemaphoreTake(xUsartMutex, portMAX_DELAY);
            USART1_SendByte(ch);
            (void)xSemaphoreGive(xUsartMutex);

            msg.dat1 = 0U;
            msg.dat2 = 0U;
            switch (ch)
            {
                case '0': msg.type = EVT_CMD_ALL_OFF;  break;
                case '1': msg.type = EVT_CMD_LED_ON;   break;
                case '2': msg.type = EVT_CMD_LED_OFF;  break;
                case '3': msg.type = EVT_CMD_BEEP_ON;  break;
                case '4': msg.type = EVT_CMD_BEEP_OFF; break;
                case '5': msg.type = EVT_CMD_LED_AUTO; break;
                default : continue;   /* 不认识的字符：已回显，不送事件 */
            }
            (void)xQueueSend(xAppQueue, &msg, 0U);
        }

        vTaskDelay(pdMS_TO_TICKS(CMD_POLL_PERIOD_MS));
    }
}

/* ============================================================================
 * 任务 3：Dht11Task —— 每 2 秒读一次温湿度
 *   成功后把 (湿度, 温度) 送 xAppQueue；失败把错误码送过去。
 * ==========================================================================*/
static void vDht11Task(void *pvParameters)
{
    DHT11_Data data;
    uint8_t    ret;
    AppMsg_t   msg;

    (void)pvParameters;

    /* 上电后 DHT11 需要约 1 秒稳定，这段时间不要读它 */
    vTaskDelay(pdMS_TO_TICKS(1000));

    for (;;)
    {
        ret = DHT11_Read(&data);

        if (ret == DHT11_OK)
        {
            msg.type = EVT_SENSOR_OK;
            msg.dat1 = data.hum_int;    /* 湿度 %RH */
            msg.dat2 = data.temp_int;   /* 温度 ℃   */
        }
        else
        {
            msg.type = EVT_SENSOR_ERR;
            msg.dat1 = ret;             /* 错误码 1/2/3 */
            msg.dat2 = 0U;
        }
        (void)xQueueSend(xAppQueue, &msg, 0U);

        /* DHT11 两次读取至少间隔 1 秒，这里取 2 秒 */
        vTaskDelay(pdMS_TO_TICKS(DHT11_READ_PERIOD_MS));
    }
}

/* ============================================================================
 * 任务 4：CtrlTask —— 中央控制（大脑）
 *   从 xAppQueue 取事件，维护"用户设定"和"报警状态"，折算成实际模式后
 *   通过 xLedCmdQueue / xBeepCmdQueue 下发给显示和蜂鸣器任务。
 *   打印内容通过 xPrintQueue 交给 ReportTask，自己不做慢速串口输出。
 * ==========================================================================*/
static void ctrl_print(uint8_t type, uint8_t dat1, uint8_t dat2)
{
    AppMsg_t msg;

    msg.type = type;
    msg.dat1 = dat1;
    msg.dat2 = dat2;
    /* 打印是辅助功能：队列满了宁可丢，也绝不阻塞控制任务 */
    (void)xQueueSend(xPrintQueue, &msg, 0U);
}

static void vCtrlTask(void *pvParameters)
{
    AppMsg_t msg;
    uint8_t  userLed  = LED_MODE_AUTO;   /* 用户想要的灯模式（不含报警） */
    uint8_t  userBeep = BEEP_MODE_OFF;   /* 用户想要的蜂鸣器模式         */
    uint8_t  alarm    = 0U;              /* 0=正常 1=超阈值报警中         */
    uint8_t  outLed, outBeep;
    uint8_t  curLed, curBeep;
    uint8_t  newAlarm, hum, temp;

    (void)pvParameters;

    /* 开机先下发一次初始模式：LED 自动换色，蜂鸣器静音 */
    outLed  = LED_MODE_AUTO;
    outBeep = BEEP_MODE_OFF;
    (void)xQueueOverwrite(xLedCmdQueue, &outLed);
    (void)xQueueOverwrite(xBeepCmdQueue, &outBeep);
    curLed  = outLed;
    curBeep = outBeep;

    for (;;)
    {
        /* 没有事件就永远睡在这里让出 CPU，其他任务随便跑 */
        if (xQueueReceive(xAppQueue, &msg, portMAX_DELAY) != pdTRUE)
        {
            continue;
        }

        switch (msg.type)
        {
            /* ── 按键事件 ─────────────────────────────────────────────── */
            case EVT_KEY_LED:
                /* K1：灯 亮/灭 翻转（自动模式按一下也先变全灭） */
                userLed = (userLed == LED_MODE_OFF) ? LED_MODE_ON : LED_MODE_OFF;
                break;

            case EVT_KEY_BEEP:
                /* K2：蜂鸣器 响/停 翻转 */
                userBeep = (userBeep == BEEP_MODE_ON) ? BEEP_MODE_OFF : BEEP_MODE_ON;
                break;

            /* ── 串口命令 ─────────────────────────────────────────────── */
            case EVT_CMD_LED_ON:   userLed  = LED_MODE_ON;   break;
            case EVT_CMD_LED_OFF:  userLed  = LED_MODE_OFF;  break;
            case EVT_CMD_LED_AUTO: userLed  = LED_MODE_AUTO; break;
            case EVT_CMD_BEEP_ON:  userBeep = BEEP_MODE_ON;  break;
            case EVT_CMD_BEEP_OFF: userBeep = BEEP_MODE_OFF; break;

            case EVT_CMD_ALL_OFF:
                userLed  = LED_MODE_OFF;
                userBeep = BEEP_MODE_OFF;
                break;

            /* ── 传感器数据 ───────────────────────────────────────────── */
            case EVT_SENSOR_OK:
                hum  = msg.dat1;
                temp = msg.dat2;

                /* 原样送打印任务：HUM:xx%RH  TEMP:xxC */
                ctrl_print(REPORT_SENSOR, hum, temp);

                /* 判断是否超阈值 */
                newAlarm = ((temp >= TEMP_HIGH_LIMIT) || (hum >= HUM_HIGH_LIMIT)) ? 1U : 0U;
                if (newAlarm != alarm)
                {
                    alarm = newAlarm;
                    if (alarm != 0U)
                    {
                        ctrl_print(REPORT_ALARM_ON, hum, temp);
                    }
                    else
                    {
                        ctrl_print(REPORT_ALARM_OFF, hum, temp);
                    }
                }
                break;

            case EVT_SENSOR_ERR:
                /* 读出错只报告，不改变报警状态（不知道真实值，不乱动） */
                ctrl_print(REPORT_SENSOR_ERR, msg.dat1, 0U);
                break;

            default:
                break;
        }

        /* 把"用户设定"和"报警"折算成 LED/蜂鸣器任务真正要执行的工作模式：
         * 只要报警成立，不管用户设了什么，都强制进报警模式；
         * 报警解除后，自动回到用户之前设定的模式。 */
        outLed  = (alarm != 0U) ? LED_MODE_ALARM  : userLed;
        outBeep = (alarm != 0U) ? BEEP_MODE_ALARM : userBeep;

        /* 只有模式变化才发命令，避免刷屏式重复入队 */
        if (outLed != curLed)
        {
            curLed = outLed;
            (void)xQueueOverwrite(xLedCmdQueue, &outLed);
        }
        if (outBeep != curBeep)
        {
            curBeep = outBeep;
            (void)xQueueOverwrite(xBeepCmdQueue, &outBeep);
        }
    }
}

/* ============================================================================
 * 任务 5：LedTask —— 按模式控制 RGB LED
 *   模式由 xLedCmdQueue 下发；同时用 20ms 的小超时等队列，
 *   这样没有新命令时也能靠"读节拍计数"完成 500ms 换色 / 100ms 闪烁。
 * ==========================================================================*/
static void vLedTask(void *pvParameters)
{
    static const uint16_t s_colors[3] = { LED_R_PIN, LED_G_PIN, LED_B_PIN };

    uint8_t    mode = 0xFFU;          /* 0xFF = 还没收到过命令，保证第一条命令生效 */
    uint8_t    colorIdx = 0U;
    uint8_t    alarmOn = 0U;
    uint8_t    cmd;
    TickType_t lastTick;

    (void)pvParameters;

    lastTick = xTaskGetTickCount();
    LED_AllOff();

    for (;;)
    {
        /* 最多等 20ms 看有没有新模式；没有也继续往下走做定时判断 */
        if (xQueueReceive(xLedCmdQueue, &cmd, pdMS_TO_TICKS(20)) == pdTRUE)
        {
            if (cmd != mode)
            {
                mode      = cmd;
                colorIdx  = 0U;
                alarmOn   = 0U;
                lastTick  = xTaskGetTickCount();

                if (mode == LED_MODE_ON)
                {
                    LED_AllOn();
                }
                else if (mode == LED_MODE_OFF)
                {
                    LED_AllOff();
                }
                else if (mode == LED_MODE_AUTO)
                {
                    LED_AllOff();
                    LED_On(s_colors[0]);   /* 自动模式先亮红色 */
                }
                else   /* LED_MODE_ALARM */
                {
                    LED_AllOff();
                }
            }
        }

        if (mode == LED_MODE_AUTO)
        {
            /* 每 500ms 换下一种颜色：红 -> 绿 -> 蓝 -> 红 ... */
            if ((xTaskGetTickCount() - lastTick) >= pdMS_TO_TICKS(LED_AUTO_PERIOD_MS))
            {
                lastTick = xTaskGetTickCount();
                colorIdx++;
                if (colorIdx >= 3U)
                {
                    colorIdx = 0U;
                }
                LED_AllOff();
                LED_On(s_colors[colorIdx]);
            }
        }
        else if (mode == LED_MODE_ALARM)
        {
            /* 报警：红灯每 100ms 翻转一次（亮 100ms、灭 100ms） */
            if ((xTaskGetTickCount() - lastTick) >= pdMS_TO_TICKS(LED_ALARM_PERIOD_MS))
            {
                lastTick = xTaskGetTickCount();
                alarmOn = (alarmOn == 0U) ? 1U : 0U;
                if (alarmOn != 0U)
                {
                    LED_On(LED_R_PIN);
                }
                else
                {
                    LED_AllOff();
                }
            }
        }
    }
}

/* ============================================================================
 * 任务 6：BeepTask —— 按模式控制蜂鸣器
 *   OFF：静音；ON：持续响；ALARM：循环"两长一短"（1s 响 0.5s 停 ×2，再 0.3s 响 + 2s 停）
 * ==========================================================================*/
typedef struct
{
    uint8_t  on;   /* 1=响 0=停 */
    uint16_t ms;   /* 这一步持续多少毫秒 */
} BeepStep_t;

static const BeepStep_t s_alarmPattern[6] =
{
    { 1U, 1000U },   /* 长 1 */
    { 0U,  500U },
    { 1U, 1000U },   /* 长 2 */
    { 0U,  500U },
    { 1U,  300U },   /* 短   */
    { 0U, 2000U }    /* 停 2 秒后循环 */
};

static void vBeepTask(void *pvParameters)
{
    uint8_t    mode = 0xFFU;   /* 0xFF = 还没收到过命令 */
    uint8_t    step = 0U;
    uint8_t    cmd;
    TickType_t stepTick;

    (void)pvParameters;

    stepTick = xTaskGetTickCount();
    BEEP_Off();

    for (;;)
    {
        if (xQueueReceive(xBeepCmdQueue, &cmd, pdMS_TO_TICKS(20)) == pdTRUE)
        {
            if (cmd != mode)
            {
                mode     = cmd;
                step     = 0U;
                stepTick = xTaskGetTickCount();

                if (mode == BEEP_MODE_ON)
                {
                    BEEP_On();
                }
                else if (mode == BEEP_MODE_OFF)
                {
                    BEEP_Off();
                }
                else   /* BEEP_MODE_ALARM：从第 0 步（先响 1 秒）开始 */
                {
                    if (s_alarmPattern[0].on != 0U)
                    {
                        BEEP_On();
                    }
                    else
                    {
                        BEEP_Off();
                    }
                }
            }
        }

        if (mode == BEEP_MODE_ALARM)
        {
            /* 当前这一步时间到，就切到下一步 */
            if ((xTaskGetTickCount() - stepTick) >= pdMS_TO_TICKS(s_alarmPattern[step].ms))
            {
                stepTick = xTaskGetTickCount();
                step++;
                if (step >= 6U)
                {
                    step = 0U;
                }
                if (s_alarmPattern[step].on != 0U)
                {
                    BEEP_On();
                }
                else
                {
                    BEEP_Off();
                }
            }
        }
    }
}

/* ============================================================================
 * 任务 7：ReportTask —— 串口打印
 *   从 xPrintQueue 取消息，拿互斥量后独占串口发送。
 *   优先级最低：就算串口在慢慢发，也不影响控制、按键和定时。
 * ==========================================================================*/
static void vReportTask(void *pvParameters)
{
    AppMsg_t msg;

    (void)pvParameters;

    for (;;)
    {
        if (xQueueReceive(xPrintQueue, &msg, portMAX_DELAY) != pdTRUE)
        {
            continue;
        }

        (void)xSemaphoreTake(xUsartMutex, portMAX_DELAY);

        switch (msg.type)
        {
            case REPORT_SENSOR:
                USART1_SendString("HUM:");
                USART1_SendNum(msg.dat1);
                USART1_SendString("%RH  TEMP:");
                USART1_SendNum(msg.dat2);
                USART1_SendString("C\r\n");
                break;

            case REPORT_SENSOR_ERR:
                USART1_SendString("DHT11 read error:");
                USART1_SendNum(msg.dat1);
                USART1_SendString("\r\n");
                break;

            case REPORT_ALARM_ON:
                USART1_SendString("!! ALARM: temp/hum over limit, alarm ON\r\n");
                break;

            case REPORT_ALARM_OFF:
                USART1_SendString("ALARM cleared, back to normal\r\n");
                break;

            default:
                break;
        }

        (void)xSemaphoreGive(xUsartMutex);
    }
}

/* ============================================================================
 * 初始化：创建队列、互斥量，再创建 7 个任务
 *   必须在 vTaskStartScheduler() 之前调用。
 * ==========================================================================*/
void App_Init(void)
{
    /* ① 队列：长度 + 每条消息字节数 */
    xAppQueue     = xQueueCreate(APP_QUEUE_LENGTH,   sizeof(AppMsg_t));
    xLedCmdQueue  = xQueueCreate(1,                  sizeof(uint8_t));
    xBeepCmdQueue = xQueueCreate(1,                  sizeof(uint8_t));
    xPrintQueue   = xQueueCreate(PRINT_QUEUE_LENGTH, sizeof(AppMsg_t));

    /* ② 互斥量：保护串口 */
    xUsartMutex = xSemaphoreCreateMutex();

    /* 创建失败直接进 configASSERT（通常是 configTOTAL_HEAP_SIZE 太小） */
    configASSERT(xAppQueue != NULL);
    configASSERT(xLedCmdQueue != NULL);
    configASSERT(xBeepCmdQueue != NULL);
    configASSERT(xPrintQueue != NULL);
    configASSERT(xUsartMutex != NULL);

    /* ③ 创建任务：函数入口、任务名、栈深度（字）、参数、优先级、句柄 */
    configASSERT(xTaskCreate(vLedTask,    "LED",    TASK_STACK_LED,    NULL, TASK_PRIO_LED,    NULL) == pdPASS);
    configASSERT(xTaskCreate(vBeepTask,   "BEEP",   TASK_STACK_BEEP,   NULL, TASK_PRIO_BEEP,   NULL) == pdPASS);
    configASSERT(xTaskCreate(vKeyTask,    "KEY",    TASK_STACK_KEY,    NULL, TASK_PRIO_KEY,    NULL) == pdPASS);
    configASSERT(xTaskCreate(vCmdTask,    "CMD",    TASK_STACK_CMD,    NULL, TASK_PRIO_CMD,    NULL) == pdPASS);
    configASSERT(xTaskCreate(vDht11Task,  "DHT11",  TASK_STACK_DHT11,  NULL, TASK_PRIO_DHT11,  NULL) == pdPASS);
    configASSERT(xTaskCreate(vReportTask, "REPORT", TASK_STACK_REPORT, NULL, TASK_PRIO_REPORT, NULL) == pdPASS);
    configASSERT(xTaskCreate(vCtrlTask,   "CTRL",   TASK_STACK_CTRL,   NULL, TASK_PRIO_CTRL,   NULL) == pdPASS);
}

/*********************************************END OF FILE**********************/