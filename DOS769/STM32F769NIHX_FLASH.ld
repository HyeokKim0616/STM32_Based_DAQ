/*
 * STM32F769NIHX_FLASH.ld - 링커 스크립트
 *
 * "프로그램의 어느 부분을 메모리 어디에 둘지" 정하는 파일입니다.
 *   FLASH (2MB)  : 코드(.text)와 상수(.rodata), 그리고 .data의 초기값
 *   RAM   (512KB): 변수(.data/.bss), 힙(malloc), 스택
 *   SDRAM (16MB) : 링커는 쓰지 않음. 프레임버퍼(0xC0000000)와, 나중에 프로그램을 올릴 공간
 */

ENTRY(Reset_Handler)

_estack = ORIGIN(RAM) + LENGTH(RAM);   /* 스택은 RAM 끝에서 아래로 자랍니다 */
_Min_Heap_Size  = 0x4000;              /* 16KB: 최소 힙 크기 확인용 */
_Min_Stack_Size = 0x2000;              /* 8KB : 최소 스택 크기 확인용 */

MEMORY
{
  RAM   (xrw) : ORIGIN = 0x20000000, LENGTH = 512K   /* DTCM 128K + SRAM1 368K + SRAM2 16K */
  FLASH (rx)  : ORIGIN = 0x08000000, LENGTH = 2048K
  SDRAM (xrw) : ORIGIN = 0xC0000000, LENGTH = 16M
}

SECTIONS
{
  /* 벡터 테이블은 반드시 FLASH 맨 앞에 */
  .isr_vector :
  {
    . = ALIGN(4);
    KEEP(*(.isr_vector))
    . = ALIGN(4);
  } >FLASH

  .text :
  {
    . = ALIGN(4);
    *(.text)
    *(.text*)
    *(.glue_7)
    *(.glue_7t)
    *(.eh_frame)
    KEEP (*(.init))
    KEEP (*(.fini))
    . = ALIGN(4);
    _etext = .;
  } >FLASH

  .rodata :
  {
    . = ALIGN(4);
    *(.rodata)
    *(.rodata*)
    . = ALIGN(4);
  } >FLASH

  .ARM.extab : { *(.ARM.extab* .gnu.linkonce.armextab.*) } >FLASH
  .ARM :
  {
    __exidx_start = .;
    *(.ARM.exidx*)
    __exidx_end = .;
  } >FLASH

  .preinit_array :
  {
    PROVIDE_HIDDEN (__preinit_array_start = .);
    KEEP (*(.preinit_array*))
    PROVIDE_HIDDEN (__preinit_array_end = .);
  } >FLASH

  .init_array :
  {
    PROVIDE_HIDDEN (__init_array_start = .);
    KEEP (*(SORT(.init_array.*)))
    KEEP (*(.init_array*))
    PROVIDE_HIDDEN (__init_array_end = .);
  } >FLASH

  .fini_array :
  {
    PROVIDE_HIDDEN (__fini_array_start = .);
    KEEP (*(SORT(.fini_array.*)))
    KEEP (*(.fini_array*))
    PROVIDE_HIDDEN (__fini_array_end = .);
  } >FLASH

  /* .data: 초기값이 있는 변수. 실행은 RAM에서, 초기값은 FLASH에 보관 -> startup이 복사 */
  _sidata = LOADADDR(.data);

  .data :
  {
    . = ALIGN(4);
    _sdata = .;
    *(.data)
    *(.data*)
    *(.RamFunc)
    *(.RamFunc*)
    . = ALIGN(4);
    _edata = .;
  } >RAM AT> FLASH

  /* .bss: 0으로 시작하는 변수. startup이 0으로 채웁니다 */
  . = ALIGN(4);
  .bss :
  {
    _sbss = .;
    __bss_start__ = _sbss;
    *(.bss)
    *(.bss*)
    *(COMMON)
    . = ALIGN(4);
    _ebss = .;
    __bss_end__ = _ebss;
  } >RAM

  /* 힙과 스택이 RAM에 들어갈 자리가 있는지 링크할 때 검사합니다 */
  ._user_heap_stack :
  {
    . = ALIGN(8);
    PROVIDE ( end = . );
    PROVIDE ( _end = . );
    . = . + _Min_Heap_Size;
    . = . + _Min_Stack_Size;
    . = ALIGN(8);
  } >RAM

  /DISCARD/ :
  {
    libc.a ( * )
    libm.a ( * )
    libgcc.a ( * )
  }

  .ARM.attributes 0 : { *(.ARM.attributes) }
}
