/*
 * uart.h - ST-LINK 가상 COM 포트(USART1) 드라이버
 *
 * 보드를 USB로 PC에 연결하면 ST-LINK가 "STMicroelectronics STLink Virtual COM Port"
 * 라는 COM 포트를 만들어 줍니다. 이 포트가 MCU의 USART1(PA9=TX, PA10=RX)에 연결되어 있습니다.
 */
#ifndef UART_H
#define UART_H

#include <stdint.h>

void uart_init(uint32_t baudrate);
void uart_putc(char c);
void uart_write(const char *buf, int len);
int  uart_getc(void);          /* 받은 글자가 없으면 -1 (기다리지 않음) */

#endif /* UART_H */
