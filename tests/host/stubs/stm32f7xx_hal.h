/* PC 테스트용 가짜 HAL: 시간은 테스트가 직접 돌립니다 */
#ifndef FAKE_HAL_H
#define FAKE_HAL_H
#include <stdint.h>
uint32_t HAL_GetTick(void);
void fake_wfi(void);
#define __WFI()  fake_wfi()
#endif
