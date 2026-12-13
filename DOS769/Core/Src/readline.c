/*
 * readline.c - 한 줄 입력 편집기
 *
 * 화면 제어는 '\b'(커서 왼쪽)와 글자 다시 쓰기만으로 합니다.
 * 이 두 가지는 LCD 콘솔과 PC 터미널이 똑같이 이해하므로, printf 하나로 양쪽 화면이 같게 움직입니다.
 *
 *   "C:\>dir abc"      pos=5 에서 'X' 삽입
 *            ^ pos
 *   1) buf를 "dir aXbc"로 만들고
 *   2) pos부터 끝까지 "Xbc"를 다시 쓰고   -> 커서가 줄 끝에 감
 *   3) '\b'를 2번 써서 커서를 'b' 위로 되돌립니다
 */
#include "readline.h"
#include "keyboard.h"
#include "console.h"
#include <stdio.h>
#include <string.h>

#define HIST_LEN  80

static char history[READLINE_HISTORY][HIST_LEN];
static int  hist_count;           /* 저장된 개수 */
static int  hist_next;            /* 다음에 저장할 칸 */
static int  insert_mode = 1;      /* 1: 삽입, 0: 겹쳐쓰기 (진짜 DOS는 겹쳐쓰기가 기본) */

static void back(int n)
{
    while (n-- > 0)
        putchar('\b');
}

/* pos부터 끝까지 다시 쓰고, 지워진 꼬리(erase칸)는 공백으로 덮은 뒤 커서를 pos로 되돌림 */
static void redraw_tail(const char *buf, int pos, int len, int erase)
{
    for (int i = pos; i < len; i++)
        putchar(buf[i]);
    for (int i = 0; i < erase; i++)
        putchar(' ');
    back(len - pos + erase);
}

/* 줄 전체를 text로 바꿉니다 (Esc, Up/Down) */
static void replace_line(char *buf, int size, int *pos, int *len, const char *text)
{
    int old = *len;
    back(*pos);
    strncpy(buf, text, (size_t)size - 1);
    buf[size - 1] = '\0';
    *len = (int)strlen(buf);
    *pos = 0;
    redraw_tail(buf, 0, *len, old > *len ? old - *len : 0);
    for (; *pos < *len; (*pos)++)       /* 커서를 줄 끝으로 */
        putchar(buf[*pos]);
}

static void set_insert_mode(int on)
{
    insert_mode = on;
    console_set_cursor(on ? 2 : 8);      /* DOS처럼 모드에 따라 커서 모양을 바꿉니다 */
}

static void history_add(const char *line)
{
    if (line[0] == '\0')
        return;
    int last = (hist_next + READLINE_HISTORY - 1) % READLINE_HISTORY;
    if (hist_count > 0 && strcmp(history[last], line) == 0)
        return;                          /* 같은 명령을 연달아 저장하지 않음 */
    strncpy(history[hist_next], line, HIST_LEN - 1);
    history[hist_next][HIST_LEN - 1] = '\0';
    hist_next = (hist_next + 1) % READLINE_HISTORY;
    if (hist_count < READLINE_HISTORY)
        hist_count++;
}

/* back_n번째 이전 명령 (1 = 바로 전) */
static const char *history_get(int back_n)
{
    if (back_n < 1 || back_n > hist_count)
        return NULL;
    return history[(hist_next + READLINE_HISTORY - back_n) % READLINE_HISTORY];
}

int readline(char *buf, int size)
{
    int len = 0, pos = 0;
    int browse = 0;                      /* Up/Down으로 몇 번째 이전 명령을 보고 있나 */

    buf[0] = '\0';
    set_insert_mode(insert_mode);

    while (1) {
        uint16_t k = kbd_get();
        uint8_t  ch = KEY_ASCII(k);

        switch (k) {
        case KEY_ENTER:
            buf[len] = '\0';
            putchar('\n');
            history_add(buf);
            return len;

        case KEY_CTRL_C:
            printf("^C\n");
            buf[0] = '\0';
            return -1;

        case KEY_ESC:
            replace_line(buf, size, &pos, &len, "");
            browse = 0;
            break;

        case KEY_LEFT:
            if (pos > 0) { pos--; back(1); }
            break;

        case KEY_RIGHT:
            if (pos < len) putchar(buf[pos++]);
            break;

        case KEY_HOME:
            back(pos);
            pos = 0;
            break;

        case KEY_END:
            while (pos < len) putchar(buf[pos++]);
            break;

        case KEY_BACKSPACE:
            if (pos == 0)
                break;
            pos--;
            back(1);
            /* fall through - 왼쪽으로 한 칸 간 다음에는 Del과 같음 */
        case KEY_DEL:
            if (pos < len) {
                memmove(&buf[pos], &buf[pos + 1], (size_t)(len - pos - 1));
                len--;
                redraw_tail(buf, pos, len, 1);
            }
            break;

        case KEY_INS:
            set_insert_mode(!insert_mode);
            break;

        case KEY_UP:
        case KEY_DOWN: {
            int next = browse + (k == KEY_UP ? 1 : -1);
            if (next < 0 || next > hist_count)
                break;
            browse = next;
            replace_line(buf, size, &pos, &len, browse ? history_get(browse) : "");
            break;
        }

        default:
            if (k == KEY_F(3)) {
                /* DOS의 F3: 이전 명령에서 지금 길이 이후 부분을 붙여 넣기 */
                const char *prev = history_get(1);
                if (prev) {
                    int plen = (int)strlen(prev);
                    while (pos < plen && pos < size - 1) {
                        buf[pos] = prev[pos];
                        putchar(buf[pos++]);
                    }
                    if (pos > len) len = pos;
                }
                break;
            }
            if (ch < 0x20 || ch >= 0x7F)
                break;                   /* 그 밖의 특수 키는 무시 */
            if (insert_mode || pos == len) {
                if (len >= size - 1)
                    break;               /* 버퍼가 가득 참 (DOS는 여기서 삑) */
                memmove(&buf[pos + 1], &buf[pos], (size_t)(len - pos));
                buf[pos] = (char)ch;
                len++;
                putchar(buf[pos++]);             /* 새 글자를 쓰고 */
                redraw_tail(buf, pos, len, 0);   /* 밀려난 뒷부분을 다시 씀 */
            } else {
                buf[pos] = (char)ch;
                putchar(buf[pos++]);
            }
            break;
        }
    }
}
