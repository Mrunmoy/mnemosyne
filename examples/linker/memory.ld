/* Application includes this fragment in SECTIONS and defines MEMORY region RAM.
   Values are examples, not a supported device memory map. */
.mnemosyne_heap (NOLOAD) : ALIGN(64) {
 __mnemosyne_heap_start = .;
 . += 16K;
 __mnemosyne_heap_end = .;
} > RAM
.mnemosyne_dma (NOLOAD) : ALIGN(64) {
 __mnemosyne_dma_start = .;
 . += 4K;
 __mnemosyne_dma_end = .;
} > RAM
ASSERT(__mnemosyne_heap_end <= __mnemosyne_dma_start, "memory budgets overlap")
