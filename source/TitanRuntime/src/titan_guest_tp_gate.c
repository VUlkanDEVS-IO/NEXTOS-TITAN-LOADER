#define _GNU_SOURCE
#include "titan_guest_tp_gate.h"

#include <errno.h>
#include <pthread.h>
#include <signal.h>

#if defined(__arm__)
extern int titan_guest_tp_call_guest_asm(void *guest_tp, TitanGuestTpCall fn, void *arg);

__attribute__((no_stack_protector))
void *titan_guest_tp_read(void) {
    void *tp;
    __asm__ volatile("mrc p15, 0, %0, c13, c0, 3" : "=r"(tp));
    return tp;
}

int titan_guest_tp_call_guest(void *guest_tp, TitanGuestTpCall fn, void *arg) {
    sigset_t all_signals;
    sigset_t previous;
    int error;
    int result;

    if (!guest_tp || !fn) return -EINVAL;
    if (sigfillset(&all_signals) != 0) return -errno;
    error = pthread_sigmask(SIG_BLOCK, &all_signals, &previous);
    if (error != 0) return -error;

    result = titan_guest_tp_call_guest_asm(guest_tp, fn, arg);

    error = pthread_sigmask(SIG_SETMASK, &previous, 0);
    if (error != 0) return -error;
    return result;
}
#else
void *titan_guest_tp_read(void) {
    return __builtin_thread_pointer();
}

int titan_guest_tp_call_guest(void *guest_tp, TitanGuestTpCall fn, void *arg) {
    if (!guest_tp || !fn) return -EINVAL;
    (void)arg;
    return -ENOTSUP;
}
#endif