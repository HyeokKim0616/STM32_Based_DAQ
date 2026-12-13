/*
 * font8x16.h - 콘솔용 8x16 비트맵 폰트
 */
#ifndef FONT8X16_H
#define FONT8X16_H

#include <stdint.h>

#define FONT_W      8
#define FONT_H      16
#define FONT_FIRST  0x20    /* ' ' */
#define FONT_LAST   0x7E    /* '~' */

extern const uint8_t font8x16[FONT_LAST - FONT_FIRST + 1][16];

#endif /* FONT8X16_H */
