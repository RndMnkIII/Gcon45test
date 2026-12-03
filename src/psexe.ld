OUTPUT_FORMAT("elf32-tradlittlemips")
ENTRY(_start)

SECTIONS
{
    . = 0x80010000;
    .text : { *(.text.start) *(.text*) *(.rodata*) }
    .data : { *(.data*) *(.sdata*) . = ALIGN(4); }
    .bss (NOLOAD) : {
        __bss_start = .;
        *(.sbss*) *(.scommon) *(.bss*) *(COMMON)
        . = ALIGN(4);
        __bss_end = .;
    }
    /DISCARD/ : { *(.MIPS.abiflags) *(.reginfo) *(.pdr) *(.comment) *(.gnu.attributes) *(.note*) }
}
