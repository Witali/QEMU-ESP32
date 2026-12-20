/* SPDX-License-Identifier: GPL-2.0-or-later */
ENTRY(pro_entry)
MEMORY {
    iram (rx) : ORIGIN = 0x40090000, LENGTH = 32K
}
SECTIONS {
    .iram : ALIGN(4) {
        *(.literal .literal.*)
        *(.text .text.*)
        . = ALIGN(4);
        *(.rodata .rodata.*)
        . = ALIGN(4);
    } > iram
    .unexpected : { *(.data .bss .sdata .sbss COMMON) } > iram
    ASSERT(SIZEOF(.unexpected) == 0, "RAM probe requires no static writable data")
}
