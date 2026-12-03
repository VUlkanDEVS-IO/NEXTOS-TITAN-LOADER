#ifndef TITAN_GUEST_TP_GATE_H
#define TITAN_GUEST_TP_GATE_H

#ifdef __cplusplus
extern "C" {
#endif

typedef int (*TitanGuestTpCall)(void *arg);

/* Inline so guest code does not enter a compiler-generated prologue while
 * TPIDRURO is switched away from the host GLIBC thread pointer. */
#if defined(__arm__)
static __attribute__((always_inline)) inline void *titan_guest_tp_read(void) {
    void *tp;
    __asm__ volatile("mrc p15, 0, %0, c13, c0, 3" : "=r"(tp));
    return tp;
}
#else
static __attribute__((always_inline)) inline void *titan_guest_tp_read(void) {
    return __builtin_thread_pointer();
}
#endif

/* Runs a short, synchronous guest call with guest TPIDRURO installed.
 * Blockable host signals are masked for the duration of the guest call.
 * Returns -ENOTSUP on non-ARM builds. */
int titan_guest_tp_call_guest(void *guest_tp, TitanGuestTpCall fn, void *arg);

/* ARM assembly-only bridge for a guest call into a host provider.
 * Must be called from guest code; switches to host_tp for fn and restores
 * the guest TP before returning. Do not call from ordinary host C code. */
int titan_guest_tp_call_host_asm(void *host_tp, TitanGuestTpCall fn, void *arg);

#ifdef __cplusplus
}
#endif
#endif