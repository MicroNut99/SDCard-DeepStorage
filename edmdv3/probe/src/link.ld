ENTRY(start)
SECTIONS
{
  . = 0x00FF0000;
  .head : { *(.head) }
  . = 0x00FF0820;
  .text : { *(.text*) *(.rodata*) *(.data*) }
  ASSERT(. <= 0x00FF8000, "more than the 32 KB the boot program loads")
  . = 0x00FF8000;
  __bss_start = .;
  .bss (NOLOAD) : { *(.bss*) *(COMMON) }
  . = ALIGN(4);
  __bss_end = .;
  ASSERT(. <= 0x00FFF000, "no room for the stack")
  /DISCARD/ : { *(.comment) *(.note*) *(.eh_frame*) }
}
