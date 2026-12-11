SECTIONS {
  . = 0x01438fe4;
  .text : { KEEP(*(.entry)) *(.text*) }
  . = 0x01439840;
  .config : { KEEP(*(.config)) }
  .data : { *(.rodata*) *(.data*) *(.bss*) *(COMMON) }
  /DISCARD/ : { *(.ARM.exidx*) *(.comment) }
}
