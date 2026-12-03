/*
 * linker.ld - Bare-Metal Linker Script for ESP32-C3 (RISC-V)
 *
 * Memory Map:
 *   IRAM : 0x4037C000 - 0x403E0000 (400 KB)
 *   DRAM : 0x3FC80000 - 0x3FCE0000 (384 KB)
 *   IROM : 0x42000000+ (4 MB flash-mapped code)
 *   DROM : 0x3C000000+ (4 MB flash-mapped read-only data)
 */

ENTRY(_start)

MEMORY
{
    iram0_0_seg (RX) : org = 0x4037C000, len = 0x64000  /* 400 KB IRAM */
    dram0_0_seg (RW) : org = 0x3FC80000, len = 0x60000  /* 384 KB DRAM */
    irom0_0_seg (RX) : org = 0x42000000, len = 0x400000 /* 4 MB Flash Code */
    drom0_0_seg (R)  : org = 0x3C000000, len = 0x400000 /* 4 MB Flash Data */
}

_stack_top = ORIGIN(dram0_0_seg) + LENGTH(dram0_0_seg);

SECTIONS
{
    .text : ALIGN(4)
    {
        _text_start = ABSOLUTE(.);
        *(.text._start)
        *(.text .text.*)
        *(.literal .literal.*)
        . = ALIGN(4);
        _text_end = ABSOLUTE(.);
    } > irom0_0_seg

    .rodata : ALIGN(4)
    {
        _rodata_start = ABSOLUTE(.);
        *(.rodata .rodata.*)
        . = ALIGN(4);
        _rodata_end = ABSOLUTE(.);
    } > drom0_0_seg

    .data : ALIGN(4)
    {
        _data_start = ABSOLUTE(.);
        *(.data .data.*)
        . = ALIGN(4);
        _data_end = ABSOLUTE(.);
    } > dram0_0_seg AT > drom0_0_seg

    __global_pointer$ = _data_start + 0x800;
    _data_load_start  = LOADADDR(.data);

    .bss (NOLOAD) : ALIGN(4)
    {
        _bss_start = ABSOLUTE(.);
        *(.bss .bss.*)
        *(COMMON)
        . = ALIGN(4);
        _bss_end = ABSOLUTE(.);
    } > dram0_0_seg

    /DISCARD/ :
    {
        *(.note.GNU-stack)
        *(.gnu.attributes)
    }
}
