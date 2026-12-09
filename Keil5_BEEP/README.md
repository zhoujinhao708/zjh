# Keil5 蜂鸣器「两长一短」工程（STM32F103C8T6 / 野火 F103-MINI）

基于 **Keil MDK5 + STM32F10x 标准外设库 V3.5.0** 的完整工程，直接用 Keil5 打开 `Project\BEEP.uvprojx` 即可编译下载，上电后蜂鸣器循环播放「两长一短」提示音。

## 一、硬件连接

| 项目 | 说明 |
| --- | --- |
| 开发板 | 野火 F103-MINI（STM32F103C8T6） |
| 蜂鸣器 | 板载**有源**蜂鸣器，三极管驱动 |
| 控制引脚 | **PC1** |
| 跳帽 | `J7 31-32` 盖好（蜂鸣器接通 PC1）；`J7 1-2` 电位器跳帽必须拔掉，二者共用 PC1 只能接一个 |
| 有效电平 | PC1 低电平响、高电平停；若实际相反，互换 `main.c` 里的 `BEEP_ON()` / `BEEP_OFF()` |

## 二、时序

| 序号 | 响 | 停 |
| --- | --- | --- |
| 第 1 声（长） | 1000 ms | 500 ms |
| 第 2 声（长） | 1000 ms | 500 ms |
| 第 3 声（短） | 300 ms | 2000 ms（整组间隔） |

之后整组循环。

## 三、工程结构

```
Keil5_BEEP
├─ Project
│  └─ BEEP.uvprojx          Keil5 工程（Device: STM32F103C8）
├─ Start
│  ├─ startup_stm32f10x_md.s 启动文件（中容量）
│  ├─ system_stm32f10x.c/.h  系统时钟（72 MHz）
│  ├─ stm32f10x.h            CMSIS 设备头文件
│  └─ core_cm3.c/.h          Cortex-M3 内核文件
├─ Library
│  ├─ stm32f10x_gpio.c/.h    GPIO 驱动
│  └─ stm32f10x_rcc.c/.h     时钟驱动
└─ User
   ├─ main.c                 蜂鸣器两长一短主程序
   ├─ stm32f10x_conf.h       库配置（只保留 GPIO/RCC）
   └─ stm32f10x_it.c/.h      中断服务函数
```

## 四、工程配置

- Device：`STM32F103C8`，Flash 64 KB / RAM 20 KB
- 全局宏：`STM32F10X_MD,USE_STDPERIPH_DRIVER`
- 头文件路径：`.\Start;.\User;.\Library`
- 输出：`.\Objects\BEEP.hex`（已勾选 Create HEX File）

## 五、编译与下载

1. Keil5 打开 `Project\BEEP.uvprojx`；
2. 若提示缺少器件包，安装 `Keil.STM32F1xx_DFP`（Keil Pack Installer 里搜索 STM32F1）；
3. `Rebuild` 编译，0 Error；
4. 在 Options → Debug 里选你的下载器（ST-Link / DAP / J-Link），下载后复位即可听到两长一短提示音。

## 六、备注

- 本工程用的是 ST 官方标准外设库 V3.5.0，只保留蜂鸣器用到的 GPIO、RCC 驱动，体积小、便于理解。
- 若工程里已有野火的 `Delay_ms()`，可删除 `main.c` 中的 SysTick 延时函数改为调用它，避免重复配置 SysTick。
- 无源蜂鸣器需要 PWM 方波驱动，不能直接用本工程电平控制；仓库根目录的 `beep_pwm.c` 提供了 TIM3_CH2（PB5）2 kHz PWM 方案。
