/*
 * keyboard.c - 터미널 바이트를 키 코드로 바꾸고 키 버퍼에 모읍니다 (BIOS INT 16h 흉내)
 *
 *   uart 링 버퍼(바이트) --kbd_service()--> 해석기(상태 기계) --> 키 버퍼(16칸, 16비트 키)
 *                                                                   ^
 *                                     나중: 터치/USB 키보드 --kbd_push()
 *
 * 해석기는 "지금까지 무엇을 받았나"를 상태로 기억하는 상태 기계(state machine)입니다.
 *   NORMAL --ESC--> ESC --'['--> CSI --숫자/;--> CSI --끝 글자(A,B,~ ...)--> 키 하나 완성
 *                       --'O'--> SS3 --P,Q,R,S--> F1~F4
 */
#include "keyboard.h"
#include "uart.h"
#include "stm32f7xx_hal.h"   /* HAL_GetTick(), __WFI() */
#include <stddef.h>

/* ---------------- 키 버퍼 (BIOS 0040:001E 에 있던 16칸 원형 버퍼) ---------------- */

static uint16_t keybuf[KBD_BUF_KEYS];
static uint32_t kb_head, kb_tail;      /* 둘 다 메인 루프에서만 바뀝니다 */
static uint32_t kb_overflow;

static uint32_t kb_free(void) { return KBD_BUF_KEYS - (kb_head - kb_tail); }

int kbd_push(uint16_t key)
{
    if (kb_free() == 0) {
        kb_overflow++;          /* 진짜 BIOS는 이때 "삑" 소리를 냈습니다 */
        return 0;
    }
    keybuf[kb_head++ % KBD_BUF_KEYS] = key;
    return 1;
}

uint32_t kbd_overflow_count(void) { return kb_overflow; }

/* ---------------- ASCII -> 스캔 코드 (US 키보드 배열) ---------------- */

/* 키보드 한 줄씩: 보통 글자, Shift 글자, 첫 키의 스캔 코드 */
static const struct { const char *normal, *shifted; uint8_t first; } rows[] = {
    { "1234567890-=", "!@#$%^&*()_+",  0x02 },
    { "qwertyuiop[]", "QWERTYUIOP{}",  0x10 },
    { "asdfghjkl;'`", "ASDFGHJKL:\"~", 0x1E },
    { "\\zxcvbnm,./", "|ZXCVBNM<>?",   0x2B },
};

static uint8_t ascii_to_scan(uint8_t c)
{
    if (c == ' ')
        return SC_SPACE;
    if (c >= 1 && c <= 26)                      /* Ctrl+A ~ Ctrl+Z: 그 글자 키의 스캔 코드 */
        c = (uint8_t)('a' + c - 1);
    for (size_t r = 0; r < sizeof(rows) / sizeof(rows[0]); r++)
        for (int i = 0; rows[r].normal[i]; i++)
            if (rows[r].normal[i] == c || rows[r].shifted[i] == c)
                return (uint8_t)(rows[r].first + i);
    return 0;
}

static void emit_ascii(uint8_t c)
{
    switch (c) {
    case '\r':  kbd_push(KEY_ENTER);     return;
    case '\b':
    case 0x7F:  kbd_push(KEY_BACKSPACE); return;   /* 터미널에 따라 Backspace가 7Fh(DEL) */
    case '\t':  kbd_push(KEY_TAB);       return;
    case 0x1B:  kbd_push(KEY_ESC);       return;
    default:    kbd_push(KEY(ascii_to_scan(c), c)); return;
    }
}

/* ---------------- ANSI escape sequence 해석기 ---------------- */

enum { ST_NORMAL, ST_ESC, ST_CSI, ST_SS3 };

static int      state = ST_NORMAL;
static unsigned param;          /* "ESC [ 15 ~" 의 15 */
static int      param_index;    /* ';' 뒤의 두 번째 숫자(Shift/Ctrl 정보)는 무시 */
static uint32_t esc_time;
static int      last_was_cr;

/* "ESC [ 숫자 ~" 형식 (VT220, PuTTY, Tera Term) */
static uint16_t csi_tilde_key(unsigned n)
{
    switch (n) {
    case 1: case 7:  return KEY_HOME;
    case 2:          return KEY_INS;
    case 3:          return KEY_DEL;
    case 4: case 8:  return KEY_END;
    case 5:          return KEY_PGUP;
    case 6:          return KEY_PGDN;
    case 11: case 12: case 13: case 14: case 15:
                     return KEY_F(n - 10);           /* F1~F5 */
    case 17: case 18: case 19: case 20: case 21:
                     return KEY_F(n - 11);           /* F6~F10 (16은 건너뜀) */
    case 23: case 24:
                     return KEY_F(n - 12);           /* F11, F12 */
    default:         return 0;
    }
}

/* "ESC [ A" 또는 "ESC O A" 처럼 글자 하나로 끝나는 형식 */
static uint16_t final_letter_key(uint8_t c)
{
    switch (c) {
    case 'A': return KEY_UP;
    case 'B': return KEY_DOWN;
    case 'C': return KEY_RIGHT;
    case 'D': return KEY_LEFT;
    case 'H': return KEY_HOME;
    case 'F': return KEY_END;
    case 'P': return KEY_F(1);
    case 'Q': return KEY_F(2);
    case 'R': return KEY_F(3);
    case 'S': return KEY_F(4);
    default:  return 0;
    }
}

void kbd_feed_byte(uint8_t c, uint32_t now_ms)
{
    switch (state) {
    case ST_NORMAL:
        if (c == 0x1B) {
            state = ST_ESC;
            esc_time = now_ms;
            break;
        }
        /* Enter를 CR+LF 두 바이트로 보내는 터미널이 있어서, CR 바로 뒤의 LF는 무시합니다 */
        if (c == '\n') {
            if (!last_was_cr)
                kbd_push(KEY_ENTER);
        } else {
            emit_ascii(c);
        }
        last_was_cr = (c == '\r');
        return;

    case ST_ESC:
        if (c == '[') {
            state = ST_CSI;
            param = 0;
            param_index = 0;
        } else if (c == 'O') {
            state = ST_SS3;
        } else {
            /* ESC 뒤에 다른 글자: ESC 키를 누르고 그 글자를 친 것으로 봅니다 */
            kbd_push(KEY_ESC);
            state = ST_NORMAL;
            kbd_feed_byte(c, now_ms);
            return;
        }
        break;

    case ST_CSI:
        if (c >= '0' && c <= '9') {
            if (param_index == 0 && param < 1000)
                param = param * 10 + (c - '0');
        } else if (c == ';') {
            param_index++;
        } else if (c >= 0x40 && c <= 0x7E) {        /* 끝 글자 */
            uint16_t k = (c == '~') ? csi_tilde_key(param) : final_letter_key(c);
            if (k)
                kbd_push(k);                        /* 모르는 시퀀스는 조용히 버립니다 */
            state = ST_NORMAL;
        } else {
            state = ST_NORMAL;                      /* 이상한 바이트: 포기 */
        }
        break;

    case ST_SS3: {
        uint16_t k = final_letter_key(c);
        if (k)
            kbd_push(k);
        state = ST_NORMAL;
        break;
    }
    }
    last_was_cr = 0;
}

void kbd_check_timeout(uint32_t now_ms)
{
    /* 사람이 ESC 키만 누르면 0x1B 한 바이트만 옵니다. 잠시 기다려도 '[' 가 안 오면 ESC 키입니다. */
    if (state == ST_ESC && now_ms - esc_time >= KBD_ESC_TIMEOUT) {
        kbd_push(KEY_ESC);
        state = ST_NORMAL;
    }
}

/* UART 링 버퍼의 바이트를 해석해서 키 버퍼로 옮깁니다.
 * 키 버퍼에 자리가 2칸 이상 있을 때만 꺼냅니다. 자리가 없으면 바이트는 UART 버퍼(512)에서
 * 기다리므로, 키 버퍼(16)가 작아도 글자를 잃지 않습니다. */
static void kbd_service(void)
{
    while (kb_free() >= 2) {
        int c = uart_getc();
        if (c < 0)
            break;
        kbd_feed_byte((uint8_t)c, HAL_GetTick());
    }
    kbd_check_timeout(HAL_GetTick());
}

/* ---------------- INT 16h 스타일 API ---------------- */

void kbd_init(void)
{
    kb_head = kb_tail = 0;
    kb_overflow = 0;
    state = ST_NORMAL;
    last_was_cr = 0;
}

int kbd_peek(uint16_t *key)
{
    kbd_service();
    if (kb_head == kb_tail)
        return 0;
    if (key)
        *key = keybuf[kb_tail % KBD_BUF_KEYS];
    return 1;
}

int kbd_try_get(uint16_t *key)
{
    uint16_t k;
    if (!kbd_peek(&k))
        return 0;
    kb_tail++;
    if (key)
        *key = k;
    return 1;
}

__attribute__((weak)) void kbd_idle_hook(void) { }

uint16_t kbd_get(void)
{
    uint16_t k;
    while (!kbd_try_get(&k)) {
        kbd_idle_hook();
        /* WFI(Wait For Interrupt): 인터럽트가 올 때까지 CPU를 재웁니다.
         * 1ms SysTick이나 UART 수신 인터럽트가 깨워 줍니다. 전기를 덜 쓰고 발열도 줄어듭니다. */
        __WFI();
    }
    return k;
}

const char *kbd_key_name(uint16_t key)
{
    static const char *const fnames[] = {
        "F1", "F2", "F3", "F4", "F5", "F6", "F7", "F8", "F9", "F10", "F11", "F12"
    };
    switch (key) {
    case KEY_ENTER:     return "Enter";
    case KEY_BACKSPACE: return "Backspace";
    case KEY_TAB:       return "Tab";
    case KEY_ESC:       return "Esc";
    case KEY_UP:        return "Up";
    case KEY_DOWN:      return "Down";
    case KEY_LEFT:      return "Left";
    case KEY_RIGHT:     return "Right";
    case KEY_HOME:      return "Home";
    case KEY_END:       return "End";
    case KEY_PGUP:      return "PgUp";
    case KEY_PGDN:      return "PgDn";
    case KEY_INS:       return "Ins";
    case KEY_DEL:       return "Del";
    }
    if (KEY_ASCII(key) == 0) {
        uint8_t s = KEY_SCAN(key);
        if (s >= SC_F1 && s <= SC_F10) return fnames[s - SC_F1];
        if (s == SC_F11 || s == SC_F12) return fnames[10 + s - SC_F11];
    }
    if (KEY_ASCII(key) >= 1 && KEY_ASCII(key) <= 26) {
        static char ctrl[] = "Ctrl+?";
        ctrl[5] = (char)('A' + KEY_ASCII(key) - 1);
        return ctrl;
    }
    return NULL;
}
