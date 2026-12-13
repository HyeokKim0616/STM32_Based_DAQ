/*
 * main.c - DOS769 부트 코드 (0~2단계)
 *
 * 전원이 켜지면 이 순서로 진행됩니다.
 *   startup_stm32f769xx.s  : 스택 설정, 변수 초기화(.data/.bss) 후 main() 호출
 *   main()                 : 하드웨어 초기화 -> 텍스트 콘솔 -> 부팅 메시지 -> 프롬프트
 *
 * PC로 치면 BIOS(하드웨어 초기화) + DOS 커널 로딩 + COMMAND.COM 시작에 해당하는 부분입니다.
 */
#include "main.h"
#include "console.h"
#include "uart.h"
#include "keyboard.h"
#include "readline.h"
#include <stdio.h>
#include <string.h>
#include <strings.h>

#define LINE_MAX  76   /* 프롬프트 4칸 + 76칸 = PC 터미널 80칸 안에 들어가게 */

static void MPU_Config(void);
static void CPU_CACHE_Enable(void);
static void SystemClock_Config(void);
static void print_banner(void);
static void prompt(void);
static void heartbeat(void);
static void key_test(void);

int main(void)
{
    /* 1) CPU 기본 설정 */
    MPU_Config();          /* 메모리 영역별 속성 (SDRAM을 캐시 가능 영역으로) */
    CPU_CACHE_Enable();    /* Cortex-M7의 명령/데이터 캐시 켜기 */
    HAL_Init();            /* HAL 라이브러리 + 1ms SysTick 타이머 */
    SystemClock_Config();  /* 25MHz 크리스털 -> PLL -> 200MHz */

    /* printf가 글자를 모아 두지 않고 바로 출력하도록 */
    setvbuf(stdout, NULL, _IONBF, 0);

    /* 2) 가장 단순한 장치부터: LED와 UART */
    BSP_LED_Init(LED_GREEN);
    BSP_LED_Init(LED_RED);
    uart_init(115200);
    printf("\n[boot] UART ready, RX interrupt on\n");   /* 아직 LCD가 없으니 PC 터미널에만 나옵니다 */
    kbd_init();
    HAL_DBGMCU_EnableDBGSleepMode();   /* __WFI()로 잠든 동안에도 디버거 연결 유지 */

    /* 3) LCD 초기화: SDRAM, DSI, LTDC 설정은 ST의 BSP 드라이버가 해 줍니다.
     *    LCD 컨트롤러 칩(NT35510 / OTM8009A)도 BSP가 자동으로 알아냅니다. */
    if (BSP_LCD_Init() != LCD_OK) {
        printf("[boot] LCD init FAILED\n");
        Error_Handler();
    }
    BSP_LCD_LayerDefaultInit(0, LCD_FB_START_ADDRESS);   /* 프레임버퍼 = SDRAM 0xC0000000 */
    BSP_LCD_SelectLayer(0);
    printf("[boot] LCD %lux%lu ready\n", BSP_LCD_GetXSize(), BSP_LCD_GetYSize());

    /* 4) 텍스트 콘솔 시작. 이제부터 printf는 LCD와 UART에 동시에 나옵니다. */
    console_init((uint32_t *)LCD_FB_START_ADDRESS, BSP_LCD_GetXSize(), BSP_LCD_GetYSize());
    print_banner();

    /* 5) 메인 루프: 한 줄을 받아서 처리합니다.
     *    readline()이 키를 기다리는 동안 kbd_idle_hook()이 LED와 커서를 깜빡입니다.
     *    명령 해석은 3단계 "셸"에서 만들 예정이라 지금은 KEYTEST 하나만 압니다. */
    char line[LINE_MAX + 1];

    while (1) {
        prompt();
        if (readline(line, sizeof(line)) <= 0)
            continue;

        const char *cmd = line;
        while (*cmd == ' ')
            cmd++;
        if (strcasecmp(cmd, "KEYTEST") == 0)
            key_test();
        else if (*cmd)
            printf("Bad command or file name\n");
    }
}

/* 키보드가 기다리는 동안 할 일 (keyboard.c의 weak 함수를 대신함) */
void kbd_idle_hook(void)
{
    heartbeat();
    console_poll();
}

/* KEYTEST: 누른 키의 코드를 보여 줍니다. BIOS INT 16h가 돌려주던 AX 값과 같은 형식입니다. */
static void key_test(void)
{
    uart_stats_t st;

    printf("Press keys to see their codes. Press Esc twice to quit.\n");
    printf("  AX     scan  ascii  key\n");

    int esc = 0;
    while (esc < 2) {
        uint16_t k = kbd_get();
        uint8_t  a = KEY_ASCII(k);
        const char *name = kbd_key_name(k);

        printf("  %04X   %02X    %02X     ", k, KEY_SCAN(k), a);
        console_set_attr(CON_ATTR(CON_YELLOW, CON_BLACK));
        if (name)
            printf("%s", name);
        else
            printf("'%c'", a);
        console_set_attr(CON_ATTR(CON_LIGHTGRAY, CON_BLACK));
        printf("\n");

        esc = (k == KEY_ESC) ? esc + 1 : 0;
    }

    uart_get_stats(&st);
    printf("UART: %lu bytes received, %lu dropped, %lu overrun, peak %lu/%d\n",
           st.received, st.dropped, st.overrun, st.peak, UART_RX_BUF_SIZE);
}

static void print_banner(void)
{
    console_set_attr(CON_ATTR(CON_WHITE, CON_BLUE));
    printf(" %-*s", console_cols() - 1, DOS769_NAME " v" DOS769_VERSION "  -  STM32F769I-DISCO learning OS");
    console_set_attr(CON_ATTR(CON_LIGHTGRAY, CON_BLACK));
    printf("\n\n");

    printf("CPU     : Cortex-M7 @ %lu MHz\n", HAL_RCC_GetSysClockFreq() / 1000000);
    printf("RAM     : 512 KB internal SRAM, 16 MB SDRAM\n");
    printf("Display : %lu x %lu, text console %d x %d\n",
           BSP_LCD_GetXSize(), BSP_LCD_GetYSize(), console_cols(), console_rows());
    printf("Keyboard: USART1 RX interrupt -> %d B ring buffer -> %d key buffer\n",
           UART_RX_BUF_SIZE, KBD_BUF_KEYS);
    printf("\n");

    /* 16색 팔레트 시험: DOS 시절 색 번호 0~15 */
    printf("Colors  : ");
    for (int i = 0; i < 16; i++) {
        console_set_attr(CON_ATTR((i >= 7 && i != 8) ? CON_BLACK : CON_WHITE, i));
        printf(" %X ", i);
    }
    console_set_attr(CON_ATTR(CON_LIGHTGRAY, CON_BLACK));
    printf("\n\n");

    printf("Type on the PC terminal (115200 8N1). Left/Right, Home/End, Ins/Del,\n");
    printf("Up/Down (history) and F3 edit the line. Type KEYTEST to see key codes.\n\n");
}

static void prompt(void)
{
    printf("C:\\>");
}

/* 녹색 LED를 0.5초마다 깜빡여서 "CPU가 살아 있다"를 보여 줍니다 */
static void heartbeat(void)
{
    static uint32_t last;
    if (HAL_GetTick() - last >= 500) {
        last = HAL_GetTick();
        BSP_LED_Toggle(LED_GREEN);
    }
}

void Error_Handler(void)
{
    BSP_LED_On(LED_RED);
    BSP_LED_Off(LED_GREEN);
    while (1) { }
}

/*
 * 시스템 클럭: HSE 25MHz -> PLL (M=25, N=400, P=2) -> SYSCLK 200MHz
 * (ST의 STM32F769I-Discovery 예제와 같은 설정)
 */
static void SystemClock_Config(void)
{
    RCC_ClkInitTypeDef clk = {0};
    RCC_OscInitTypeDef osc = {0};

    osc.OscillatorType = RCC_OSCILLATORTYPE_HSE;
    osc.HSEState = RCC_HSE_ON;
    osc.PLL.PLLState = RCC_PLL_ON;
    osc.PLL.PLLSource = RCC_PLLSOURCE_HSE;
    osc.PLL.PLLM = 25;
    osc.PLL.PLLN = 400;
    osc.PLL.PLLP = RCC_PLLP_DIV2;
    osc.PLL.PLLQ = 8;
    osc.PLL.PLLR = 7;
    if (HAL_RCC_OscConfig(&osc) != HAL_OK)
        Error_Handler();

    /* 200MHz로 돌리려면 내부 전압 레귤레이터를 Over-Drive 모드로 */
    if (HAL_PWREx_EnableOverDrive() != HAL_OK)
        Error_Handler();

    clk.ClockType = RCC_CLOCKTYPE_SYSCLK | RCC_CLOCKTYPE_HCLK |
                    RCC_CLOCKTYPE_PCLK1 | RCC_CLOCKTYPE_PCLK2;
    clk.SYSCLKSource = RCC_SYSCLKSOURCE_PLLCLK;
    clk.AHBCLKDivider = RCC_SYSCLK_DIV1;    /* HCLK  = 200MHz */
    clk.APB1CLKDivider = RCC_HCLK_DIV4;     /* PCLK1 = 50MHz  */
    clk.APB2CLKDivider = RCC_HCLK_DIV2;     /* PCLK2 = 100MHz (USART1이 여기) */
    if (HAL_RCC_ClockConfig(&clk, FLASH_LATENCY_6) != HAL_OK)
        Error_Handler();
}

/*
 * MPU(Memory Protection Unit) 설정
 *   - SDRAM(0xC0000000, 프레임버퍼가 있는 곳)을 "일반 메모리 + Write-Through 캐시"로 지정합니다.
 *     기본값은 "장치 메모리"라서 느리고, 정렬 안 된 접근(memmove 등)에서 오류가 날 수 있습니다.
 *     Write-Through라서 CPU가 쓴 값이 바로 SDRAM에도 써지므로 LTDC가 항상 최신 화면을 읽습니다.
 *   - 나중 단계에서 MPU로 "사용자 프로그램이 OS 메모리를 건드리지 못하게" 막는 것도 배웁니다.
 */
static void MPU_Config(void)
{
    MPU_Region_InitTypeDef r = {0};

    HAL_MPU_Disable();

    /* 정의되지 않은 영역은 접근 금지 (잘못된 포인터를 빨리 잡기 위해) */
    r.Enable = MPU_REGION_ENABLE;
    r.Number = MPU_REGION_NUMBER0;
    r.BaseAddress = 0x00;
    r.Size = MPU_REGION_SIZE_4GB;
    r.SubRegionDisable = 0x87;
    r.AccessPermission = MPU_REGION_NO_ACCESS;
    r.TypeExtField = MPU_TEX_LEVEL0;
    r.IsShareable = MPU_ACCESS_SHAREABLE;
    r.IsCacheable = MPU_ACCESS_NOT_CACHEABLE;
    r.IsBufferable = MPU_ACCESS_NOT_BUFFERABLE;
    r.DisableExec = MPU_INSTRUCTION_ACCESS_DISABLE;
    HAL_MPU_ConfigRegion(&r);

    /* SDRAM 16MB (영역은 32MB 단위로 잡음): Write-Through 캐시 */
    r.Number = MPU_REGION_NUMBER1;
    r.BaseAddress = 0xC0000000;
    r.Size = MPU_REGION_SIZE_32MB;
    r.SubRegionDisable = 0x00;
    r.AccessPermission = MPU_REGION_FULL_ACCESS;
    r.IsShareable = MPU_ACCESS_NOT_SHAREABLE;
    r.IsCacheable = MPU_ACCESS_CACHEABLE;
    r.IsBufferable = MPU_ACCESS_NOT_BUFFERABLE;
    r.DisableExec = MPU_INSTRUCTION_ACCESS_ENABLE;
    HAL_MPU_ConfigRegion(&r);

    /* FMC 제어 레지스터 */
    r.Number = MPU_REGION_NUMBER2;
    r.BaseAddress = 0xA0000000;
    r.Size = MPU_REGION_SIZE_8KB;
    r.IsShareable = MPU_ACCESS_SHAREABLE;
    r.IsCacheable = MPU_ACCESS_NOT_CACHEABLE;
    r.IsBufferable = MPU_ACCESS_BUFFERABLE;
    r.DisableExec = MPU_INSTRUCTION_ACCESS_DISABLE;
    HAL_MPU_ConfigRegion(&r);

    HAL_MPU_Enable(MPU_PRIVILEGED_DEFAULT);
}

static void CPU_CACHE_Enable(void)
{
    SCB_EnableICache();
    SCB_EnableDCache();
}
