# DOS769 - STM32F769I-DISCO 위의 학습용 DOS 스타일 OS

STM32F769I-DISCO 보드(Cortex-M7 200MHz, 4" 800x480 LCD, SDRAM 16MB, microSD)에서
MS-DOS의 구조를 본뜬 작은 운영체제를 한 단계씩 직접 만들어 보며 OS 개념을 공부하는 프로젝트입니다.

진짜 MS-DOS는 x86 CPU용이라 ARM Cortex-M7에서는 그대로 돌릴 수 없습니다.
대신 DOS가 하던 일(텍스트 화면, 명령어 셸, FAT 파일시스템, 시스템 콜, 프로그램 로딩)을 직접 구현합니다.

![2단계 화면 미리보기](docs/images/step2-keytest-preview.png)

*(위 그림은 2단계 코드를 PC에서 돌려 만든 미리보기입니다. 실제 보드 화면도 이와 같게 나와야 합니다.)*

## 로드맵

| 단계 | 내용 | DOS에서 해당하는 것 | 상태 |
|---|---|---|---|
| 0 | 개발환경, LED, UART `printf` | BIOS POST | ✅ 코드 완료 |
| 1 | LCD 텍스트 콘솔 100x30, 16색, 커서, 스크롤 | VGA 텍스트 모드 (B800:0000) | ✅ 코드 완료 |
| 2 | 키 입력: UART 인터럽트 + 링 버퍼, 스캔 코드, 줄 편집 (나중에 터치/USB 키보드) | 키보드 BIOS (INT 16h), DOSKEY | ✅ 코드 완료 |
| 3 | 셸: `VER`, `CLS`, `ECHO`, `MEM`, `HELP` | COMMAND.COM | ⬜ |
| 4 | microSD + FatFs: `DIR`, `CD`, `TYPE`, `COPY`, `DEL`, `MD` | FAT 파일시스템, 드라이브 | ⬜ |
| 5 | `SVC` 명령으로 시스템 콜 | INT 21h | ⬜ |
| 6 | SD카드의 프로그램을 SDRAM에 올려 실행 | .COM / .EXE 로더 | ⬜ |
| 7 | 메모리 관리, 배치 파일, 타이머, MPU 보호 | MCB, AUTOEXEC.BAT, TSR | ⬜ |

## 폴더 구조

```
DOS769/                       STM32CubeIDE 프로젝트 (이 폴더를 Import)
├── Core/
│   ├── Inc/                  헤더
│   ├── Src/
│   │   ├── main.c            부팅 순서, 클럭, MPU, 메인 루프
│   │   ├── console.c         LCD 텍스트 콘솔 (이번 단계의 핵심)
│   │   ├── font8x16.c        8x16 글꼴 비트맵
│   │   ├── uart.c            ST-LINK 가상 COM 포트 (USART1), 수신 인터럽트
│   │   ├── ringbuf.c         인터럽트와 메인 루프가 함께 쓰는 링 버퍼
│   │   ├── keyboard.c        터미널 바이트 -> 키 코드, 키 버퍼 (INT 16h)
│   │   ├── readline.c        한 줄 입력 편집기 (DOSKEY)
│   │   ├── syscalls.c        printf -> LCD + UART 연결
│   │   └── stm32f7xx_it.c    예외/인터럽트 핸들러
│   └── Startup/              리셋 직후 실행되는 어셈블리 코드
├── Drivers/                  ST 공식 HAL, CMSIS, 보드 BSP (수정하지 않음)
├── Utilities/Fonts/          BSP LCD 드라이버가 쓰는 ST 글꼴
└── STM32F769NIHX_FLASH.ld    링커 스크립트 (메모리 배치)
docs/                         단계별 설명서
tests/host/                   보드 없이 PC에서 돌리는 단위 테스트 (make)
```

## 빌드와 실행

자세한 순서는 단계별 설명서를 보세요.

- [0~1단계: 부팅과 LCD 텍스트 콘솔](docs/01-boot-and-console.md)
- [2단계: 인터럽트로 키 입력 받기](docs/02-keyboard-input.md)

1. STM32CubeIDE에서 `File > Import > General > Existing Projects into Workspace`
2. 이 저장소의 `DOS769` 폴더 선택 (`Copy projects into workspace`는 체크 해제)
3. 빌드(망치 아이콘) 후 `Run > Debug As > STM32 C/C++ Application`
4. PC 터미널(Tera Term, PuTTY 등)로 ST-LINK 가상 COM 포트에 115200 8N1로 접속

## 라이선스와 출처

- `Drivers/`, `Utilities/`, `Core/Startup/`, `Core/Src/system_stm32f7xx.c`, `Core/Inc/stm32f7xx_hal_conf.h`:
  [STM32CubeF7](https://github.com/STMicroelectronics/STM32CubeF7) (STMicroelectronics, BSD-3-Clause / Apache-2.0, 각 파일 머리말 참고)
- `Core/Src/font8x16.c`: [Spleen](https://github.com/fcambus/spleen) 8x16 글꼴 (BSD-2-Clause)
