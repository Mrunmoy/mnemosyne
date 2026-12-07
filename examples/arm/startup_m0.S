.syntax unified
.cpu cortex-m0
.thumb
.section .isr_vector,"a",%progbits
.global vector_table
vector_table:
.word _stack_top
.word Reset_Handler
.rept 14
.word Fault_Handler
.endr
.section .text.Reset_Handler,"ax",%progbits
.global Reset_Handler
.type Reset_Handler,%function
.thumb_func
Reset_Handler:
  ldr r0, =_data_load
  ldr r1, =_data_start
  ldr r2, =_data_end
1:
  cmp r1, r2
  bhs 2f
  ldr r3, [r0]
  adds r0, #4
  str r3, [r1]
  adds r1, #4
  b 1b
2:
  ldr r1, =_bss_start
  ldr r2, =_bss_end
  movs r3, #0
3:
  cmp r1, r2
  bhs 4f
  str r3, [r1]
  adds r1, #4
  b 3b
4:
  ldr r1, =_stack_bottom
  ldr r2, =_stack_top
  ldr r3, =0xa5a5a5a5
5:
  cmp r1, r2
  bhs 6f
  str r3, [r1]
  adds r1, #4
  b 5b
6:
  bl firmware_early_init
  bl __libc_init_array
  bl firmware_main
  b Fault_Handler
.size Reset_Handler, .-Reset_Handler
.section .text.Fault_Handler,"ax",%progbits
.global Fault_Handler
.type Fault_Handler,%function
.thumb_func
Fault_Handler:
  bl firmware_fault
  b Fault_Handler
