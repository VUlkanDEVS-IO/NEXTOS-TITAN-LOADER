#ifndef TITAN_GUEST_TP_GATE_H
#define TITAN_GUEST_TP_GATE_H

#ifdef __cplusplus
extern "C" {
#endif

typedef int (*TitanGuestTpCall)(void *arg);

/* Returns the current hardware thread pointer on ARM, host TP elsewhere. */
void *titan_guest_tp_read(void);

/* Runs a short, synchronous guest call with guest TPIDR installed.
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