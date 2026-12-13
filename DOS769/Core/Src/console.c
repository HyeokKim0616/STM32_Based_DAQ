/*
 * console.c - LCD 텍스트 콘솔
 *
 * 구조
 *   1) 텍스트 버퍼 : 화면의 각 칸에 "글자 1바이트 + 속성 1바이트"를 저장합니다.
 *                    진짜 PC에서 B800:0000 번지에 있던 텍스트 모드 화면 메모리와 같은 개념입니다.
 *   2) 프레임버퍼  : LTDC가 LCD로 내보내는 실제 픽셀 메모리(SDRAM 0xC0000000, ARGB8888).
 *                    텍스트 버퍼의 칸이 바뀔 때마다 폰트 비트맵으로 그 칸의 픽셀을 다시 그립니다.
 *
 * PC의 VGA 카드는 1)을 하드웨어가 자동으로 2)로 그려 주었지만,
 * 우리 보드에는 그런 하드웨어가 없으므로 소프트웨어(이 파일)가 대신합니다.
 */
#include "console.h"
#include "font8x16.h"
#include "stm32f7xx_hal.h"   /* HAL_GetTick() */
#include <string.h>

#define MAX_COLS  100
#define MAX_ROWS  30
#define CURSOR_BLINK_MS  500

typedef struct {
    char    ch;
    uint8_t attr;
} cell_t;

/* CGA 16색을 ARGB8888 값으로 (A=0xFF 불투명) */
static const uint32_t palette[16] = {
    0xFF000000, 0xFF0000AA, 0xFF00AA00, 0xFF00AAAA,
    0xFFAA0000, 0xFFAA00AA, 0xFFAA5500, 0xFFAAAAAA,
    0xFF555555, 0xFF5555FF, 0xFF55FF55, 0xFF55FFFF,
    0xFFFF5555, 0xFFFF55FF, 0xFFFFFF55, 0xFFFFFFFF,
};

static uint32_t *fb;              /* 프레임버퍼 시작 주소 */
static uint32_t  fb_w, fb_h;      /* 화면 픽셀 크기 */
static int       cols, rows;      /* 화면 글자 칸 수 */
static int       cx, cy;          /* 커서 위치 (열, 행) */
static uint8_t   cur_attr = CON_ATTR(CON_LIGHTGRAY, CON_BLACK);
static cell_t    text[MAX_ROWS][MAX_COLS];
static int       ready;

static int       cursor_on;       /* 지금 커서가 화면에 그려져 있나 */
static int       cursor_h = 2;    /* 커서 높이(픽셀): 2 = 밑줄, 16 = 꽉 찬 블록 */
static uint32_t  cursor_tick;

/* (col,row) 칸 하나를 프레임버퍼에 그립니다 */
static void draw_cell(int col, int row)
{
    const cell_t *c = &text[row][col];
    uint32_t fg = palette[c->attr & 0x0F];
    uint32_t bg = palette[(c->attr >> 4) & 0x0F];
    const uint8_t *glyph = NULL;

    if ((uint8_t)c->ch >= FONT_FIRST && (uint8_t)c->ch <= FONT_LAST)
        glyph = font8x16[(uint8_t)c->ch - FONT_FIRST];

    uint32_t *p = fb + (row * FONT_H) * fb_w + col * FONT_W;
    for (int y = 0; y < FONT_H; y++) {
        uint8_t bits = glyph ? glyph[y] : 0;
        for (int x = 0; x < FONT_W; x++)
            p[x] = (bits & (0x80 >> x)) ? fg : bg;
        p += fb_w;
    }
}

/* 커서: 글자 칸 아래쪽 cursor_h줄(기본 2줄)을 글자색으로 칠했다 지웠다 합니다 (DOS의 밑줄 커서) */
static void draw_cursor(int show)
{
    if (show) {
        uint32_t color = palette[text[cy][cx].attr & 0x0F];
        uint32_t *p = fb + (cy * FONT_H + FONT_H - cursor_h) * fb_w + cx * FONT_W;
        for (int y = 0; y < cursor_h; y++, p += fb_w)
            for (int x = 0; x < FONT_W; x++)
                p[x] = color;
    } else {
        draw_cell(cx, cy);   /* 칸을 다시 그리면 커서가 지워집니다 */
    }
    cursor_on = show;
}

static void hide_cursor(void)
{
    if (cursor_on)
        draw_cursor(0);
}

/* 한 줄 위로 스크롤: 텍스트 버퍼와 프레임버퍼를 모두 한 줄씩 올립니다 */
static void scroll_up(void)
{
    memmove(&text[0][0], &text[1][0], sizeof(cell_t) * MAX_COLS * (rows - 1));
    for (int x = 0; x < cols; x++) {
        text[rows - 1][x].ch = ' ';
        text[rows - 1][x].attr = cur_attr;
    }

    /* 픽셀도 글자 한 줄(16픽셀) 만큼 위로 복사합니다.
     * (나중에 DMA2D 하드웨어로 바꾸면 훨씬 빨라집니다 - 연습 과제!) */
    uint32_t line_px = fb_w * FONT_H;
    memmove(fb, fb + line_px, (size_t)line_px * (rows - 1) * sizeof(uint32_t));

    for (int x = 0; x < cols; x++)
        draw_cell(x, rows - 1);
}

static void newline(void)
{
    cx = 0;
    if (++cy >= rows) {
        cy = rows - 1;
        scroll_up();
    }
}

void console_init(uint32_t *framebuffer, uint32_t width, uint32_t height)
{
    fb = framebuffer;
    fb_w = width;
    fb_h = height;
    cols = (int)(width / FONT_W);
    rows = (int)(height / FONT_H);
    if (cols > MAX_COLS) cols = MAX_COLS;
    if (rows > MAX_ROWS) rows = MAX_ROWS;
    ready = 1;
    console_clear();
}

int console_ready(void) { return ready; }
int console_cols(void)  { return cols; }
int console_rows(void)  { return rows; }

void console_clear(void)
{
    if (!ready) return;
    for (int y = 0; y < rows; y++)
        for (int x = 0; x < cols; x++) {
            text[y][x].ch = ' ';
            text[y][x].attr = cur_attr;
        }
    /* 화면 전체를 배경색으로 칠합니다 (글자 칸에 안 들어가는 가장자리 포함) */
    uint32_t bg = palette[(cur_attr >> 4) & 0x0F];
    for (uint32_t i = 0; i < fb_w * fb_h; i++)
        fb[i] = bg;
    cx = cy = 0;
    cursor_on = 0;
}

void console_set_attr(uint8_t attr) { cur_attr = attr; }
uint8_t console_get_attr(void)      { return cur_attr; }

void console_goto(int col, int row)
{
    if (!ready) return;
    hide_cursor();
    if (col < 0) col = 0;
    if (col >= cols) col = cols - 1;
    if (row < 0) row = 0;
    if (row >= rows) row = rows - 1;
    cx = col;
    cy = row;
}

void console_putc(char c)
{
    if (!ready) return;
    hide_cursor();

    switch (c) {
    case '\n':              /* 줄바꿈: C의 printf("\n")은 다음 줄 맨 앞으로 */
        newline();
        break;
    case '\r':              /* 캐리지 리턴: 같은 줄 맨 앞으로 */
        cx = 0;
        break;
    case '\b':              /* 백스페이스: 커서만 왼쪽으로 (지우기는 셸이 "\b \b"로) */
        if (cx > 0) cx--;
        break;
    case '\t':              /* 탭: 8칸 단위 */
        do { console_putc(' '); } while (cx % 8);
        return;
    case '\f':              /* 폼피드: 화면 지우기 (CLS) */
        console_clear();
        break;
    default:
        text[cy][cx].ch = c;
        text[cy][cx].attr = cur_attr;
        draw_cell(cx, cy);
        if (++cx >= cols)
            newline();
        break;
    }

    /* 글자를 쓴 직후에는 커서를 바로 보여 줍니다 */
    draw_cursor(1);
    cursor_tick = HAL_GetTick();
}

void console_write(const char *buf, int len)
{
    for (int i = 0; i < len; i++)
        console_putc(buf[i]);
}

void console_puts(const char *s)
{
    while (*s)
        console_putc(*s++);
}

void console_poll(void)
{
    if (!ready) return;
    uint32_t now = HAL_GetTick();
    if (now - cursor_tick >= CURSOR_BLINK_MS) {
        cursor_tick = now;
        draw_cursor(!cursor_on);
    }
}

void console_set_cursor(int height)
{
    if (height < 1) height = 1;
    if (height > FONT_H) height = FONT_H;
    if (!ready) { cursor_h = height; return; }
    hide_cursor();
    cursor_h = height;
    draw_cursor(1);
    cursor_tick = HAL_GetTick();
}
