/**
  ******************************************************************************
  * @file    stm32f10x_conf.h
  * @brief   标准外设库裁剪配置（FreeRTOS 多任务工程专用）
  *
  * 原版 stm32f10x_conf.h 会 include 全部 22 个外设头文件。
  * 本工程只用到 GPIO / RCC / USART / NVIC 四块，所以只保留这 4 个头文件，
  * Libraries/FWlib/inc 里也只放了对应的 4 个头文件，仓库更精简。
  ******************************************************************************
  */

#ifndef __STM32F10x_CONF_H
#define __STM32F10x_CONF_H

#include "stm32f10x_gpio.h"
#include "stm32f10x_rcc.h"
#include "stm32f10x_usart.h"
#include "misc.h"

/* 不使用库函数的参数检查（省 Flash，和原工程保持一致） */
#define assert_param(expr) ((void)0)

#endif /* __STM32F10x_CONF_H */