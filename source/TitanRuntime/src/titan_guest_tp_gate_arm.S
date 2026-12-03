.syntax unified
.arm
.text
.align 2

/* Linux ARM EABI private syscall: __ARM_NR_set_tls = 0x0f0005.
 * User mode reads TPIDRURO; it must not try to MCR TPIDRURO directly.
 * The kernel syscall updates the saved thread TLS state and hardware register.
 */
.macro SET_GUEST_TLS
    movw r7, #5
    movt r7, #15
    svc #0
.endm

.global titan_guest_tp_call_guest_asm
.type titan_guest_tp_call_guest_asm, %function
titan_guest_tp_call_guest_asm:
    push {r4-r8, lr}
    mrc p15, 0, r4, c13, c0, 3
    mov r5, r0
    mov r6, r1
    mov r8, r2
    mov r0, r5
    SET_GUEST_TLS
    cmp r0, #0
    blt .Lguest_set_failed
    mov r0, r8
    blx r6
    mov r5, r0
    mov r0, r4
    SET_GUEST_TLS
    cmp r0, #0
    bne .Ltp_fatal
    mov r0, r5
    pop {r4-r8, pc}
.Lguest_set_failed:
    pop {r4-r8, pc}
.size titan_guest_tp_call_guest_asm, .-titan_guest_tp_call_guest_asm

.global titan_guest_tp_call_host_asm
.type titan_guest_tp_call_host_asm, %function
titan_guest_tp_call_host_asm:
    push {r4-r8, lr}
    mrc p15, 0, r4, c13, c0, 3
    mov r5, r0
    mov r6, r1
    mov r8, r2
    mov r0, r5
    SET_GUEST_TLS
    cmp r0, #0
    blt .Lhost_set_failed
    mov r0, r8
    blx r6
    mov r5, r0
    mov r0, r4
    SET_GUEST_TLS
    cmp r0, #0
    bne .Ltp_fatal
    mov r0, r5
    pop {r4-r8, pc}
.Lhost_set_failed:
    pop {r4-r8, pc}
.Ltp_fatal:
    /* Never return to C with the wrong TP installed. */
    mov r0, #127
    movw r7, #248
    svc #0
    udf #0
.size titan_guest_tp_call_host_asm, .-titan_guest_tp_call_host_asm

.section .note.GNU-stack,"",%progbits