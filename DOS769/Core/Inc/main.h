/*
 * main.h - DOS769 공통 헤더
 *
 * DOS769: STM32F769I-DISCO 위에서 만드는 학습용 DOS 스타일 OS
 */
#ifndef MAIN_H
#define MAIN_H

#include "stm32f7xx_hal.h"
#include "stm32f769i_discovery.h"
#include "stm32f769i_discovery_lcd.h"

#define DOS769_NAME     "DOS769"
#define DOS769_VERSION  "0.1"

void Error_Handler(void);

#endif /* MAIN_H */
