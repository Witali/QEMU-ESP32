# ESP32-C3 interrupt regression

The RV32IMC+Zicsr / ilp32 guest in `tests/esp32c3-interrupts/` uses Espressif
GCC 15.2.0 with `-Os -ffreestanding -fno-builtin -nostdlib`. C performs the
assertions; CSR accesses and the stack entry are hardware access, not assembly
optimizations. The compiler supplies the machine ISR entry and exit.

C3 arbitration and pending state belong in `hw/riscv/esp32c3_intmatrix.c`.
The shared Espressif CPU gets the selected cause through a callback; QEMU's
interrupt dispatch and device updates already hold the BQL. No extra lock or
measured speed gain is claimed.

Place data at 0x3fc90000 for this ELF. DRAM at 0x3fc80000 aliases code SRAM at
0x40380000 and would overwrite the handler. Strip unused ELF symbols: GCC's
preprocessed boot assembly otherwise leaves a random temporary object filename
in the symbol table. This affects file hashes rather than executable behavior.

Seven cases pass twice across RESET on the repaired model; four fail on the
original binary with the same ELF. See `../../tests/esp32c3-interrupts/validation.json`.
Edges, physical-chip timing and audio under interrupt load remain unverified.

Reference: [ESP32-C3 TRM 1.4](https://documentation.espressif.com/esp32-c3_technical_reference_manual_en.pdf),
section 1.5 and chapter 8, plus unmodified ESP-IDF v5.5.4 headers in
`include/hw/riscv/vendor/esp32c3/`. Vendor files retain Apache-2.0 licensing
and provenance; the original test is GPL-2.0-or-later.
