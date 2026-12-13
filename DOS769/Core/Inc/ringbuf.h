/*
 * ringbuf.h - 바이트 링 버퍼 (원형 큐)
 *
 * 인터럽트 핸들러(생산자)가 넣고 메인 루프(소비자)가 꺼내는 "한 명이 넣고 한 명이 빼는" 큐입니다.
 * 이 조건만 지키면 인터럽트를 끄지 않고도(lock-free) 안전하게 쓸 수 있습니다.
 *
 *            tail(읽을 곳)          head(쓸 곳)
 *              v                      v
 *   [ . . . . A B C D E F . . . . . . . ]   개수 = head - tail
 *
 * head와 tail은 계속 커지기만 하는 카운터이고, 배열 위치는 (카운터 & (size-1))로 구합니다.
 * 그래서 크기는 반드시 2의 거듭제곱(16, 32, ... 512)이어야 합니다.
 */
#ifndef RINGBUF_H
#define RINGBUF_H

#include <stdint.h>

typedef struct {
    uint8_t          *buf;
    uint32_t          size;    /* 2의 거듭제곱 */
    volatile uint32_t head;    /* 생산자(인터럽트)만 바꿉니다 */
    volatile uint32_t tail;    /* 소비자(메인 루프)만 바꿉니다 */
} ringbuf_t;

/* 성공하면 0, 크기가 2의 거듭제곱이 아니면 -1 */
int      rb_init(ringbuf_t *rb, uint8_t *mem, uint32_t size);
int      rb_put(ringbuf_t *rb, uint8_t b);      /* 넣었으면 1, 가득 찼으면 0 */
int      rb_get(ringbuf_t *rb);                 /* 꺼낸 바이트, 비었으면 -1 */
uint32_t rb_count(const ringbuf_t *rb);
uint32_t rb_free(const ringbuf_t *rb);

#endif /* RINGBUF_H */
