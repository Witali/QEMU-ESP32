/* SPDX-License-Identifier: GPL-2.0-or-later */
    .text
    .begin no-transform
    .align 4
pro_stack: .word 0x3ffbfff0
app_stack: .word 0x3ffb7ff0
dispatch: .word table
    .macro start name,stack,func
    .align 4
    .global \name
\name:
    /* EXCM inhibits the zero-overhead loops generated for the CRC. */
    movi a2, 15
    wsr.ps a2
    rsync
    l32r a1, \stack
    movi a2, 1
    wsr.cpenable a2
    rsync
    call0 \func
1:  j 1b
    .endm
    start pro_entry,pro_stack,pro_main
    start app_entry,app_stack,app_main

    /* call0 arguments a2=input, a3=output, a4=selector index */
    .align 4
    .global measure
measure:
    l32r a8, dispatch
    addx4 a8, a4, a8
    l32i a8, a8, 0
    l32i a4, a2, 0
    l32i a5, a2, 4
    l32i a6, a2, 8
    l32i a7, a2, 12
    wur.f64r_lo a7
    l32i a7, a2, 16
    wur.f64r_hi a7
    l32i a7, a2, 20
    wur.f64s a7
    l32i a7, a2, 24
    wsr.sar a7
    rsync
    jx a8
#include "ops.inc"
capture:
    rsync
    s32i a4, a3, 0
    rur.f64r_lo a7
    s32i a7, a3, 4
    rur.f64r_hi a7
    s32i a7, a3, 8
    rur.f64s a7
    s32i a7, a3, 12
    rsr.sar a7
    s32i a7, a3, 16
    ret
    .end no-transform
