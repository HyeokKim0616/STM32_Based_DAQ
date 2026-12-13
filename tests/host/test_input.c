/*
 * test_input.c - 2단계 입력 코드를 PC에서 시험합니다 (보드 없이)
 *
 * uart_getc()와 HAL_GetTick()을 가짜로 만들어서 "터미널이 이런 바이트를 보냈다"를 흉내 내고,
 * readline()이 putchar()로 내보낸 글자를 작은 가짜 화면에 그려서 결과를 확인합니다.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "ringbuf.h"
#include "keyboard.h"
#include "readline.h"

static int failures, checks;
#define CHECK(cond) do { checks++; if (!(cond)) { failures++; \
    printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); } } while (0)

/* ---------- 가짜 하드웨어 ---------- */
static uint32_t now;
static const char *input;      /* 터미널이 보낼 바이트들 */
static size_t input_len, input_pos;

uint32_t HAL_GetTick(void) { return now; }
void fake_wfi(void)
{
    now++;                               /* 잠든 사이 1ms 지남 */
    if (input_pos >= input_len && now > 100000) {
        printf("FAIL: readline waited forever (input ran out)\n");
        exit(1);
    }
}
int uart_getc(void)
{
    if (input_pos < input_len)
        return (unsigned char)input[input_pos++];
    return -1;
}
void console_set_cursor(int h) { (void)h; }

static void send(const char *bytes, size_t n) { input = bytes; input_len = n; input_pos = 0; }
#define SEND(s) send(s, sizeof(s) - 1)

/* ---------- 가짜 화면: 한 줄짜리 터미널 ---------- */
static char screen[200];
static int  scr_x;

int putchar(int c)
{
    if (c == '\b') { if (scr_x > 0) scr_x--; }
    else if (c == '\n') { /* 줄 끝: 화면 유지 */ }
    else if (scr_x < (int)sizeof(screen) - 1) screen[scr_x++] = (char)c;
    return c;
}

static void screen_reset(void) { memset(screen, 0, sizeof(screen)); scr_x = 0; }
static void screen_trimmed(char *out)
{
    int n = (int)strlen(screen);
    while (n > 0 && screen[n - 1] == ' ') n--;
    memcpy(out, screen, (size_t)n);
    out[n] = '\0';
}

/* ---------- 테스트 ---------- */

static void test_ringbuf(void)
{
    uint8_t mem[8];
    ringbuf_t rb;
    CHECK(rb_init(&rb, mem, 6) == -1);          /* 2의 거듭제곱 아님 */
    CHECK(rb_init(&rb, mem, 8) == 0);
    CHECK(rb_get(&rb) == -1);
    for (int i = 0; i < 8; i++) CHECK(rb_put(&rb, (uint8_t)i) == 1);
    CHECK(rb_put(&rb, 99) == 0);                /* 가득 참 */
    CHECK(rb_count(&rb) == 8 && rb_free(&rb) == 0);
    for (int i = 0; i < 8; i++) CHECK(rb_get(&rb) == i);
    CHECK(rb_get(&rb) == -1);

    /* 카운터가 2^32에서 0으로 넘어가도 맞게 동작하는지 */
    rb.head = rb.tail = 0xFFFFFFFEu;
    for (int i = 0; i < 5; i++) CHECK(rb_put(&rb, (uint8_t)(10 + i)) == 1);
    CHECK(rb_count(&rb) == 5);
    for (int i = 0; i < 5; i++) CHECK(rb_get(&rb) == 10 + i);
}

/* 바이트열을 해석해서 나온 키들을 keys[]에 담음 */
static int decode(const char *bytes, size_t n, uint16_t *keys, int max)
{
    kbd_init();
    send(bytes, n);
    now += 1000;
    int cnt = 0;
    uint16_t k;
    for (int spin = 0; spin < 200 && cnt < max; spin++) {
        if (kbd_try_get(&k)) keys[cnt++] = k;
        else now += 10;                         /* ESC 타임아웃이 지나가도록 */
    }
    return cnt;
}
#define DECODE(s, keys) decode(s, sizeof(s) - 1, keys, 16)

static void test_decoder(void)
{
    uint16_t k[16];

    CHECK(DECODE("aA1 ", k) == 4);
    CHECK(k[0] == 0x1E61 && k[1] == 0x1E41 && k[2] == 0x0231 && k[3] == 0x3920);

    CHECK(DECODE("\x1b[A\x1b[B\x1b[C\x1b[D", k) == 4);
    CHECK(k[0] == KEY_UP && k[1] == KEY_DOWN && k[2] == KEY_RIGHT && k[3] == KEY_LEFT);

    CHECK(DECODE("\x1bOA\x1bOP\x1bOR", k) == 3);               /* 애플리케이션 모드 화살표, F1, F3 */
    CHECK(k[0] == KEY_UP && k[1] == KEY_F(1) && k[2] == KEY_F(3));

    CHECK(DECODE("\x1b[1~\x1b[2~\x1b[3~\x1b[4~\x1b[5~\x1b[6~", k) == 6);
    CHECK(k[0] == KEY_HOME && k[1] == KEY_INS && k[2] == KEY_DEL &&
          k[3] == KEY_END && k[4] == KEY_PGUP && k[5] == KEY_PGDN);

    CHECK(DECODE("\x1b[11~\x1b[15~\x1b[17~\x1b[21~\x1b[24~", k) == 5);
    CHECK(k[0] == KEY_F(1) && k[1] == KEY_F(5) && k[2] == KEY_F(6) &&
          k[3] == KEY_F(10) && k[4] == KEY_F(12));
    CHECK(KEY_SCAN(KEY_F(10)) == 0x44 && KEY_SCAN(KEY_F(12)) == 0x86);

    CHECK(DECODE("\x1b[1;5C", k) == 1 && k[0] == KEY_RIGHT);   /* Ctrl+Right: 수식어는 무시 */
    CHECK(DECODE("\x1b", k) == 1 && k[0] == KEY_ESC);          /* 홀로 온 ESC */
    CHECK(DECODE("\x1bx", k) == 2 && k[0] == KEY_ESC && KEY_ASCII(k[1]) == 'x');

    CHECK(DECODE("\r\n\n\x7f\x03", k) == 4);                    /* CR+LF는 Enter 하나 */
    CHECK(k[0] == KEY_ENTER && k[1] == KEY_ENTER && k[2] == KEY_BACKSPACE && k[3] == KEY_CTRL_C);
    CHECK(DECODE("\x1b[99~\x1b[Zq", k) == 1 && KEY_ASCII(k[0]) == 'q');   /* 모르는 시퀀스는 버림 */
}

/* 키 버퍼(16칸)보다 훨씬 많은 바이트가 한꺼번에 와도 하나도 잃지 않는지 (붙여넣기) */
static void test_no_loss(void)
{
    static char big[400];
    for (int i = 0; i < (int)sizeof(big); i++) big[i] = (char)('a' + i % 26);
    kbd_init();
    send(big, sizeof(big));
    int n = 0, ok = 1;
    uint16_t k;
    while (kbd_try_get(&k)) {
        if (KEY_ASCII(k) != big[n]) ok = 0;
        n++;
    }
    CHECK(n == (int)sizeof(big) && ok);
    CHECK(kbd_overflow_count() == 0);
}

/* readline에 바이트를 보내고 결과 문자열과 화면을 확인 */
static int edit(const char *bytes, size_t n, char *out, int size, char *scr)
{
    kbd_init();
    send(bytes, n);
    screen_reset();
    int r = readline(out, size);
    screen_trimmed(scr);
    return r;
}
#define EDIT(s, out, scr) edit(s, sizeof(s) - 1, out, sizeof(out), scr)

static void test_readline(void)
{
    char line[20], scr[200];

    CHECK(EDIT("dir\r", line, scr) == 3 && !strcmp(line, "dir") && !strcmp(scr, "dir"));

    /* 가운데 삽입: "dr" -> Left -> 'i' */
    CHECK(EDIT("dr\x1b[Di\r", line, scr) == 3 && !strcmp(line, "dir") && !strcmp(scr, "dir"));

    /* Backspace, Home + Del */
    CHECK(EDIT("abcd\x7f\x1b[H\x1b[3~\r", line, scr) == 2 && !strcmp(line, "bc") && !strcmp(scr, "bc"));

    /* Ins로 겹쳐쓰기: "abc" Home Ins "X" Ins */
    CHECK(EDIT("abc\x1b[H\x1b[2~X\x1b[2~\r", line, scr) == 3 && !strcmp(line, "Xbc") && !strcmp(scr, "Xbc"));

    /* Esc는 줄 전체 지우기. ESC 바로 뒤에 "ESC [ C"가 오면 Esc 키 + Right 키로 해석됨 */
    CHECK(EDIT("hello\x1b\x1b[Cok\r", line, scr) == 2 && !strcmp(line, "ok") && !strcmp(scr, "ok"));

    /* 기록: 지금까지 dir, bc, Xbc, ok 입력. Up 두 번 = "Xbc", Down = "ok" */
    CHECK(EDIT("\x1b[A\x1b[A\r", line, scr) == 3 && !strcmp(line, "Xbc") && !strcmp(scr, "Xbc"));
    /* 기록: dir, bc, Xbc, ok, Xbc. Up,Up = ok, Down = Xbc */
    CHECK(EDIT("\x1b[A\x1b[A\x1b[B\r", line, scr) == 3 && !strcmp(line, "Xbc"));

    /* 긴 기록에서 짧은 기록으로 바꾸면 화면 꼬리가 지워지는지 */
    CHECK(EDIT("longer-line\r", line, scr) == 11);
    CHECK(EDIT("ab\r", line, scr) == 2);
    CHECK(EDIT("\x1b[A\x1b[A\x1b[B\r", line, scr) == 2 && !strcmp(scr, "ab"));

    /* F3: 이전 명령("ab")의 나머지 불러오기 */
    CHECK(EDIT("x\x1bOR\r", line, scr) == 2 && !strcmp(line, "xb"));

    /* 버퍼 크기 제한 (20칸 = 19글자 + NUL) */
    CHECK(EDIT("0123456789abcdefghijklmn\r", line, scr) == 19 && !strcmp(line, "0123456789abcdefghi"));

    /* Ctrl+C */
    CHECK(EDIT("abc\x03", line, scr) == -1 && line[0] == '\0');
}

int main(void)
{
    test_ringbuf();
    test_decoder();
    test_no_loss();
    test_readline();
    printf("%d checks, %d failures\n", checks, failures);
    return failures ? 1 : 0;
}
