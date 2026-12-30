/* the header and the start-up in the ROM; all the rest is copied to work RAM and runs there, so no bank test can take the
   program away */
OUTPUT_ARCH(m68k)
ENTRY(_start)
MEMORY { rom (rx) : ORIGIN = 0x000000, LENGTH = 0x080000   ram (rwx) : ORIGIN = 0xFF0000, LENGTH = 0xF000 }
SECTIONS
{
    .head : { *head.o(.text) . = ALIGN(4); } > rom
    .ram : { _ram_start = .; *(.text .text.* .rodata .rodata.* .data .data.*) . = ALIGN(4); _ram_end = .; } > ram AT > rom
    _ram_load = LOADADDR(.ram);
    .bss (NOLOAD) : { *(.bss .bss.* COMMON) . = ALIGN(4); _bss_end = .; } > ram
    /DISCARD/ : { *(.comment) *(.note*) *(.eh_frame*) }
}
