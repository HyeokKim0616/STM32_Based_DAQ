/*
 * uart.c - USART1 (ST-LINK 가상 COM 포트) 드라이버
 *
 * 1단계(폴링)의 문제
 *   USART1은 받은 글자를 담는 칸(RDR)이 1개뿐입니다. 115200bps에서는 글자가 약 87us마다 오는데,
 *   메인 루프가 화면 스크롤(수 ms)처럼 오래 걸리는 일을 하는 동안 RDR을 못 읽으면
 *   다음 글자가 덮쳐서 오버런(ORE)이 생기고 글자를 잃습니다.
 *
 * 2단계(인터럽트 + 링 버퍼)
 *   글자가 도착하면 하드웨어가 CPU를 잠깐 멈추고 USART1_IRQHandler()를 실행합니다.
 *   핸들러는 RDR을 바로 읽어 링 버퍼(512바이트)에 넣고 끝납니다 (1us 정도).
 *   메인 루프는 한가할 때 링 버퍼에서 꺼내 갑니다. 그래서 잠깐 바빠도 글자를 잃지 않습니다.
 *
 *     PC 터미널 -> USART1 RDR -> [인터럽트] -> rx 링 버퍼 -> uart_getc() -> keyboard.c
 *
 * 송신은 아직 폴링입니다. (송신 인터럽트 + 링 버퍼는 연습 과제)
 */
#include "uart.h"
#include "ringbuf.h"
#include "stm32f7xx_hal.h"

#define UART_IRQ_PRIORITY  5      /* 0이 가장 높음. SysTick(15)보다 높게 */

static UART_HandleTypeDef huart1;

static uint8_t  rx_mem[UART_RX_BUF_SIZE];
static ringbuf_t rx_rb;
static volatile uart_stats_t stats;

void uart_init(uint32_t baudrate)
{
    rb_init(&rx_rb, rx_mem, sizeof(rx_mem));   /* 인터럽트를 켜기 전에 버퍼부터 준비 */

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
    if (HAL_UART_Init(&huart1) != HAL_OK)
        return;

    /* 이전에 남은 오류 플래그를 지우고 "글자가 오면 인터럽트(RXNEIE)"를 켭니다.
     * RXNEIE는 오버런(ORE)이 생겼을 때도 인터럽트를 일으킵니다. */
    USART1->ICR = USART_ICR_ORECF | USART_ICR_FECF | USART_ICR_NCF | USART_ICR_PECF;
    USART1->CR1 |= USART_CR1_RXNEIE;

    /* NVIC(인터럽트 관리자)에서 USART1 인터럽트를 허용합니다 */
    HAL_NVIC_SetPriority(USART1_IRQn, UART_IRQ_PRIORITY, 0);
    HAL_NVIC_EnableIRQ(USART1_IRQn);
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

/*
 * USART1 인터럽트 핸들러
 *   이름이 startup_stm32f769xx.s의 벡터 테이블에 적힌 것과 똑같아야 CPU가 찾아옵니다.
 *   인터럽트 핸들러는 짧게! 여기서 printf를 부르거나 화면을 그리면 안 됩니다.
 */
void USART1_IRQHandler(void)
{
    uint32_t isr = USART1->ISR;

    /* 오류 플래그는 지우지 않으면 수신이 멈추거나 인터럽트가 계속 다시 걸립니다 */
    if (isr & (USART_ISR_ORE | USART_ISR_FE | USART_ISR_NE | USART_ISR_PE)) {
        if (isr & USART_ISR_ORE)
            stats.overrun++;
        if (isr & (USART_ISR_FE | USART_ISR_NE | USART_ISR_PE))
            stats.errors++;
        USART1->ICR = USART_ICR_ORECF | USART_ICR_FECF | USART_ICR_NCF | USART_ICR_PECF;
    }

    if (isr & USART_ISR_RXNE) {
        uint8_t b = (uint8_t)(USART1->RDR & 0xFF);   /* RDR을 읽으면 RXNE가 자동으로 지워집니다 */
        stats.received++;
        if (!rb_put(&rx_rb, b))
            stats.dropped++;
        uint32_t n = rb_count(&rx_rb);
        if (n > stats.peak)
            stats.peak = n;
    }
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
    return rb_get(&rx_rb);
}

int uart_rx_count(void)
{
    return (int)rb_count(&rx_rb);
}

void uart_get_stats(uart_stats_t *st)
{
    /* 복사하는 도중에 인터럽트가 값을 바꾸지 않도록 잠깐 인터럽트를 끕니다 (임계 구역) */
    uint32_t primask = __get_PRIMASK();
    __disable_irq();
    st->received = stats.received;
    st->dropped  = stats.dropped;
    st->overrun  = stats.overrun;
    st->errors   = stats.errors;
    st->peak     = stats.peak;
    __set_PRIMASK(primask);
}
