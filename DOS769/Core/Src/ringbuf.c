/*
 * ringbuf.c - 바이트 링 버퍼
 *
 * 왜 인터럽트를 끄지 않아도 안전할까요?
 *   - head는 rb_put()만, tail은 rb_get()만 바꿉니다. 서로 상대 변수는 읽기만 합니다.
 *   - 32비트 변수 읽기/쓰기는 Cortex-M에서 명령 하나라 중간에 끊기지 않습니다.
 *   - "데이터를 배열에 쓴 다음에 head를 올린다" 순서만 지키면,
 *     소비자는 head가 올라간 칸의 데이터를 항상 완성된 상태로 봅니다.
 * BARRIER()는 컴파일러가 이 순서를 바꾸지 못하게 막는 장치입니다.
 */
#include "ringbuf.h"

#define BARRIER()  __asm volatile ("" ::: "memory")

int rb_init(ringbuf_t *rb, uint8_t *mem, uint32_t size)
{
    if (size == 0 || (size & (size - 1)) != 0)
        return -1;
    rb->buf = mem;
    rb->size = size;
    rb->head = 0;
    rb->tail = 0;
    return 0;
}

int rb_put(ringbuf_t *rb, uint8_t b)
{
    uint32_t h = rb->head;
    if (h - rb->tail >= rb->size)
        return 0;                       /* 가득 참: 이 바이트는 버립니다 */
    rb->buf[h & (rb->size - 1)] = b;
    BARRIER();                          /* 데이터를 먼저 쓰고 */
    rb->head = h + 1;                   /* 그다음에 "하나 늘었다"고 알립니다 */
    return 1;
}

int rb_get(ringbuf_t *rb)
{
    uint32_t t = rb->tail;
    if (rb->head == t)
        return -1;                      /* 비어 있음 */
    BARRIER();
    uint8_t b = rb->buf[t & (rb->size - 1)];
    BARRIER();                          /* 데이터를 다 읽은 뒤에 칸을 돌려줍니다 */
    rb->tail = t + 1;
    return b;
}

uint32_t rb_count(const ringbuf_t *rb)
{
    return rb->head - rb->tail;         /* 카운터가 넘쳐 0으로 돌아가도 뺄셈은 맞습니다 */
}

uint32_t rb_free(const ringbuf_t *rb)
{
    return rb->size - rb_count(rb);
}
