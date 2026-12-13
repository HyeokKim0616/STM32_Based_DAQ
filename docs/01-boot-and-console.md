# 0~1단계: 부팅과 LCD 텍스트 콘솔

이번 단계의 목표는 **보드를 켜면 LCD에 DOS 같은 검은 화면과 `C:\>` 프롬프트가 뜨고,
PC 터미널에서 친 글자가 LCD에 나타나는 것**입니다.

## 1. 준비물

- STM32F769I-DISCO 보드, USB 케이블 (보드의 **CN16 USB ST-LINK** 포트에 연결)
- STM32CubeIDE (1.13 이상 권장)
- 터미널 프로그램: Tera Term 또는 PuTTY

## 2. 프로젝트 열기

1. 이 저장소를 받습니다.
   ```
   git clone -b claude/project-thread-9rzx9a https://github.com/HyeokKim0616/STM32_Based_DAQ.git
   ```
2. STM32CubeIDE 실행 → `File > Import... > General > Existing Projects into Workspace` → `Next`
3. `Select root directory`에 받은 폴더 안의 **`DOS769`** 폴더를 지정합니다.
   `Copy projects into workspace`는 **체크 해제** (그래야 git으로 관리되는 파일을 바로 고칩니다).
4. `Finish` 후 왼쪽 Project Explorer에 `DOS769`가 보이면 성공입니다.

## 3. 빌드, 다운로드, 실행

1. `DOS769` 프로젝트 선택 → 망치 아이콘(Build). Console 창 마지막에 `text data bss` 크기가 나오면 성공입니다.
   (클라우드에서 같은 옵션으로 빌드했을 때: text 약 42KB)
2. `Run > Debug As > STM32 C/C++ Application` → 설정 창은 기본값 그대로 `OK`
3. 디버거가 `main()`에서 멈추면 `Resume`(F8)을 누릅니다.
4. 터미널 프로그램으로 **STMicroelectronics STLink Virtual COM Port** (장치 관리자에서 COM 번호 확인)에
   **115200 bps, 8N1**로 접속합니다.

### 기대하는 결과

- 녹색 LED가 0.5초마다 깜빡입니다 (CPU가 살아 있다는 표시).
- LCD에 아래와 같은 화면이 뜹니다.

  ![미리보기](images/step1-console-preview.png)

- 터미널에서 글자를 치면 LCD와 터미널 양쪽에 나오고, Enter를 치면 `Bad command or file name`이 나옵니다.
  (명령어 해석은 3단계에서 만듭니다.)

### 안 될 때

| 증상 | 확인할 것 |
|---|---|
| 빨간 LED가 켜지고 멈춤 | `Error_Handler()`나 `HardFault_Handler()`에 왔다는 뜻. 디버거로 멈춰서 호출 스택 확인 |
| 터미널에 `[boot] LCD init FAILED` | LCD 보드(MB1166) 커넥터가 제대로 꽂혔는지 확인 |
| 화면은 켜졌는데 아무것도 안 나옴 | 터미널에 `[boot] LCD 800x480 ready`가 나오는지 확인 후 알려 주세요 |
| 터미널에 아무것도 안 나옴 | COM 포트 번호, 속도 115200 확인. 보드 리셋 버튼(검은색)을 눌러 다시 부팅 |

## 4. 부팅할 때 일어나는 일

```
전원 ON
 └ 0x08000000 FLASH의 벡터 테이블에서 스택 주소와 Reset_Handler 주소를 읽음 (CPU 하드웨어가 함)
    └ Reset_Handler (Core/Startup/startup_stm32f769xx.s)
       ├ SystemInit()         FPU 켜기
       ├ .data 복사, .bss 0으로 채우기   (C 전역 변수 준비)
       └ main()  (Core/Src/main.c)
          ├ MPU_Config()       메모리 영역 속성 설정
          ├ CPU_CACHE_Enable() 캐시 켜기
          ├ HAL_Init()         1ms 타이머(SysTick) 시작
          ├ SystemClock_Config() 25MHz → 200MHz
          ├ uart_init()        PC 터미널 연결
          ├ BSP_LCD_Init()     SDRAM, DSI, LTDC, LCD 칩 초기화 (ST 드라이버)
          ├ console_init()     텍스트 콘솔 시작
          └ 메인 루프          키 입력 → 화면 출력
```

PC에서는 BIOS가 하드웨어를 초기화하고 DOS를 디스크에서 읽어 오지만,
우리 보드에서는 FLASH에 들어 있는 프로그램 하나가 그 역할을 모두 합니다.

## 5. 핵심 개념

### 5.1 메모리 지도

| 주소 | 크기 | 용도 |
|---|---|---|
| `0x08000000` | 2MB | FLASH: 우리 OS 코드 |
| `0x20000000` | 512KB | 내부 RAM: 변수, 스택, 힙 |
| `0x40000000~` | | 주변장치 레지스터 (UART, GPIO 등) |
| `0xC0000000` | 16MB | SDRAM: 프레임버퍼 (1.5MB 사용), 나머지는 나중에 프로그램 실행 공간 |

링커 스크립트 `STM32F769NIHX_FLASH.ld`가 이 지도를 정의합니다.

### 5.2 프레임버퍼와 텍스트 모드

- LTDC 하드웨어는 SDRAM `0xC0000000`부터 800x480 픽셀(픽셀당 4바이트, ARGB8888)을 계속 읽어서 LCD로 보냅니다.
  CPU가 이 메모리에 값을 쓰면 그대로 화면에 나타납니다.
- `console.c`는 화면을 100x30 개의 **글자 칸**으로 나누고, 각 칸을 `글자 + 속성(색)`으로 기억합니다.
  옛날 PC의 VGA 텍스트 모드 메모리(`B800:0000`)와 같은 구조입니다.
- 칸이 바뀌면 `draw_cell()`이 `font8x16`의 비트맵을 보고 그 칸의 8x16 픽셀을 칠합니다.

### 5.3 MPU와 캐시

Cortex-M7은 기본적으로 `0xC0000000` 영역을 "장치 메모리"로 취급해서 느리고, `memmove` 같은
정렬 안 된 접근에서 오류가 날 수 있습니다. `MPU_Config()`에서 이 영역을 "일반 메모리, Write-Through 캐시"로 바꿉니다.
Write-Through라서 CPU가 쓴 값이 SDRAM에도 바로 써지므로, LTDC가 항상 최신 화면을 읽습니다.

### 5.4 printf가 화면에 나오는 원리

`printf()` → newlib 라이브러리 → `_write()` (`syscalls.c`) → `uart_write()` + `console_write()`

`_write()` 같은 함수가 "라이브러리가 OS에 부탁하는 창구", 즉 **시스템 콜**입니다.
5단계에서는 이것을 DOS의 `INT 21h`처럼 `SVC` 명령을 통한 진짜 시스템 콜로 바꿉니다.

## 6. 연습 과제 (선택)

1. `main.c`의 배너 색을 바꿔 보세요. (`CON_ATTR(글자색, 배경색)`)
2. `console.c`에서 커서를 밑줄 대신 꽉 찬 블록으로 바꿔 보세요. (`draw_cursor()`의 2줄 → 16줄)
3. `scroll_up()`의 `memmove`를 DMA2D 하드웨어 복사로 바꿔 보세요. 스크롤이 훨씬 빨라집니다.
   (`HAL_DMA2D_Init`, `DMA2D_M2M` 모드, `HAL_DMA2D_Start`)
4. 터미널에서 많은 글자를 빠르게 붙여 넣으면 일부가 빠지는 것을 확인해 보세요.
   폴링 방식의 한계이며, 2단계에서 인터럽트 + 링 버퍼로 해결합니다.

## 7. 다음 단계

- **2단계**: UART 수신 인터럽트와 링 버퍼 (글자를 놓치지 않는 키보드 입력) → [02-keyboard-input.md](02-keyboard-input.md)
- **3단계**: COMMAND.COM 같은 셸 (`VER`, `CLS`, `ECHO`, `MEM`, `HELP`)
