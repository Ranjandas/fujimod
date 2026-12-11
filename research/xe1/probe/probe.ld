SECTIONS {
  . = 0x01438fe4;
  .text : { KEEP(*(.entry)) *(.text*) }
  .config : { KEEP(*(.config)) }
  .data : { *(.rodata*) *(.data*) *(.bss*) *(COMMON) }
  /DISCARD/ : { *(.ARM.exidx*) *(.comment) }
}
