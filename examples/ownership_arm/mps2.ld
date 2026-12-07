ENTRY(Reset_Handler)
MEMORY { FLASH(rx) : ORIGIN = 0x00000000, LENGTH = 512K
         RAM(rwx) : ORIGIN = 0x20000000, LENGTH = 4M }
SECTIONS {
 .isr_vector : { KEEP(*(.isr_vector)) } > FLASH
 .text : { *(.text*) *(.rodata*) } > FLASH
 .ARM.extab : { *(.ARM.extab*) } > FLASH
 .ARM.exidx : { *(.ARM.exidx*) } > FLASH
 .data : ALIGN(4) { _data_start = .; *(.data*) . = ALIGN(4); _data_end = .; } > RAM AT>FLASH
 _data_load = LOADADDR(.data);
 .bss (NOLOAD) : ALIGN(4) { _bss_start = .; *(.bss*) *(COMMON) . = ALIGN(4); _bss_end = .; } > RAM
 .stack ORIGIN(RAM)+LENGTH(RAM)-8K (NOLOAD) : { _stack_bottom = .; . += 8K; _stack_top = .; } > RAM
 ASSERT(_bss_end <= _stack_bottom, "static storage overlaps stack")
}
