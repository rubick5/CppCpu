    .section .text.start
    .globl _start

_start:
    la sp, __stack_top # the end of array based memory's space
    call main
    li a7, 93 # exit syscall value
    ecall