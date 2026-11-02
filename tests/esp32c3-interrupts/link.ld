ENTRY(_start)
SECTIONS {
  . = 0x40380000;
  .text : { *(.text.boot) *(.text*) *(.rodata*) }
  . = 0x3fc90000;
  .data : { *(.data*) *(.sdata*) }
  .bss (NOLOAD) : { *(.bss*) *(.sbss*) *(COMMON) }
  /DISCARD/ : { *(.comment*) *(.eh_frame*) *(.riscv.attributes) }
}
