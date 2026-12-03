.syntax unified
.arm
.text
.align 2

.global titan_guest_tp_call_guest_asm
.type titan_guest_tp_call_guest_asm, %function
titan_guest_tp_call_guest_asm:
    push {r4, lr}
    mov r3, r0
    mov r12, r1
    mov r0, r2
    mrc p15, 0, r4, c13, c0, 3
    mcr p15, 0, r3, c13, c0, 3
    blx r12
    mcr p15, 0, r4, c13, c0, 3
    pop {r4, pc}
.size titan_guest_tp_call_guest_asm, .-titan_guest_tp_call_guest_asm

.global titan_guest_tp_call_host_asm
.type titan_guest_tp_call_host_asm, %function
titan_guest_tp_call_host_asm:
    push {r4, lr}
    mov r3, r0
    mov r12, r1
    mov r0, r2
    mrc p15, 0, r4, c13, c0, 3
    mcr p15, 0, r3, c13, c0, 3
    blx r12
    mcr p15, 0, r4, c13, c0, 3
    pop {r4, pc}
.size titan_guest_tp_call_host_asm, .-titan_guest_tp_call_host_asm

.section .note.GNU-stack,"",%progbits