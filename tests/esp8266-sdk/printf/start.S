/* SPDX-License-Identifier: MIT */
    .section .text.start, "ax"
    .literal_position
    .global _start
    .type _start, @function
_start:
    movi    a1, __stack_top
    movi    a2, __bss_start
    movi    a3, __bss_end
    movi    a4, 0
1:
    beq     a2, a3, 2f
    s32i    a4, a2, 0
    addi    a2, a2, 4
    j       1b
2:
    call0   sdk_printf_main
3:
    j       3b
    .size _start, . - _start
