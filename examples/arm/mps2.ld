ENTRY(Reset_Handler)
MEMORY {
  FLASH (rx) : ORIGIN = 0x00000000, LENGTH = 4M
  RAM (rwx) : ORIGIN = 0x20000000, LENGTH = 4M
}
SECTIONS {
  .isr_vector : { KEEP(*(.isr_vector)) } > FLASH
  .text : { *(.text*) *(.rodata*) KEEP(*(.init)) KEEP(*(.fini)) } > FLASH
  .ARM.extab : { *(.ARM.extab*) } > FLASH
  .ARM.exidx : { __exidx_start = .; *(.ARM.exidx*) __exidx_end = .; } > FLASH
  .preinit_array (READONLY) : { __preinit_array_start = .; KEEP(*(.preinit_array*)) __preinit_array_end = .; } > FLASH
  .init_array (READONLY) : { __init_array_start = .; KEEP(*(SORT(.init_array.*))) KEEP(*(.init_array)) __init_array_end = .; } > FLASH
  .fini_array (READONLY) : { __fini_array_start = .; KEEP(*(SORT(.fini_array.*))) KEEP(*(.fini_array)) __fini_array_end = .; } > FLASH
  .data : { . = ALIGN(8); _data_start = .; *(.data*) . = ALIGN(8); _data_end = .; } > RAM AT>FLASH
  _data_load = LOADADDR(.data);
  .bss (NOLOAD) : { . = ALIGN(8); _bss_start = .; *(.bss*) *(COMMON) . = ALIGN(8); _bss_end = .; } > RAM
  .mnemosyne_heap (NOLOAD) : { . = ALIGN(256); _heap_start = .; . += 256K; _heap_end = .; } > RAM
  .mnemosyne_dma (NOLOAD) : { . = ALIGN(32); _dma_start = .; . += 256; _dma_end = .; } > RAM
  .stack ORIGIN(RAM)+LENGTH(RAM)-32K (NOLOAD) : { _stack_bottom = .; . += 32K; _stack_top = .; } > RAM
  end = _bss_end;
  ASSERT(_heap_start >= _bss_end, "heap overlaps static data")
  ASSERT(_dma_start >= _heap_end, "DMA overlaps heap")
  ASSERT(_dma_end <= _stack_bottom, "managed memory overlaps stack")
  ASSERT((_heap_start % 256) == 0, "heap alignment")
}
