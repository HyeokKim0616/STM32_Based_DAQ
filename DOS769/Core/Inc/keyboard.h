/*
 * keyboard.h - 키보드 입력 (DOS의 BIOS INT 16h에 해당)
 *
 * PC의 BIOS는 키를 누를 때마다 16비트 값 하나를 키 버퍼에 넣었습니다.
 *     상위 8비트(AH) = 스캔 코드 : 키보드의 "몇 번째 키"인지 (예: Enter = 1Ch)
 *     하위 8비트(AL) = ASCII    : 그 키가 만드는 글자     (예: Enter = 0Dh)
 * 화살표, F1 같은 특수 키는 글자가 없어서 ASCII = 00h 이고 스캔 코드로만 구별합니다.
 * DOS769도 똑같은 형식을 씁니다. 그래서 키 코드 표를 옛날 DOS 책에서 그대로 찾아볼 수 있습니다.
 *
 * 지금 키 입력은 PC 터미널(UART)에서 옵니다. 터미널은 화살표 키를 "ESC [ A" 같은
 * 여러 바이트(ANSI/VT100 escape sequence)로 보내므로 keyboard.c가 이것을 키 하나로 바꿉니다.
 * 나중에 터치 키보드나 USB 키보드를 붙이면 그 드라이버도 kbd_push()로 같은 버퍼에 넣으면 됩니다.
 */
#ifndef KEYBOARD_H
#define KEYBOARD_H

#include <stdint.h>

#define KEY(scan, ascii)  ((uint16_t)(((scan) << 8) | (ascii)))
#define KEY_SCAN(k)       ((uint8_t)((k) >> 8))
#define KEY_ASCII(k)      ((uint8_t)((k) & 0xFF))

/* IBM PC 키보드 스캔 코드 (Set 1) */
enum {
    SC_ESC = 0x01, SC_BACKSPACE = 0x0E, SC_TAB = 0x0F, SC_ENTER = 0x1C, SC_SPACE = 0x39,
    SC_F1 = 0x3B, SC_F2, SC_F3, SC_F4, SC_F5, SC_F6, SC_F7, SC_F8, SC_F9, SC_F10,
    SC_HOME = 0x47, SC_UP = 0x48, SC_PGUP = 0x49,
    SC_LEFT = 0x4B,               SC_RIGHT = 0x4D,
    SC_END  = 0x4F, SC_DOWN = 0x50, SC_PGDN = 0x51,
    SC_INS  = 0x52, SC_DEL = 0x53,
    SC_F11 = 0x85, SC_F12 = 0x86,
};

/* 자주 쓰는 키 */
#define KEY_ENTER      KEY(SC_ENTER, '\r')
#define KEY_BACKSPACE  KEY(SC_BACKSPACE, '\b')
#define KEY_TAB        KEY(SC_TAB, '\t')
#define KEY_ESC        KEY(SC_ESC, 0x1B)
#define KEY_CTRL_C     KEY(0x2E, 0x03)      /* C 키의 스캔 코드 + ASCII 3 */
#define KEY_UP         KEY(SC_UP, 0)
#define KEY_DOWN       KEY(SC_DOWN, 0)
#define KEY_LEFT       KEY(SC_LEFT, 0)
#define KEY_RIGHT      KEY(SC_RIGHT, 0)
#define KEY_HOME       KEY(SC_HOME, 0)
#define KEY_END        KEY(SC_END, 0)
#define KEY_PGUP       KEY(SC_PGUP, 0)
#define KEY_PGDN       KEY(SC_PGDN, 0)
#define KEY_INS        KEY(SC_INS, 0)
#define KEY_DEL        KEY(SC_DEL, 0)
#define KEY_F(n)       KEY(((n) <= 10 ? SC_F1 + (n) - 1 : SC_F11 + (n) - 11), 0)

#define KBD_BUF_KEYS      16   /* BIOS 키 버퍼(0040:001E)와 같은 16칸 */
#define KBD_ESC_TIMEOUT   50   /* ESC 뒤에 이 시간(ms) 동안 아무것도 안 오면 ESC 키 하나로 봅니다 */

void     kbd_init(void);

/* INT 16h AH=00h : 키가 올 때까지 기다렸다가 꺼냅니다 */
uint16_t kbd_get(void);
/* INT 16h AH=01h : 키가 있으면 1과 그 키를 알려 주되 꺼내지는 않습니다. 없으면 0 */
int      kbd_peek(uint16_t *key);
/* 키가 있으면 꺼내서 1, 없으면 0 (기다리지 않음) */
int      kbd_try_get(uint16_t *key);

/* 다른 입력 장치(터치, USB 키보드)가 키를 넣는 곳. 버퍼가 가득 차면 0 */
int      kbd_push(uint16_t key);
uint32_t kbd_overflow_count(void);
const char *kbd_key_name(uint16_t key);   /* "Up", "F3" 같은 이름. 특수 키가 아니면 NULL */

/* kbd_get()이 키를 기다리는 동안 계속 불립니다. main.c에서 다시 정의해서
 * LED 깜빡이기, 커서 깜빡이기 같은 일을 합니다. (weak 함수) */
void     kbd_idle_hook(void);

/* --- 내부용이지만 PC 단위 테스트를 위해 공개 --- */
void     kbd_feed_byte(uint8_t b, uint32_t now_ms);   /* 터미널 바이트 하나를 해석 */
void     kbd_check_timeout(uint32_t now_ms);          /* 홀로 온 ESC 처리 */

#endif /* KEYBOARD_H */
