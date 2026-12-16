#ifndef __APP_CONFIG_H
#define __APP_CONFIG_H

/* ============================================================================
 * 文件：app_config.h
 * 作用：应用层所有可调参数集中在这里——任务优先级、栈大小、周期、报警阈值。
 *       改参数只改这个文件，不用到各个 .c 里翻。
 * ==========================================================================*/

/* ── 任务优先级（0 是空闲任务，数值越大优先级越高，最大 6）────────────────
 * 原则：
 *   CtrlTask 是"大脑"，最高，事件一到立刻处理；
 *   按键、串口、显示、蜂鸣器、传感器都是干活的，同一档；
 *   ReportTask 只是打印，最慢也没关系，放最低。
 * DHT11 放低一档：它读一次会关中断约 5ms，优先级低一点，别抢控制任务。 */
#define TASK_PRIO_CTRL      3
#define TASK_PRIO_LED       2
#define TASK_PRIO_BEEP      2
#define TASK_PRIO_KEY       2
#define TASK_PRIO_CMD       2
#define TASK_PRIO_DHT11     1
#define TASK_PRIO_REPORT    1

/* ── 任务栈大小（单位：字 = 4 字节；比如 128 就是 512 字节）──────────────
 * 这是给任务函数里的局部变量、函数调用嵌套留的空间，不是堆空间。
 * 溢出会被 configCHECK_FOR_STACK_OVERFLOW 抓到（进钩子死循环）。 */
#define TASK_STACK_CTRL     192
#define TASK_STACK_LED      128
#define TASK_STACK_BEEP     128
#define TASK_STACK_KEY      128
#define TASK_STACK_CMD      160
#define TASK_STACK_DHT11    160
#define TASK_STACK_REPORT   192

/* ── 队列长度 ───────────────────────────────────────────────────────────
 * xAppQueue：按键/串口命令/传感器结果都往这里送，CtrlTask 统一消费；
 * 传感器每 2 秒才来一条，队列长度 8 足够，偶尔满就用 0 超时丢弃不卡任务。
 * 打印队列长度 4：串口 115200 发一行约 3ms，正常不会堆积。 */
#define APP_QUEUE_LENGTH    8
#define PRINT_QUEUE_LENGTH  4

/* ── 各任务周期（毫秒）────────────────────────────────────────────────── */
#define KEY_SCAN_PERIOD_MS      10    /* 按键每 10ms 采一次                     */
#define KEY_DEBOUNCE_SAMPLES    3     /* 连续 3 次相同（30ms）才认，消抖         */
#define CMD_POLL_PERIOD_MS      10    /* 串口命令任务每 10ms 查一次接收寄存器   */
#define DHT11_READ_PERIOD_MS    2000  /* DHT11 每 2 秒读一次（两次至少隔 1 秒）  */

#define LED_AUTO_PERIOD_MS      500   /* 自动模式：每 500ms 换一种颜色           */
#define LED_ALARM_PERIOD_MS     100   /* 报警模式：红灯每 100ms 闪一下           */

/* ── 报警阈值（超过就进入声光报警）──────────────────────────────────────
 * 室内正常范围：温度 15~30℃、湿度 40%~80%RH，这里按"偏高报警"简单设定。
 * 想让板子立刻演示报警，可以临时把阈值改小，或者对着 DHT11 哈气。 */
#define TEMP_HIGH_LIMIT         30    /* 温度 >= 30℃ 报警                        */
#define HUM_HIGH_LIMIT          80    /* 湿度 >= 80%RH 报警                      */

#endif /* __APP_CONFIG_H */