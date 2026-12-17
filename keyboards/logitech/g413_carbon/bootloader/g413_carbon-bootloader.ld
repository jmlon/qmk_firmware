/* 8 KB at the start of flash. RAM is kept well below QMK's bootloader marker
   at 0x20003FFC, which must survive startup. */
ENTRY(Reset_Handler)
MEMORY
{
    flash (rx)  : org = 0x08000000, len = 8k
    ram   (rwx) : org = 0x20000000, len = 8k
}
_estack = ORIGIN(ram) + LENGTH(ram);
SECTIONS
{
    .text : { KEEP(*(.vectors)) *(.text .text.*) *(.rodata .rodata.*) . = ALIGN(4); } > flash
    _sidata = LOADADDR(.data);
    .data : { _sdata = .; *(.ramfunc .ramfunc.*) *(.data .data.*) . = ALIGN(4); _edata = .; } > ram AT > flash
    .bss (NOLOAD) : { _sbss = .; *(.bss .bss.*) *(COMMON) . = ALIGN(4); _ebss = .; } > ram
}
