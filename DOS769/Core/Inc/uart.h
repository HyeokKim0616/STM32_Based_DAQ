/*
 * uart.h - ST-LINK 가상 COM 포트(USART1) 드라이버
 *
 * 보드를 USB로 PC에 연결하면 ST-LINK가 "STMicroelectronics STLink Virtual COM Port"
 * 라는 COM 포트를 만들어 줍니다. 이 포트가 MCU의 USART1(PA9=TX, PA10=RX)에 연결되어 있습니다.
 *
 * 2단계부터 수신은 인터럽트 + 링 버퍼 방식입니다. 송신은 아직 폴링 방식입니다.
 */
#ifndef UART_H
#define UART_H

#include <stdint.h>

#define UART_RX_BUF_SIZE  512    /* 2의 거듭제곱. 115200bps에서 약 44ms 분량 */

typedef struct {
    uint32_t received;   /* 인터럽트가 받은 바이트 수 */
    uint32_t dropped;    /* 링 버퍼가 가득 차서 버린 바이트 수 */
    uint32_t overrun;    /* 인터럽트가 늦어서 하드웨어에서 잃은 횟수 (ORE) */
    uint32_t errors;     /* 잡음/프레임/패리티 오류 횟수 */
    uint32_t peak;       /* 링 버퍼에 가장 많이 쌓였던 바이트 수 */
} uart_stats_t;

void uart_init(uint32_t baudrate);
void uart_putc(char c);
void uart_write(const char *buf, int len);
int  uart_getc(void);          /* 받은 글자가 없으면 -1 (기다리지 않음) */
int  uart_rx_count(void);      /* 링 버퍼에 쌓여 있는 바이트 수 */
void uart_get_stats(uart_stats_t *st);

#endif /* UART_H */
