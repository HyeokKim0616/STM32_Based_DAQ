/*
 * syscalls.c - C 표준 라이브러리(newlib)와 하드웨어를 잇는 함수들
 *
 * printf()는 결국 _write()를 부릅니다. 여기서 _write()가 글자를
 * LCD 콘솔과 UART 양쪽으로 보내도록 만들어서, printf 출력이 화면과 PC 터미널에 동시에 나옵니다.
 * malloc()은 _sbrk()로 힙 메모리를 늘려 달라고 요청합니다.
 *
 * 이것이 "운영체제가 응용 프로그램에 제공하는 시스템 콜"의 가장 원시적인 형태입니다.
 * DOS의 INT 21h도 결국 이런 일(글자 출력, 메모리 할당, 파일 읽기)을 해 주는 창구였습니다.
 */
#include <errno.h>
#include <stdint.h>
#include <sys/stat.h>
#include "console.h"
#include "uart.h"
#include "keyboard.h"

int _write(int fd, char *buf, int len)
{
    (void)fd;
    uart_write(buf, len);
    console_write(buf, len);
    return len;
}

/* scanf(), getchar()가 부르는 함수: 키보드에서 글자를 받습니다.
 * 최소 한 글자는 기다리고, 그 뒤로 이미 와 있는 글자만 더 가져갑니다.
 * 화살표 같은 특수 키(ASCII 0)는 글자가 아니므로 건너뜁니다. */
int _read(int fd, char *buf, int len)
{
    (void)fd;
    int n = 0;
    uint16_t k;

    while (n < len) {
        if (n == 0)
            k = kbd_get();
        else if (!kbd_try_get(&k))
            break;
        uint8_t c = KEY_ASCII(k);
        if (c == 0)
            continue;
        buf[n++] = (c == '\r') ? '\n' : (char)c;
    }
    return n;
}

/* 링커 스크립트가 알려 주는 주소: 힙은 _end 부터 스택 아래까지 */
extern uint8_t _end;
extern uint8_t _estack;
extern uint32_t _Min_Stack_Size;

void *_sbrk(ptrdiff_t incr)
{
    static uint8_t *heap_end;
    const uint8_t *limit = &_estack - (uint32_t)&_Min_Stack_Size;

    if (heap_end == NULL)
        heap_end = &_end;

    if (heap_end + incr > limit) {
        errno = ENOMEM;
        return (void *)-1;
    }
    uint8_t *prev = heap_end;
    heap_end += incr;
    return prev;
}

int _close(int fd)                    { (void)fd; return -1; }
int _fstat(int fd, struct stat *st)   { (void)fd; st->st_mode = S_IFCHR; return 0; }
int _isatty(int fd)                   { (void)fd; return 1; }
int _lseek(int fd, int ptr, int dir)  { (void)fd; (void)ptr; (void)dir; return 0; }
int _getpid(void)                     { return 1; }
int _kill(int pid, int sig)           { (void)pid; (void)sig; errno = EINVAL; return -1; }
void _exit(int status)                { (void)status; while (1) { } }
