#include "FreeRTOS.h"
#include "task.h"
#include "bsp_dht11.h"

/* ============================================================================
 * 文件：bsp_dht11.c
 * 作用：DHT11 单总线温湿度读取（FreeRTOS 任务中调用）
 *
 * 时序要点（对照奥松 DHT11 说明书）：
 *   1) 主机拉低总线 20ms（要求 18~30ms）发起始信号；
 *   2) 主机释放总线并切输入，传感器回 83µs 低 + 87µs 高作为应答；
 *   3) 传感器连发 40bit（5 字节，高位先发）：
 *        字节0 湿度整数 | 字节1 湿度小数 | 字节2 温度整数
 *        字节3 温度小数（bit7 为符号位）| 字节4 校验和
 *   4) 每一位先低 54µs，再看高电平宽度：约 24µs = 0，约 71µs = 1，
 *      本驱动以 50µs 为界判定；
 *   5) 校验和 = 前 4 字节之和的低 8 位，与第 5 字节相等才算有效。
 *
 * 计时：用 Cortex-M3 内核的 DWT 周期计数器（72MHz 下 1µs = 72 个周期），
 *   不占用任何 TIM 外设，也不占用 Systick（SysTick 现在归 FreeRTOS 管）。
 *
 * 在 FreeRTOS 里的两个关键改动：
 *   - 起始信号 20ms 用 vTaskDelay()：等待期间让出 CPU，其他任务照常运行；
 *   - 应答 + 40bit 读位（约 4~5ms）放在 taskENTER_CRITICAL() 临界区里：
 *     屏蔽受 FreeRTOS 管理的低优先级中断（包括 SysTick 节拍），
 *     保证 µs 级电平宽度量得准。退出临界区后中断恢复，节拍会补上。
 * ==========================================================================*/

/* DWT 寄存器（这一版 core_cm3.h 没有定义 DWT 结构体，直接给地址） */
#define DWT_CTRL_ADDR      (*(volatile uint32_t *)0xE0001000UL)
#define DWT_CYCCNT_ADDR    (*(volatile uint32_t *)0xE0001004UL)
#define DEMCR_ADDR         (*(volatile uint32_t *)0xE000EDFCUL)
#define DEMCR_TRCENA       (1UL << 24)
#define DWT_CYCCNTENA      (1UL << 0)

#define DHT11_CYC_PER_US   (SystemCoreClock / 1000000UL)
#define DHT11_TIMEOUT_US   100UL   /* 等一步电平变化的超时上限              */
#define DHT11_BIT_MIN_US   50UL    /* 高电平宽度 >=50µs 判 1，否则判 0      */

/**
  * @brief  把 PE6 切到开漏输出或浮空输入
  */
static void dht11_set_mode(GPIOMode_TypeDef mode)
{
    GPIO_InitTypeDef GPIO_InitStructure;

    GPIO_InitStructure.GPIO_Pin   = DHT11_GPIO_PIN;
    GPIO_InitStructure.GPIO_Mode  = mode;
    GPIO_InitStructure.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_Init(DHT11_GPIO_PORT, &GPIO_InitStructure);
}

/**
  * @brief  等总线变成指定电平，超时返回 0
  * @param  want: Bit_SET 等变高 / Bit_RESET 等变低
  */
static uint8_t dht11_wait_level(uint8_t want)
{
    uint32_t start = DWT_CYCCNT_ADDR;
    uint32_t ticks = DHT11_TIMEOUT_US * DHT11_CYC_PER_US;

    while (GPIO_ReadInputDataBit(DHT11_GPIO_PORT, DHT11_GPIO_PIN) != want)
    {
        if ((uint32_t)(DWT_CYCCNT_ADDR - start) > ticks)
        {
            return 0U;
        }
    }
    return 1U;
}

/**
  * @brief  初始化 PE6 并启动 DWT 周期计数器（上电调用一次）
  */
void DHT11_Init(void)
{
    RCC_APB2PeriphClockCmd(DHT11_GPIO_CLK, ENABLE);

    /* 启动 DWT：先开跟踪时钟 TRCENA，再清零计数，再使能 */
    DEMCR_ADDR      |= DEMCR_TRCENA;
    DWT_CYCCNT_ADDR  = 0UL;
    DWT_CTRL_ADDR   |= DWT_CYCCNTENA;

    /* 开漏输出写 1 = 释放总线，空闲由 4.7kΩ 上拉到高电平 */
    dht11_set_mode(GPIO_Mode_Out_OD);
    GPIO_SetBits(DHT11_GPIO_PORT, DHT11_GPIO_PIN);
}

/**
  * @brief  读取一次温湿度（在任务里调用，不可在中断里调用）
  * @param  data : 输出，存放温湿度（不能为 NULL）
  * @retval DHT11_OK / DHT11_ERR_NO_RESPONSE / DHT11_ERR_TIMEOUT / DHT11_ERR_CHECKSUM
  * @note   两次调用至少间隔 1 秒（本工程 Dht11Task 每 2 秒调一次）。
  */
uint8_t DHT11_Read(DHT11_Data *data)
{
    uint8_t  buf[5];
    uint8_t  i, j;
    uint8_t  ret;
    uint8_t  sum;
    uint32_t start;
    uint32_t width;

    for (i = 0U; i < 5U; i++)
    {
        buf[i] = 0U;
    }

    /* ── 第 1 步：起始信号，拉低 20ms ────────────────────────────────────
     * 用 vTaskDelay 而不是忙等：这 20ms 里 CPU 让给其他任务（LED、蜂鸣器、
     * 按键扫描都能跑），醒来时至少过了 20ms，仍在 18~30ms 要求内。 */
    dht11_set_mode(GPIO_Mode_Out_OD);
    GPIO_ResetBits(DHT11_GPIO_PORT, DHT11_GPIO_PIN);
    vTaskDelay(pdMS_TO_TICKS(20));

    /* ── 进入临界区：接下来的应答和 40bit 全是 µs 级时序 ────────────────
     * taskENTER_CRITICAL 会把 BASEPRI 设为 configMAX_SYSCALL_INTERRUPT_PRIORITY，
     * 屏蔽优先级数值 >=5 的中断（SysTick 是 15，也在其中）。
     * 这样 1ms 的节拍中断不会插进来把高电平宽度量错。 */
    taskENTER_CRITICAL();

    /* ── 第 2 步：释放总线并切输入 ────────────────────────────────────── */
    GPIO_SetBits(DHT11_GPIO_PORT, DHT11_GPIO_PIN);
    dht11_set_mode(GPIO_Mode_IN_FLOATING);

    ret = DHT11_OK;
    do
    {
        /* ── 第 3 步：等传感器的应答（83µs 低 + 87µs 高 + 变低）───────── */
        if (dht11_wait_level(Bit_RESET) == 0U)
        {
            ret = DHT11_ERR_NO_RESPONSE;   /* 传感器没应答 */
            break;
        }
        if (dht11_wait_level(Bit_SET) == 0U)
        {
            ret = DHT11_ERR_TIMEOUT;
            break;
        }
        if (dht11_wait_level(Bit_RESET) == 0U)
        {
            ret = DHT11_ERR_TIMEOUT;
            break;
        }

        /* ── 第 4 步：读 40bit（5 字节 × 8 位，高位先发）───────────────── */
        for (i = 0U; (i < 5U) && (ret == DHT11_OK); i++)
        {
            for (j = 0U; j < 8U; j++)
            {
                /* 等这一位 54µs 低电平结束、变高 */
                if (dht11_wait_level(Bit_SET) == 0U)
                {
                    ret = DHT11_ERR_TIMEOUT;
                    break;
                }

                /* 量高电平持续多久 */
                start = DWT_CYCCNT_ADDR;
                if (dht11_wait_level(Bit_RESET) == 0U)
                {
                    ret = DHT11_ERR_TIMEOUT;
                    break;
                }
                width = (DWT_CYCCNT_ADDR - start) / DHT11_CYC_PER_US;

                buf[i] <<= 1;
                if (width >= DHT11_BIT_MIN_US)
                {
                    buf[i] |= 1U;   /* 高电平宽（约 71µs）-> 1 */
                }
            }
        }
    } while (0);

    /* ── 退出临界区：无论成功失败都要恢复中断 ─────────────────────────── */
    taskEXIT_CRITICAL();

    if (ret != DHT11_OK)
    {
        return ret;
    }

    /* ── 第 5 步：校验和 = 前 4 字节之和的低 8 位 ────────────────────── */
    sum = (uint8_t)(buf[0] + buf[1] + buf[2] + buf[3]);
    if (sum != buf[4])
    {
        return DHT11_ERR_CHECKSUM;
    }

    data->hum_int  = buf[0];
    data->hum_dec  = buf[1];
    data->temp_int = buf[2];
    data->temp_dec = (uint8_t)(buf[3] & 0x0FU);

    /* 读完保持输入状态，总线由上拉维持高电平，等下一次起始信号 */
    return DHT11_OK;
}

/*********************************************END OF FILE**********************/