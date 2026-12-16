#include "dht11.h"

/* ============================================================================
 * 文件：dht11.c
 * 作用：DHT11 单总线温湿度读取（STM32F103 标准外设库 V3.5.0）
 *
 * 一次完整读数约 25ms，过程如下：
 *   1) 主机拉低总线 >=18ms（这里 20ms）作为起始信号；
 *   2) 主机释放总线（开漏写 1 + 切输入），传感器回 83µs 低 + 87µs 高 作为应答；
 *   3) 传感器连发 40bit（5 字节，高位在前）：
 *        字节0 湿度整数 | 字节1 湿度小数 | 字节2 温度整数
 *        字节3 温度小数（bit7 为符号位）| 字节4 校验和
 *   4) 每一位先低 54µs，再看高电平宽度：约 24µs = 0，约 71µs = 1，
 *      本驱动以 50µs 为分界；
 *   5) 校验和 = 前 4 字节之和的低 8 位，与第 5 字节相等才认为这帧有效。
 *
 * 计时：用 Cortex-M3 内核自带的 DWT 周期计数器（每个时钟周期 +1，
 *   72MHz 下 1µs = 72）。它是内核调试组件，不是 TIM1~TIM8，也不占用 SysTick。
 * ==========================================================================*/

/* ── DWT 寄存器（这一版 core_cm3.h 没有定义 DWT，这里直接给地址）──────── */
#define DWT_CTRL_ADDR      (*(volatile uint32_t *)0xE0001000UL)  /* 控制寄存器   */
#define DWT_CYCCNT_ADDR    (*(volatile uint32_t *)0xE0001004UL)  /* 周期计数器   */
#define DEMCR_ADDR         (*(volatile uint32_t *)0xE000EDFCUL)  /* 调试异常控制 */
#define DEMCR_TRCENA       (1UL << 24)                           /* bit24：开跟踪时钟 */
#define DWT_CYCCNTENA      (1UL << 0)                            /* bit0 ：使能计数   */

/* 72MHz 下 1µs 对应多少个时钟周期（SystemCoreClock 由 SystemInit 配成 72000000） */
#define DHT11_CYC_PER_US   (SystemCoreClock / 1000000UL)

/* 等电平变化的超时上限：正常最长是 87µs 的应答高电平，100µs 足够。
 * 真没接传感器时靠它跳出来，避免卡死在 while 里。 */
#define DHT11_TIMEOUT_US   100UL

/* 数据位 0/1 的分界：高电平约 24µs 判 0，约 71µs 判 1，取中间值 50µs */
#define DHT11_BIT_MIN_US   50UL

/* ── 微秒 / 毫秒延时（忙等 DWT 计数，不依赖 SysTick）───────────────────── */
static void dht11_delay_us(uint32_t us)
{
    uint32_t start = DWT_CYCCNT_ADDR;
    uint32_t ticks = us * DHT11_CYC_PER_US;

    while ((uint32_t)(DWT_CYCCNT_ADDR - start) < ticks)
    {
    }
}

static void dht11_delay_ms(uint32_t ms)
{
    while (ms > 0UL)
    {
        dht11_delay_us(1000UL);
        ms--;
    }
}

/* ── 把 PE6 切到指定模式 ──────────────────────────────────────────────────
 *   GPIO_Mode_Out_OD      开漏输出：主机发命令（写 0 拉低，写 1 = 释放总线）
 *   GPIO_Mode_IN_FLOATING 浮空输入：主机松口，听传感器说
 * 单总线就是靠"同一根线在输出/输入之间来回切"实现的。 */
static void dht11_set_mode(GPIOMode_TypeDef mode)
{
    GPIO_InitTypeDef GPIO_InitStructure;

    GPIO_InitStructure.GPIO_Pin   = DHT11_GPIO_PIN;
    GPIO_InitStructure.GPIO_Mode  = mode;
    GPIO_InitStructure.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_Init(DHT11_GPIO_PORT, &GPIO_InitStructure);
}

/* ── 等总线变成指定电平，带超时 ──────────────────────────────────────────
 * want = Bit_SET 等变高，want = Bit_RESET 等变低
 * 返回 1 = 等到了；0 = 超过 100µs 没等到（说明时序错或传感器没接） */
static uint8_t dht11_wait_level(uint8_t want)
{
    uint32_t start = DWT_CYCCNT_ADDR;
    uint32_t ticks = DHT11_TIMEOUT_US * DHT11_CYC_PER_US;

    while (GPIO_ReadInputDataBit(DHT11_GPIO_PORT, DHT11_GPIO_PIN) != want)
    {
        /* 无符号减法自动处理计数器溢出回绕 */
        if ((uint32_t)(DWT_CYCCNT_ADDR - start) > ticks)
        {
            return 0U;
        }
    }
    return 1U;
}

/**
  * @brief  初始化 PE6 并启动 DWT 微秒计时（上电调用一次）
  * @note   初始化后总线空闲为高电平（开漏写 1，由上拉电阻拉到 3.3V）
  */
void DHT11_Init(void)
{
    /* ① 开 GPIOE 时钟：不开时钟，后面写 PE6 的寄存器一律无效 */
    RCC_APB2PeriphClockCmd(DHT11_GPIO_CLK, ENABLE);

    /* ② 启动 DWT 周期计数器：先开跟踪时钟(TRCENA) → 清零 → 使能计数 */
    DEMCR_ADDR      |= DEMCR_TRCENA;
    DWT_CYCCNT_ADDR  = 0UL;
    DWT_CTRL_ADDR   |= DWT_CYCCNTENA;

    /* ③ PE6 配成开漏输出并写 1 = 释放总线，空闲高电平靠上拉电阻维持 */
    dht11_set_mode(GPIO_Mode_Out_OD);
    GPIO_SetBits(DHT11_GPIO_PORT, DHT11_GPIO_PIN);
}

/**
  * @brief  读取一次温湿度
  * @param  data : 输出，存放湿度整数/小数、温度整数/小数（不能传 NULL）
  * @retval DHT11_OK / DHT11_ERR_NO_RESPONSE / DHT11_ERR_TIMEOUT / DHT11_ERR_CHECKSUM
  * @note   两次调用之间至少间隔 1 秒（DHT11 硬性要求），建议 2 秒。
  *         读取期间会短暂关中断（约 5ms），读完恢复原来的中断状态。
  */
uint8_t DHT11_Read(DHT11_Data *data)
{
    uint8_t  buf[5];
    uint8_t  i, j;
    uint32_t start, width;
    uint32_t primask;
    uint8_t  sum;

    for (i = 0U; i < 5U; i++)
    {
        buf[i] = 0U;
    }

    /* ── 第 1 步：起始信号 —— 拉低 20ms（要求 18~30ms）────────────────── */
    dht11_set_mode(GPIO_Mode_Out_OD);
    GPIO_ResetBits(DHT11_GPIO_PORT, DHT11_GPIO_PIN);
    dht11_delay_ms(20UL);

    /* 接下来的应答和 40bit 都是 µs 级时序，先把中断关掉（保存原状态，读完恢复）
     * 防止 1ms 的 SysTick 等中断插进来把高电平宽度量错。 */
    primask = __get_PRIMASK();
    __disable_irq();

    /* ── 第 2 步：释放总线并切输入，准备听传感器 ──────────────────────── */
    GPIO_SetBits(DHT11_GPIO_PORT, DHT11_GPIO_PIN);   /* 开漏写 1 = 释放 */
    dht11_set_mode(GPIO_Mode_IN_FLOATING);

    /* ── 第 3 步：应答 = 83µs 低 + 87µs 高 ───────────────────────────── */
    if (dht11_wait_level(Bit_RESET) == 0U)           /* 等传感器拉低：没等到 = 没应答 */
    {
        __set_PRIMASK(primask);
        return DHT11_ERR_NO_RESPONSE;
    }
    if (dht11_wait_level(Bit_SET) == 0U)             /* 83µs 应答低结束，变高 */
    {
        __set_PRIMASK(primask);
        return DHT11_ERR_TIMEOUT;
    }
    if (dht11_wait_level(Bit_RESET) == 0U)           /* 87µs 应答高结束，变低 = 第 1 位开始 */
    {
        __set_PRIMASK(primask);
        return DHT11_ERR_TIMEOUT;
    }

    /* ── 第 4 步：读 40bit（5 字节 × 8 位，高位先发）───────────────────── */
    for (i = 0U; i < 5U; i++)
    {
        for (j = 0U; j < 8U; j++)
        {
            if (dht11_wait_level(Bit_SET) == 0U)     /* 等 54µs 低电平结束，变高 */
            {
                __set_PRIMASK(primask);
                return DHT11_ERR_TIMEOUT;
            }

            start = DWT_CYCCNT_ADDR;                 /* 高电平开始计时 */
            if (dht11_wait_level(Bit_RESET) == 0U)   /* 等这一位的高电平结束 */
            {
                __set_PRIMASK(primask);
                return DHT11_ERR_TIMEOUT;
            }
            width = (DWT_CYCCNT_ADDR - start) / DHT11_CYC_PER_US;

            buf[i] <<= 1;                            /* 先到的位在最高位 */
            if (width >= DHT11_BIT_MIN_US)
            {
                buf[i] |= 1U;                        /* 高电平宽（约 71µs）→ 1 */
            }
        }
    }

    __set_PRIMASK(primask);                          /* 恢复中断 */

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

    /* 读完保持输入状态，总线靠上拉维持高电平，等待下一次读取 */
    return DHT11_OK;
}

/*********************************************END OF FILE**********************/
