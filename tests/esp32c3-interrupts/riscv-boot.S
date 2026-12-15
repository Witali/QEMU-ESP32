/* SPDX-License-Identifier: GPL-2.0-or-later */
.section .text.boot,"ax"
.global _start
_start:
    li sp, 0x3fcb8000
    call controls_main
1:  wfi
    j 1b