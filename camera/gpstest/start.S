@ Program entry. Written out because the camera's C library (glibc 2.11) is older
@ than the ones current toolchains ship start-up code for.
    .syntax unified
    .arm
    .text
    .globl _start
    .type _start, %function
_start:
    mov   fp, #0
    mov   lr, #0
    pop   {r1}              @ argc
    mov   r2, sp            @ argv
    push  {r2}              @ stack_end
    push  {r0}              @ rtld_fini
    ldr   r0, =main
    ldr   r3, =nothing      @ init
    push  {r3}              @ fini
    bl    __libc_start_main
    b     .
    .type nothing, %function
nothing:
    bx    lr
    .section .note.GNU-stack,"",%progbits
