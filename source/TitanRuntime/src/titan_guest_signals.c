#define _GNU_SOURCE
#include "titan_guest_signals.h"
#include "titan_abi_bridge.h"
#include <errno.h>
#include <pthread.h>
#include <sched.h>
#include <signal.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/prctl.h>
#include <sys/resource.h>
#include <sys/select.h>
#include <sys/syscall.h>
#include <sys/time.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

#ifndef SA_RESTORER
#define SA_RESTORER 0x04000000
#endif
#define TITAN_BIONIC_SIGRTMIN 32
#define TITAN_BIONIC_SIGRTMAX 64
#define TITAN_BIONIC_SIGRT_RESERVED 8

typedef uint32_t TitanBionicSigset;
typedef union TitanBionicSigHandler {
    void (TITAN_GUEST_ABI *handler)(int);
    void (TITAN_GUEST_ABI *sigaction)(int, siginfo_t *, void *);
} TitanBionicSigHandler;
typedef struct TitanBionicSigaction {
    TitanBionicSigHandler handler_union;
    TitanBionicSigset mask;
    int32_t flags;
    void (TITAN_GUEST_ABI *restorer)(void);
} TitanBionicSigaction;
typedef struct TitanBionicStack {
    void *ss_sp;
    int32_t ss_flags;
    uint32_t ss_size;
} TitanBionicStack;
typedef struct TitanBionicTimeval { int32_t tv_sec, tv_usec; } TitanBionicTimeval;
typedef struct TitanKernelSigaction {
    TitanBionicSigHandler handler_union;
    unsigned long flags;
    void (*restorer)(void);
    uint32_t mask[2];
} TitanKernelSigaction;

#if defined(__arm__) && !defined(__aarch64__)
_Static_assert(sizeof(TitanBionicSigset) == 4u, "Bionic ARM32 sigset_t ABI mismatch");
_Static_assert(sizeof(TitanBionicSigaction) == 16u, "Bionic ARM32 sigaction ABI mismatch");
_Static_assert(sizeof(TitanBionicStack) == 12u, "Bionic ARM32 stack_t ABI mismatch");
_Static_assert(sizeof(TitanBionicTimeval) == 8u, "Bionic ARM32 timeval ABI mismatch");
_Static_assert(sizeof(TitanKernelSigaction) == 20u, "Linux ARM32 kernel sigaction ABI mismatch");
_Static_assert(sizeof(struct timeval) == 8u, "Bionic ARM32 timeval host bridge ABI mismatch");
_Static_assert(sizeof(fd_set) == 128u, "Bionic ARM32 fd_set ABI mismatch");
_Static_assert(sizeof(cpu_set_t) == 128u, "Bionic ARM32 cpu_set_t ABI mismatch");
_Static_assert(sizeof(siginfo_t) == 128u, "Bionic ARM32 siginfo_t ABI mismatch");
#endif

static char g_abort_message[256];

static int TITAN_GUEST_ABI guest_sigemptyset(TitanBionicSigset *set) {
    if (!set) { errno = EINVAL; return -1; }
    *set = 0u; return 0;
}
static int TITAN_GUEST_ABI guest_sigfillset(TitanBionicSigset *set) {
    if (!set) { errno = EINVAL; return -1; }
    *set = UINT32_MAX; return 0;
}
static int TITAN_GUEST_ABI guest_sigaddset(TitanBionicSigset *set, int signal_number) {
    if (!set || signal_number < 1 || signal_number > 32) { errno = EINVAL; return -1; }
    *set |= (uint32_t)1u << (unsigned)(signal_number - 1);
    return 0;
}
static int TITAN_GUEST_ABI guest_sigdelset(TitanBionicSigset *set, int signal_number) {
    if (!set || signal_number < 1 || signal_number > 32) { errno = EINVAL; return -1; }
    *set &= ~((uint32_t)1u << (unsigned)(signal_number - 1));
    return 0;
}
static int TITAN_GUEST_ABI guest_sigismember(const TitanBionicSigset *set, int signal_number) {
    if (!set || signal_number < 1 || signal_number > 32) { errno = EINVAL; return -1; }
    return ((*set >> (unsigned)(signal_number - 1)) & 1u) ? 1 : 0;
}
static int guest_signal_number_supported(int signal_number) {
    return signal_number >= 1 && signal_number <= 31
        ? 1 : (signal_number >= TITAN_BIONIC_SIGRTMIN && signal_number <= TITAN_BIONIC_SIGRTMAX ? 1 : 0);
}

#if defined(__arm__) && !defined(__aarch64__)
__attribute__((naked)) static void titan_sigreturn(void) {
    __asm__ volatile("mov r7, #119\n\tswi #0");
}
__attribute__((naked)) static void titan_rt_sigreturn(void) {
    __asm__ volatile("mov r7, #173\n\tswi #0");
}
static int TITAN_GUEST_ABI guest_sigaction(int signal_number,
        const TitanBionicSigaction *action, TitanBionicSigaction *old_action) {
    if (!guest_signal_number_supported(signal_number)) { errno = EINVAL; return -1; }
    TitanKernelSigaction kernel_new, kernel_old;
    memset(&kernel_new, 0, sizeof(kernel_new));
    memset(&kernel_old, 0, sizeof(kernel_old));
    TitanKernelSigaction *new_ptr = NULL, *old_ptr = NULL;
    if (action) {
        kernel_new.handler_union = action->handler_union;
        kernel_new.flags = (unsigned long)(uint32_t)action->flags;
        kernel_new.restorer = action->restorer;
        kernel_new.mask[0] = action->mask;
        kernel_new.mask[1] = 0u;
        if (!(kernel_new.flags & SA_RESTORER)) {
            kernel_new.flags |= SA_RESTORER;
            kernel_new.restorer = (kernel_new.flags & SA_SIGINFO)
                ? titan_rt_sigreturn : titan_sigreturn;
        }
        new_ptr = &kernel_new;
    }
    if (old_action) old_ptr = &kernel_old;
    long result = syscall(SYS_rt_sigaction, signal_number, new_ptr, old_ptr, 8u);
    if (result < 0) return -1;
    if (old_action) {
        old_action->handler_union = kernel_old.handler_union;
        old_action->mask = kernel_old.mask[0];
        old_action->flags = (int32_t)kernel_old.flags;
        old_action->restorer = (void (TITAN_GUEST_ABI *)(void))kernel_old.restorer;
    }
    return 0;
}
static int guest_sigprocmask_common(int how, const TitanBionicSigset *set,
                                     TitanBionicSigset *old_set) {
    uint64_t kernel_set = 0u, kernel_old = 0u;
    if (set) {
        /* Bionic's 32-bit sigset_t cannot express RT signals 33..64.
         * Signals 32..39 are reserved by the API-29 Bionic runtime and are
         * intentionally not forwarded into the host glibc signal namespace. */
        kernel_set = (uint64_t)(*set & 0x7fffffffu);
    }
    long result = syscall(SYS_rt_sigprocmask, how, set ? &kernel_set : NULL,
                          old_set ? &kernel_old : NULL, sizeof(uint64_t));
    if (result < 0) return -1;
    if (old_set) *old_set = (TitanBionicSigset)(kernel_old & 0x7fffffffu);
    return 0;
}
#else
static int TITAN_GUEST_ABI guest_sigaction(int signal_number,
        const TitanBionicSigaction *action, TitanBionicSigaction *old_action) {
    if (!guest_signal_number_supported(signal_number)) { errno = EINVAL; return -1; }
    struct sigaction host_new, host_old;
    struct sigaction *new_ptr = NULL, *old_ptr = NULL;
    if (action) {
        memset(&host_new, 0, sizeof(host_new));
        sigemptyset(&host_new.sa_mask);
        for (int s = 1; s <= 31; ++s)
            if ((action->mask >> (unsigned)(s - 1)) & 1u) (void)sigaddset(&host_new.sa_mask, s);
        host_new.sa_flags = action->flags & ~SA_RESTORER;
        if (action->flags & SA_SIGINFO) host_new.sa_sigaction = action->handler_union.sigaction;
        else host_new.sa_handler = action->handler_union.handler;
        new_ptr = &host_new;
    }
    if (old_action) old_ptr = &host_old;
    int result = sigaction(signal_number, new_ptr, old_ptr);
    if (result == 0 && old_action) {
        memset(old_action, 0, sizeof(*old_action));
        for (int s = 1; s <= 31; ++s)
            if (sigismember(&host_old.sa_mask, s) == 1)
                old_action->mask |= (uint32_t)1u << (unsigned)(s - 1);
        old_action->flags = host_old.sa_flags;
        if (host_old.sa_flags & SA_SIGINFO) old_action->handler_union.sigaction = host_old.sa_sigaction;
        else old_action->handler_union.handler = host_old.sa_handler;
    }
    return result;
}
static int guest_sigprocmask_common(int how, const TitanBionicSigset *set,
                                     TitanBionicSigset *old_set) {
    sigset_t host_set, host_old;
    sigset_t *set_ptr = NULL, *old_ptr = NULL;
    if (set) {
        sigemptyset(&host_set);
        for (int s = 1; s <= 31; ++s)
            if ((*set >> (unsigned)(s - 1)) & 1u) (void)sigaddset(&host_set, s);
        set_ptr = &host_set;
    }
    if (old_set) old_ptr = &host_old;
    int result = sigprocmask(how, set_ptr, old_ptr);
    if (result == 0 && old_set) {
        *old_set = 0u;
        for (int s = 1; s <= 31; ++s)
            if (sigismember(&host_old, s) == 1)
                *old_set |= (uint32_t)1u << (unsigned)(s - 1);
    }
    return result;
}
#endif

static int TITAN_GUEST_ABI guest_sigprocmask(int how, const TitanBionicSigset *set,
                                              TitanBionicSigset *old_set) {
    return guest_sigprocmask_common(how, set, old_set);
}
static int TITAN_GUEST_ABI guest_pthread_sigmask(int how, const TitanBionicSigset *set,
                                                  TitanBionicSigset *old_set) {
    if (guest_sigprocmask_common(how, set, old_set) == 0) return 0;
    return errno ? errno : EINVAL;
}
static int TITAN_GUEST_ABI guest_sigaltstack(const TitanBionicStack *stack,
                                              TitanBionicStack *old_stack) {
    stack_t host_stack, host_old;
    stack_t *new_ptr = NULL, *old_ptr = NULL;
    if (stack) {
        memset(&host_stack, 0, sizeof(host_stack));
        host_stack.ss_sp = stack->ss_sp;
        host_stack.ss_flags = stack->ss_flags;
        host_stack.ss_size = stack->ss_size;
        new_ptr = &host_stack;
    }
    if (old_stack) old_ptr = &host_old;
    int result = sigaltstack(new_ptr, old_ptr);
    if (result == 0 && old_stack) {
        old_stack->ss_sp = host_old.ss_sp;
        old_stack->ss_flags = host_old.ss_flags;
        old_stack->ss_size = (uint32_t)host_old.ss_size;
    }
    return result;
}
static int TITAN_GUEST_ABI guest_raise(int signal_number) {
    if (!guest_signal_number_supported(signal_number)) { errno = EINVAL; return -1; }
#if defined(__arm__) && !defined(__aarch64__)
    long tid = syscall(SYS_gettid);
    return (int)syscall(SYS_tgkill, getpid(), tid, signal_number);
#else
    return raise(signal_number);
#endif
}
static int TITAN_GUEST_ABI guest_kill(pid_t process, int signal_number) {
    if (signal_number && !guest_signal_number_supported(signal_number)) { errno = EINVAL; return -1; }
#if defined(__arm__) && !defined(__aarch64__)
    return (int)syscall(SYS_kill, process, signal_number);
#else
    return kill(process, signal_number);
#endif
}
static int TITAN_GUEST_ABI guest_tgkill(pid_t process, pid_t thread, int signal_number) {
    if (signal_number && !guest_signal_number_supported(signal_number)) { errno = EINVAL; return -1; }
    return (int)syscall(SYS_tgkill, process, thread, signal_number);
}
static int TITAN_GUEST_ABI guest_pause(void) { return pause(); }
static int TITAN_GUEST_ABI guest_sigrtmin(void) { return TITAN_BIONIC_SIGRTMIN + TITAN_BIONIC_SIGRT_RESERVED; }
static int TITAN_GUEST_ABI guest_sigrtmax(void) { return TITAN_BIONIC_SIGRTMAX; }
static int TITAN_GUEST_ABI guest_pthread_atfork(void (*prepare)(void), void (*parent)(void),
                                                 void (*child)(void)) {
    return pthread_atfork(prepare, parent, child);
}
static int TITAN_GUEST_ABI guest_register_atfork(void (*prepare)(void), void (*parent)(void),
                                                  void (*child)(void), void *dso_handle) {
    (void)dso_handle; /* Loaded guest DSOs are pinned for the lifetime of this runtime. */
    return pthread_atfork(prepare, parent, child);
}
static pid_t TITAN_GUEST_ABI guest_fork(void) { return fork(); }
static pid_t TITAN_GUEST_ABI guest_wait(int *status) { return wait(status); }
static pid_t TITAN_GUEST_ABI guest_waitpid(pid_t pid, int *status, int options) {
    return waitpid(pid, status, options);
}
static pid_t TITAN_GUEST_ABI guest_setsid(void) { return setsid(); }
static void TITAN_GUEST_ABI guest_exit(int status) { exit(status); }
static void TITAN_GUEST_ABI guest__exit(int status) { _exit(status); }
static void TITAN_GUEST_ABI guest_abort(void) { abort(); }
static void TITAN_GUEST_ABI guest_android_set_abort_message(const char *message) {
    snprintf(g_abort_message, sizeof(g_abort_message), "%s", message ? message : "");
}
static void TITAN_GUEST_ABI guest_assert2(const char *file, int line,
                                           const char *function, const char *expression) {
    fprintf(stderr, "Bionic assertion failed: %s:%d %s: %s\n",
            file ? file : "?", line, function ? function : "?",
            expression ? expression : "?");
    if (g_abort_message[0]) fprintf(stderr, "Abort message: %s\n", g_abort_message);
    abort();
}
static int TITAN_GUEST_ABI guest_select(int nfds, fd_set *readfds, fd_set *writefds,
                                         fd_set *exceptfds, TitanBionicTimeval *timeout) {
    struct timeval host_timeout, *timeout_ptr = NULL;
    if (timeout) {
        if (timeout->tv_sec < 0 || timeout->tv_usec < 0 || timeout->tv_usec >= 1000000) {
            errno = EINVAL; return -1;
        }
        host_timeout.tv_sec = timeout->tv_sec;
        host_timeout.tv_usec = timeout->tv_usec;
        timeout_ptr = &host_timeout;
    }
    int result = select(nfds, readfds, writefds, exceptfds, timeout_ptr);
    if (timeout && timeout_ptr) {
        if (host_timeout.tv_sec > INT32_MAX) timeout->tv_sec = INT32_MAX;
        else timeout->tv_sec = (int32_t)host_timeout.tv_sec;
        timeout->tv_usec = (int32_t)host_timeout.tv_usec;
    }
    return result;
}
static int TITAN_GUEST_ABI guest_sched_setaffinity(pid_t pid, size_t size,
                                                    const cpu_set_t *mask) {
    if (size != sizeof(cpu_set_t) || !mask) { errno = EINVAL; return -1; }
    return sched_setaffinity(pid, size, mask);
}
static int TITAN_GUEST_ABI guest_prctl(int option, ...) {
    va_list ap; unsigned long arg2 = 0ul; int has_arg = 0;
    va_start(ap, option);
    switch (option) {
        case PR_SET_NAME: arg2 = (unsigned long)(uintptr_t)va_arg(ap, const char *); has_arg = 1; break;
        case PR_GET_NAME: arg2 = (unsigned long)(uintptr_t)va_arg(ap, char *); has_arg = 1; break;
        case PR_SET_DUMPABLE: arg2 = (unsigned long)va_arg(ap, int); has_arg = 1; break;
        case PR_GET_DUMPABLE: break;
        case PR_SET_PDEATHSIG: arg2 = (unsigned long)va_arg(ap, int); has_arg = 1; break;
        case PR_GET_PDEATHSIG: arg2 = (unsigned long)(uintptr_t)va_arg(ap, int *); has_arg = 1; break;
#ifdef PR_SET_TIMERSLACK
        case PR_SET_TIMERSLACK: arg2 = va_arg(ap, unsigned long); has_arg = 1; break;
#endif
#ifdef PR_GET_TIMERSLACK
        case PR_GET_TIMERSLACK: break;
#endif
#ifdef PR_SET_NO_NEW_PRIVS
        case PR_SET_NO_NEW_PRIVS: arg2 = va_arg(ap, unsigned long); has_arg = 1; break;
#endif
#ifdef PR_GET_NO_NEW_PRIVS
        case PR_GET_NO_NEW_PRIVS: break;
#endif
        default: va_end(ap); errno = EINVAL; return -1;
    }
    va_end(ap);
    return has_arg ? prctl(option, arg2, 0ul, 0ul, 0ul)
                   : prctl(option, 0ul, 0ul, 0ul, 0ul);
}
static int TITAN_GUEST_ABI guest_setpriority(int which, id_t who, int priority) {
    return setpriority(which, who, priority);
}

size_t titan_guest_signals_append_symbols(DynLibFunction *symbols,
                                          size_t capacity, size_t offset) {
    static DynLibFunction entries[30] = {
        {(char *)"sigaction", (uintptr_t)&guest_sigaction},
        {(char *)"sigaddset", (uintptr_t)&guest_sigaddset},
        {(char *)"sigdelset", (uintptr_t)&guest_sigdelset},
        {(char *)"sigemptyset", (uintptr_t)&guest_sigemptyset},
        {(char *)"sigfillset", (uintptr_t)&guest_sigfillset},
        {(char *)"sigismember", (uintptr_t)&guest_sigismember},
        {(char *)"sigprocmask", (uintptr_t)&guest_sigprocmask},
        {(char *)"pthread_sigmask", (uintptr_t)&guest_pthread_sigmask},
        {(char *)"sigaltstack", (uintptr_t)&guest_sigaltstack},
        {(char *)"raise", (uintptr_t)&guest_raise},
        {(char *)"kill", (uintptr_t)&guest_kill},
        {(char *)"tgkill", (uintptr_t)&guest_tgkill},
        {(char *)"pause", (uintptr_t)&guest_pause},
        {(char *)"__libc_current_sigrtmin", (uintptr_t)&guest_sigrtmin},
        {(char *)"__libc_current_sigrtmax", (uintptr_t)&guest_sigrtmax},
        {(char *)"pthread_atfork", (uintptr_t)&guest_pthread_atfork},
        {(char *)"__register_atfork", (uintptr_t)&guest_register_atfork},
        {(char *)"fork", (uintptr_t)&guest_fork},
        {(char *)"wait", (uintptr_t)&guest_wait},
        {(char *)"waitpid", (uintptr_t)&guest_waitpid},
        {(char *)"setsid", (uintptr_t)&guest_setsid},
        {(char *)"exit", (uintptr_t)&guest_exit},
        {(char *)"_exit", (uintptr_t)&guest__exit},
        {(char *)"abort", (uintptr_t)&guest_abort},
        {(char *)"__assert2", (uintptr_t)&guest_assert2},
        {(char *)"android_set_abort_message", (uintptr_t)&guest_android_set_abort_message},
        {(char *)"select", (uintptr_t)&guest_select},
        {(char *)"sched_setaffinity", (uintptr_t)&guest_sched_setaffinity},
        {(char *)"prctl", (uintptr_t)&guest_prctl},
        {(char *)"setpriority", (uintptr_t)&guest_setpriority}
    };
    const size_t count = sizeof(entries) / sizeof(entries[0]);
    if (!symbols || offset > capacity || count > capacity - offset) return 0u;
    memcpy(symbols + offset, entries, sizeof(entries));
    return count;
}
