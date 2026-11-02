# ESP32-C3 interrupt-controller regression

Expectations come from the ESP32-C3 TRM 1.4 section 1.5 and chapter 8 and official
ESP-IDF v5.5.4 register headers retained under `include/hw/riscv/vendor/esp32c3/`.
The guest is original RV32IMC+Zicsr / ilp32 C; the compiler generates its machine
interrupt entry/exit. The small boot assembly only sets the stack and calls C.
It does not replace a YoRadio program, decoder or normal firmware image.

```sh
python tests/esp32c3-interrupts/build.py --riscv-cc <riscv32-esp-elf-gcc>
python tests/esp32c3-interrupts/run.py --qemu <qemu-system-riscv32.exe>
```

The native/WASM comparison supplies the **same ELF** with `--guest <file>`.
The runner checks every case again after a real `system_reset`; an absent
failure marker is not sufficient to pass. The original native executable
failed priority ordering, zero-priority masking, IRQ31 and pending-status.
Edge-trigger latch/clear behavior is a separate open item.

Data is placed at DRAM 0x3fc90000. DRAM 0x3fc80000 aliases instruction SRAM
at 0x40380000 and would overwrite this guest's entry/handler. That initial
fixture-linker mistake was corrected before collecting the baseline results.

No physical-board run, cycle-accuracy or watchdog-fix claim is made by this
small register test. Normal firmware and mixed device/audio tests remain
necessary. Vendor originals and licensing remain separate from the QEMU
compatibility shim and these test sources.

The repaired C3 controller owns arbitration and pending state in
`hw/riscv/esp32c3_intmatrix.c`. A cause-provider callback keeps the shared
Espressif CPU independent of C3 priorities; generic RISC-V ISA trap code is
unchanged. `validation.json` records seven cases passing before and after
RESET and four failures on the original executable with the exact same ELF.
The pending case also checks disable/re-enable, remapping and shared sources.

Primary reference: https://documentation.espressif.com/esp32-c3_technical_reference_manual_en.pdf

Unused symbols are stripped to remove random temporary assembly object names;
the native and WASM guest build commands reproduce identical ELF bytes.
