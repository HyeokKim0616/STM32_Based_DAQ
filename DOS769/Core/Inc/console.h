/*
 * console.h - LCD 텍스트 콘솔 (DOS의 "텍스트 모드 화면")
 *
 * 800x480 화면을 8x16 글자 칸으로 나누면 100열 x 30행이 됩니다.
 * 진짜 PC의 VGA 텍스트 모드(80x25)처럼, 화면을 "글자 + 색 속성" 칸의 배열로 다룹니다.
 */
#ifndef CONSOLE_H
#define CONSOLE_H

#include <stdint.h>

/* CGA/EGA 16색 팔레트 번호 (DOS 시절 색 번호와 같습니다) */
enum {
    CON_BLACK = 0, CON_BLUE, CON_GREEN, CON_CYAN,
    CON_RED, CON_MAGENTA, CON_BROWN, CON_LIGHTGRAY,
    CON_DARKGRAY, CON_LIGHTBLUE, CON_LIGHTGREEN, CON_LIGHTCYAN,
    CON_LIGHTRED, CON_LIGHTMAGENTA, CON_YELLOW, CON_WHITE
};

/* 속성 바이트 = (배경색 << 4) | 글자색 : VGA 텍스트 모드와 같은 형식 */
#define CON_ATTR(fg, bg)   ((uint8_t)(((bg) << 4) | (fg)))

void console_init(uint32_t *framebuffer, uint32_t width, uint32_t height);
int  console_ready(void);

void console_putc(char c);
void console_write(const char *buf, int len);
void console_puts(const char *s);

void console_clear(void);
void console_set_attr(uint8_t attr);
uint8_t console_get_attr(void);
void console_goto(int col, int row);
int  console_cols(void);
int  console_rows(void);

/* 커서 높이(픽셀, 1~16). 2 = 밑줄(기본), 8 = 반 블록 (DOS의 삽입 모드 커서) */
void console_set_cursor(int height);

/* 메인 루프에서 자주 불러 주면 커서가 깜빡입니다 */
void console_poll(void);

#endif /* CONSOLE_H */
