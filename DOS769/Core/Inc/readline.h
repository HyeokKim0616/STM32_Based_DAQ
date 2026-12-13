/*
 * readline.h - 한 줄 입력과 편집 (DOS의 INT 21h AH=0Ah "버퍼 입력" + DOSKEY)
 *
 * 셸(3단계)은 이 함수로 명령 한 줄을 받습니다.
 */
#ifndef READLINE_H
#define READLINE_H

#define READLINE_HISTORY  8    /* 기억하는 이전 명령 수 */

/*
 * 키보드에서 한 줄을 받아 buf에 넣습니다 (끝에 '\0'). 받는 동안 화면에 보여 주고 편집할 수 있습니다.
 *   반환값: 글자 수, Ctrl+C로 취소하면 -1
 *   size  : buf 크기 ('\0' 포함). 화면 한 줄을 넘지 않게 80 이하를 권장합니다.
 *
 * 편집 키
 *   Left/Right, Home/End  커서 이동          Backspace/Del  지우기
 *   Ins                   삽입/겹쳐쓰기 전환  Esc            줄 전체 지우기
 *   Up/Down               이전 명령 (DOSKEY)  F3             이전 명령의 나머지 불러오기 (DOS)
 *   Ctrl+C                취소
 */
int readline(char *buf, int size);

#endif /* READLINE_H */
