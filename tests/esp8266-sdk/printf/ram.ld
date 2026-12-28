/* SPDX-License-Identifier: MIT */
ENTRY(_start)
MEMORY
{
    iram (rx) : ORIGIN = 0x40100000, LENGTH = 0x8000
    mailbox (rw) : ORIGIN = 0x3ffe8000, LENGTH = 0x100
    dram (rw) : ORIGIN = 0x3ffe8100, LENGTH = 0x17ef0
}
SECTIONS
{
    .text : ALIGN(4) {
        *(.literal .literal.*)
        KEEP(*(.text.start))
        *(.text .text.*)
        *(.rodata .rodata.*)
    } > iram
    .mailbox : ALIGN(4) { KEEP(*(.mailbox)) } > mailbox
    .data : ALIGN(4) {
        *(.data .data.* .sdata .sdata.*)
    } > dram
    .bss (NOLOAD) : ALIGN(4) {
        __bss_start = .;
        *(.bss .bss.* .sbss .sbss.* COMMON)
        . = ALIGN(4);
        __bss_end = .;
    } > dram
    __stack_top = 0x3ffffff0;
    /DISCARD/ : { *(.comment .note.GNU-stack) }
}
