PHDRS { text PT_LOAD FLAGS(5); ro PT_LOAD FLAGS(4); data PT_LOAD FLAGS(6); dyn PT_DYNAMIC; }
SECTIONS {
  . = 0;
  .text : { KEEP(*(.nrohdr)) *(.text .text.*) } :text
  . = ALIGN(0x1000);
  .rodata : { KEEP(*(.rodata.mod0)) *(.rodata .rodata.*) } :ro
  .dynsym : { *(.dynsym) } :ro
  .dynstr : { *(.dynstr) } :ro
  .hash : { *(.hash) } :ro
  .rel.dyn : { *(.rel.dyn) *(.rel.*) } :ro
  .rel.plt : { *(.rel.plt) } :ro
  . = ALIGN(0x1000);
  .data : { *(.data .data.*) } :data
  .dynamic : { *(.dynamic) } :data :dyn
  .got : { *(.got.plt) *(.got) } :data
  .bss : { *(.bss .bss.*) *(COMMON) } :data
  /DISCARD/ : { *(.ARM.exidx*) *(.ARM.extab*) *(.comment) }
}
