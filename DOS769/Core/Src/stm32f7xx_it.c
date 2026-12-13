/*
 * stm32f7xx_it.c - 예외(Exception)와 인터럽트 핸들러
 *
 * Cortex-M은 예외가 생기면 벡터 테이블(startup 파일)에 적힌 이 함수들로 점프합니다.
 */
#include "main.h"

void NMI_Handler(void)
{
    while (1) { }
}

/* 잘못된 메모리 접근 같은 심각한 오류. 빨간 LED를 켜고 멈춥니다.
 * 디버거로 멈춰서 SCB->CFSR, SCB->HFSR 레지스터를 보면 원인을 알 수 있습니다. */
void HardFault_Handler(void)
{
    BSP_LED_On(LED_RED);
    while (1) { }
}

void MemManage_Handler(void)  { HardFault_Handler(); }
void BusFault_Handler(void)   { HardFault_Handler(); }
void UsageFault_Handler(void) { HardFault_Handler(); }

/* 5단계에서 여기에 DOS의 INT 21h 같은 시스템 콜을 만들 예정입니다 */
void SVC_Handler(void)      { }
void DebugMon_Handler(void) { }
void PendSV_Handler(void)   { }

/* 1ms마다 불립니다. HAL_Delay()와 HAL_GetTick()이 이 카운터를 씁니다. */
void SysTick_Handler(void)
{
    HAL_IncTick();
}
