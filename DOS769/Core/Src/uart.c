/*
 * uart.c - USART1 (ST-LINK 가상 COM 포트) 드라이버
 *
 * 지금은 가장 단순한 "폴링" 방식입니다.
 *   - 보낼 때: 송신 레지스터가 빌 때까지 기다렸다가 한 글자씩 넣습니다.
 *   - 받을 때: 메인 루프가 수신 플래그(RXNE)를 확인해서 글자가 있으면 가져갑니다.
 * 나중 단계에서 인터럽트 + 링 버퍼로 바꾸며 "인터럽트 기반 입력"을 배울 예정입니다.
 */
#include "uart.h"
#include "stm32f7xx_hal.h"

static UART_HandleTypeDef huart1;

void uart_init(uint32_t baudrate)
{
    huart1.Instance = USART1;
    huart1.Init.BaudRate = baudrate;
    huart1.Init.WordLength = UART_WORDLENGTH_8B;
    huart1.Init.StopBits = UART_STOPBITS_1;
    huart1.Init.Parity = UART_PARITY_NONE;
    huart1.Init.Mode = UART_MODE_TX_RX;
    huart1.Init.HwFlowCtl = UART_HWCONTROL_NONE;
    huart1.Init.OverSampling = UART_OVERSAMPLING_16;
    huart1.Init.OneBitSampling = UART_ONE_BIT_SAMPLE_DISABLE;
    huart1.AdvancedInit.AdvFeatureInit = UART_ADVFEATURE_NO_INIT;
    HAL_UART_Init(&huart1);
}

/* HAL_UART_Init()이 내부에서 불러 주는 함수: 핀과 클럭을 설정합니다 */
void HAL_UART_MspInit(UART_HandleTypeDef *huart)
{
    GPIO_InitTypeDef gpio = {0};

    if (huart->Instance != USART1)
        return;

    __HAL_RCC_GPIOA_CLK_ENABLE();
    __HAL_RCC_USART1_CLK_ENABLE();

    /* PA9 = USART1_TX, PA10 = USART1_RX (대체 기능 AF7) */
    gpio.Pin = GPIO_PIN_9 | GPIO_PIN_10;
    gpio.Mode = GPIO_MODE_AF_PP;
    gpio.Pull = GPIO_PULLUP;
    gpio.Speed = GPIO_SPEED_FREQ_HIGH;
    gpio.Alternate = GPIO_AF7_USART1;
    HAL_GPIO_Init(GPIOA, &gpio);
}

void uart_putc(char c)
{
    while (!(USART1->ISR & USART_ISR_TXE))
        ;
    USART1->TDR = (uint8_t)c;
}

void uart_write(const char *buf, int len)
{
    for (int i = 0; i < len; i++) {
        if (buf[i] == '\n')
            uart_putc('\r');   /* 터미널 프로그램을 위해 \n 앞에 \r을 붙입니다 */
        uart_putc(buf[i]);
    }
}

int uart_getc(void)
{
    /* 글자를 제때 못 읽으면 오버런 에러가 생기는데, 지우지 않으면 수신이 멈춥니다 */
    if (USART1->ISR & USART_ISR_ORE)
        USART1->ICR = USART_ICR_ORECF;

    if (USART1->ISR & USART_ISR_RXNE)
        return (int)(USART1->RDR & 0xFF);
    return -1;
}
