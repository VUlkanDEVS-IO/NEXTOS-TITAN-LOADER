#define _GNU_SOURCE
#include "titan_guest_pthread.h"
#include "titan_platform_imports.h"
#include "titan_abi_bridge.h"
#include <stdatomic.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <errno.h>
#include <sched.h>
#include <pthread.h>

typedef int (TITAN_GUEST_ABI *MutexFn)(void *);
typedef int (TITAN_GUEST_ABI *MutexTimedLockFn)(void *,const struct timespec *);
typedef int (TITAN_GUEST_ABI *InitFn)(void *,const void *);
typedef int (TITAN_GUEST_ABI *CondFn)(void *);
typedef int (TITAN_GUEST_ABI *CondWaitFn)(void *,void *);
typedef int (TITAN_GUEST_ABI *CondTimedWaitFn)(void *,void *,const struct timespec *);
typedef int (TITAN_GUEST_ABI *CreateFn)(uint32_t *,const void *,void *(TITAN_GUEST_ABI *)(void *),void *);
typedef int (TITAN_GUEST_ABI *JoinFn)(uint32_t,void **);
typedef int (TITAN_GUEST_ABI *GetCpuClockIdFn)(uint32_t, clockid_t *);
typedef int (TITAN_GUEST_ABI *CxaThreadAtExitFn)(void (TITAN_GUEST_ABI *)(void *), void *, void *);
typedef int (TITAN_GUEST_ABI *CxaAtExitFn)(void (TITAN_GUEST_ABI *)(void *), void *, void *);
typedef void (TITAN_GUEST_ABI *CxaFinalizeFn)(void *);
typedef int (TITAN_GUEST_ABI *CxaGuardAcquireFn)(uint64_t *);
typedef void (TITAN_GUEST_ABI *CxaGuardFn)(uint64_t *);
typedef int (TITAN_GUEST_ABI *KillFn)(uint32_t, int);
typedef void (TITAN_GUEST_ABI *PthreadExitFn)(void *);
typedef int (TITAN_GUEST_ABI *CancelFn)(uint32_t);
typedef void (TITAN_GUEST_ABI *TestCancelFn)(void);
typedef int (TITAN_GUEST_ABI *SetCancelStateFn)(int, int *);
typedef int (TITAN_GUEST_ABI *SetCancelTypeFn)(int, int *);
typedef int (TITAN_GUEST_ABI *OnceFn)(void *,void (TITAN_GUEST_ABI *)(void));
typedef int (TITAN_GUEST_ABI *KeyCreateFn)(uint32_t *,void (TITAN_GUEST_ABI *)(void *));
typedef int (TITAN_GUEST_ABI *SetSpecificFn)(uint32_t,const void *);
typedef void *(TITAN_GUEST_ABI *GetSpecificFn)(uint32_t);
typedef int (TITAN_GUEST_ABI *KeyDeleteFn)(uint32_t);
typedef uint32_t (TITAN_GUEST_ABI *SelfFn)(void);
typedef int (TITAN_GUEST_ABI *SetNameFn)(uint32_t, const char *);
typedef int (TITAN_GUEST_ABI *GetNameFn)(uint32_t, char *, size_t);
typedef int (TITAN_GUEST_ABI *GetSchedParamFn)(uint32_t, int *, struct sched_param *);
typedef int (TITAN_GUEST_ABI *SetSchedParamFn)(uint32_t, int, const struct sched_param *);
typedef int (TITAN_GUEST_ABI *SetSchedPrioFn)(uint32_t, int);
typedef int (TITAN_GUEST_ABI *SchedYieldFn)(void);
typedef int (TITAN_GUEST_ABI *GetAttrNpFn)(uint32_t, void *);
typedef int (TITAN_GUEST_ABI *AttrInitFn)(void *);
typedef int (TITAN_GUEST_ABI *AttrDestroyFn)(void *);
typedef int (TITAN_GUEST_ABI *AttrSetDetachStateFn)(void *, int);
typedef int (TITAN_GUEST_ABI *AttrGetDetachStateFn)(const void *, int *);
typedef int (TITAN_GUEST_ABI *AttrSetSizeFn)(void *, size_t);
typedef int (TITAN_GUEST_ABI *AttrGetSizeFn)(const void *, size_t *);
typedef int (TITAN_GUEST_ABI *AttrSetStackFn)(void *, void *, size_t);
typedef int (TITAN_GUEST_ABI *AttrGetStackFn)(const void *, void **, size_t *);
typedef int (TITAN_GUEST_ABI *AttrSetPolicyFn)(void *, int);
typedef int (TITAN_GUEST_ABI *AttrGetPolicyFn)(const void *, int *);
typedef int (TITAN_GUEST_ABI *AttrSetSchedParamFn)(void *, const struct sched_param *);
typedef int (TITAN_GUEST_ABI *AttrGetSchedParamFn)(const void *, struct sched_param *);
typedef int (TITAN_GUEST_ABI *AttrSetInheritFn)(void *, int);
typedef int (TITAN_GUEST_ABI *AttrGetInheritFn)(const void *, int *);
typedef int (TITAN_GUEST_ABI *AttrSetScopeFn)(void *, int);
typedef int (TITAN_GUEST_ABI *AttrGetScopeFn)(const void *, int *);
typedef int (TITAN_GUEST_ABI *AttrSetAffinityFn)(void *, size_t, const cpu_set_t *);
typedef int (TITAN_GUEST_ABI *AttrGetAffinityFn)(const void *, size_t, cpu_set_t *);
typedef int (TITAN_GUEST_ABI *MutexAttrInitFn)(void *);
typedef int (TITAN_GUEST_ABI *MutexAttrDestroyFn)(void *);
typedef int (TITAN_GUEST_ABI *MutexAttrSetTypeFn)(void *, int);
typedef int (TITAN_GUEST_ABI *MutexAttrGetTypeFn)(const void *, int *);
typedef int (TITAN_GUEST_ABI *MutexAttrSetRobustFn)(void *, int);
typedef int (TITAN_GUEST_ABI *MutexAttrGetRobustFn)(const void *, int *);
typedef int (TITAN_GUEST_ABI *MutexConsistentFn)(void *);
typedef int (TITAN_GUEST_ABI *MutexAttrSetProtocolFn)(void *, int);
typedef int (TITAN_GUEST_ABI *MutexAttrGetProtocolFn)(const void *, int *);
typedef int (TITAN_GUEST_ABI *MutexAttrSetCeilingFn)(void *, int);
typedef int (TITAN_GUEST_ABI *MutexAttrGetCeilingFn)(const void *, int *);
typedef int (TITAN_GUEST_ABI *MutexGetCeilingFn)(void *, int *);
typedef int (TITAN_GUEST_ABI *MutexSetCeilingFn)(void *, int, int *);
typedef int (TITAN_GUEST_ABI *MutexAttrSetPsharedFn)(void *, int);
typedef int (TITAN_GUEST_ABI *MutexAttrGetPsharedFn)(const void *, int *);
typedef int (TITAN_GUEST_ABI *CondAttrInitFn)(void *);
typedef int (TITAN_GUEST_ABI *CondAttrDestroyFn)(void *);
typedef int (TITAN_GUEST_ABI *CondAttrSetClockFn)(void *, clockid_t);
typedef int (TITAN_GUEST_ABI *CondAttrGetClockFn)(const void *, clockid_t *);
typedef int (TITAN_GUEST_ABI *CondAttrSetPsharedFn)(void *, int);
typedef int (TITAN_GUEST_ABI *CondAttrGetPsharedFn)(const void *, int *);
typedef int (TITAN_GUEST_ABI *SpinInitFn)(void *, int);
typedef int (TITAN_GUEST_ABI *SpinOpFn)(void *);
typedef int (TITAN_GUEST_ABI *BarrierAttrInitFn)(void *);
typedef int (TITAN_GUEST_ABI *BarrierAttrDestroyFn)(void *);
typedef int (TITAN_GUEST_ABI *BarrierAttrSetPsharedFn)(void *, int);
typedef int (TITAN_GUEST_ABI *BarrierAttrGetPsharedFn)(const void *, int *);
typedef int (TITAN_GUEST_ABI *BarrierInitFn)(void *, const void *, unsigned);
typedef int (TITAN_GUEST_ABI *BarrierOpFn)(void *);
typedef int (TITAN_GUEST_ABI *SemInitFn)(void *, int, unsigned int);
typedef int (TITAN_GUEST_ABI *SemOpFn)(void *);
typedef int (TITAN_GUEST_ABI *SemTimedWaitFn)(void *, const struct timespec *);
typedef int (TITAN_GUEST_ABI *SemGetValueFn)(void *, int *);
typedef int (TITAN_GUEST_ABI *RwlockAttrInitFn)(void *);
typedef int (TITAN_GUEST_ABI *RwlockAttrDestroyFn)(void *);
typedef int (TITAN_GUEST_ABI *RwlockAttrSetPsharedFn)(void *, int);
typedef int (TITAN_GUEST_ABI *RwlockAttrGetPsharedFn)(const void *, int *);
typedef int (TITAN_GUEST_ABI *RwlockInitFn)(void *, const void *);
typedef int (TITAN_GUEST_ABI *RwlockOpFn)(void *);
typedef int (TITAN_GUEST_ABI *RwlockTimedFn)(void *, const struct timespec *);
static MutexFn mlock_fn,munlock_fn,mdestroy_fn;
static MutexTimedLockFn mtimedlock_fn;
static InitFn minit_fn;
static CondFn csignal_fn,cdestroy_fn;
static InitFn cinit_fn;
static CondWaitFn cwait_fn;
static CondTimedWaitFn ctimedwait_fn;
static CreateFn create_fn;
static JoinFn join_fn;
static GetCpuClockIdFn getcpuclockid_fn;
static CxaThreadAtExitFn cxa_thread_atexit_fn;
static CxaAtExitFn cxa_atexit_fn;
static CxaFinalizeFn cxa_finalize_fn;
static CxaGuardAcquireFn cxa_guard_acquire_fn;
static CxaGuardFn cxa_guard_release_fn, cxa_guard_abort_fn;
static KillFn pthread_kill_fn;
static PthreadExitFn pthread_exit_fn;
static CancelFn cancel_fn;
static TestCancelFn testcancel_fn;
static SetCancelStateFn setcancelstate_fn;
static SetCancelTypeFn setcanceltype_fn;
static OnceFn once_fn;
static KeyCreateFn key_create_fn;
static SetSpecificFn setspecific_fn;
static GetSpecificFn getspecific_fn;
static KeyDeleteFn key_delete_fn;
static SelfFn self_fn;
static SetNameFn setname_fn;
static GetNameFn getname_fn;
static GetSchedParamFn getschedparam_fn;
static SetSchedParamFn setschedparam_fn;
static SetSchedPrioFn setschedprio_fn;
static SchedYieldFn sched_yield_fn;
static GetAttrNpFn getattr_np_fn;
static AttrInitFn attr_init_fn;
static AttrDestroyFn attr_destroy_fn;
static AttrSetDetachStateFn attr_setdetachstate_fn;
static AttrGetDetachStateFn attr_getdetachstate_fn;
static AttrSetSizeFn attr_setstacksize_fn, attr_setguardsize_fn;
static AttrGetSizeFn attr_getstacksize_fn, attr_getguardsize_fn;
static AttrSetStackFn attr_setstack_fn;
static AttrGetStackFn attr_getstack_fn;
static AttrSetPolicyFn attr_setschedpolicy_fn;
static AttrGetPolicyFn attr_getschedpolicy_fn;
static AttrSetSchedParamFn attr_setschedparam_fn;
static AttrGetSchedParamFn attr_getschedparam_fn;
static AttrSetInheritFn attr_setinheritsched_fn;
static AttrGetInheritFn attr_getinheritsched_fn;
static AttrSetScopeFn attr_setscope_fn;
static AttrGetScopeFn attr_getscope_fn;
static AttrSetAffinityFn attr_setaffinity_fn;
static AttrGetAffinityFn attr_getaffinity_fn;
static MutexAttrInitFn mutexattr_init_fn;
static MutexAttrDestroyFn mutexattr_destroy_fn;
static MutexAttrSetTypeFn mutexattr_settype_fn;
static MutexAttrGetTypeFn mutexattr_gettype_fn;
static MutexAttrSetRobustFn mutexattr_setrobust_fn;
static MutexAttrGetRobustFn mutexattr_getrobust_fn;
static MutexConsistentFn mutex_consistent_fn;
static MutexAttrSetProtocolFn mutexattr_setprotocol_fn;
static MutexAttrGetProtocolFn mutexattr_getprotocol_fn;
static MutexAttrSetCeilingFn mutexattr_setprioceiling_fn;
static MutexAttrGetCeilingFn mutexattr_getprioceiling_fn;
static MutexGetCeilingFn mutex_getprioceiling_fn;
static MutexSetCeilingFn mutex_setprioceiling_fn;
static MutexAttrSetPsharedFn mutexattr_setpshared_fn;
static MutexAttrGetPsharedFn mutexattr_getpshared_fn;
static CondAttrInitFn condattr_init_fn;
static CondAttrDestroyFn condattr_destroy_fn;
static CondAttrSetClockFn condattr_setclock_fn;
static CondAttrGetClockFn condattr_getclock_fn;
static CondAttrSetPsharedFn condattr_setpshared_fn;
static CondAttrGetPsharedFn condattr_getpshared_fn;
static SpinInitFn spin_init_fn;
static SpinOpFn spin_destroy_fn, spin_lock_fn, spin_trylock_fn, spin_unlock_fn;
static BarrierAttrInitFn barrierattr_init_fn;
static BarrierAttrDestroyFn barrierattr_destroy_fn;
static BarrierAttrSetPsharedFn barrierattr_setpshared_fn;
static BarrierAttrGetPsharedFn barrierattr_getpshared_fn;
static BarrierInitFn barrier_init_fn;
static BarrierOpFn barrier_destroy_fn, barrier_wait_fn;
static SemInitFn sem_init_fn;
static SemOpFn sem_destroy_fn, sem_wait_fn, sem_trywait_fn, sem_post_fn;
static SemTimedWaitFn sem_timedwait_fn;
static SemGetValueFn sem_getvalue_fn;
static RwlockAttrInitFn rwlockattr_init_fn;
static RwlockAttrDestroyFn rwlockattr_destroy_fn;
static RwlockAttrSetPsharedFn rwlockattr_setpshared_fn;
static RwlockAttrGetPsharedFn rwlockattr_getpshared_fn;
static RwlockInitFn rwlock_init_fn;
static RwlockOpFn rwlock_destroy_fn, rwlock_rdlock_fn, rwlock_wrlock_fn;
static RwlockOpFn rwlock_tryrdlock_fn, rwlock_trywrlock_fn, rwlock_unlock_fn;
static RwlockTimedFn rwlock_timedrdlock_fn, rwlock_timedwrlock_fn;
static unsigned char guest_mutex[64],guest_cond[64],guest_once[64],guest_rwlock[128],guest_monotonic_cond[64],guest_cond_bad_attr[64];
static unsigned char guest_recursive_mutex[64], guest_errorcheck_mutex[64], guest_invalid_attr_mutex[64], guest_robust_mutex[64], guest_prio_mutex[64];
static unsigned char guest_spinlock[64], guest_barrier[64], guest_semaphore[64], guest_rwlock_attr[64];
static unsigned char guest_worker_attr_storage[64];
static _Alignas(4096) unsigned char guest_custom_stack[65536];
static _Alignas(8) uint64_t guest_cxa_guard_main, guest_cxa_guard_abort;
static atomic_int ready,once_count,destructor_count;
static atomic_int once_cancel_init_started, once_cancel_retry_count;
static unsigned char guest_once_cancel[64];
static atomic_int name_ready,name_release;
static atomic_int detached_started,detached_release,detached_completed;
static atomic_int rwlock_writer_acquired, spin_worker_acquired, barrier_worker_passed;
static atomic_int cancel_worker_ready, sem_worker_ready, sem_worker_passed;
static atomic_int sem_cancel_worker_ready, sem_timed_cancel_worker_ready;
static atomic_int cxa_dtor_sequence, cxa_dtor_first_order;
static atomic_int cxa_dtor_second_order, cxa_cancel_dtor_count;
static int cxa_exit_order[8], cxa_exit_order_count, cxa_exit_reentrant_error;
static int cxa_dso_a_token, cxa_dso_b_token;
static atomic_int cxa_guard_waiter_ready, cxa_guard_waiter_result;
static atomic_int cxa_reentrant_outer_order, cxa_reentrant_inner_order;
static atomic_int cxa_main_dtor_count;
static atomic_int cxa_worker7_dtor_count, cxa_worker8_dtor_count;
static atomic_int cxa_cancel_reentrant_outer_order, cxa_cancel_reentrant_inner_order;
static uint32_t tls_key, tls_delete_key, tls_iteration_key, tls_live_delete_key;
static atomic_int tls_iteration_dtor_count, tls_iteration_dtor_error;
static atomic_int tls_live_delete_ready, tls_live_delete_release;
static atomic_int pthread_exit_tls_dtor_count;
static void TITAN_GUEST_ABI pthread_exit_test_destructor(void *opaque) {
    if (opaque == (void *)(uintptr_t)0xF1)
        atomic_fetch_add(&pthread_exit_tls_dtor_count, 1);
}
static void *TITAN_GUEST_ABI pthread_exit_worker(void *unused) {
    (void)unused;
    if (cxa_thread_atexit_fn(pthread_exit_test_destructor,
            (void *)(uintptr_t)0xF1, (void *)0xE001) != 0) return (void *)1;
    pthread_exit_fn((void *)(uintptr_t)0xE7);
    return (void *)(uintptr_t)0xE8;
}
static void TITAN_GUEST_ABI tls_destructor(void *p){if(p==(void *)(uintptr_t)0x1234)atomic_fetch_add(&destructor_count,1);}
static void TITAN_GUEST_ABI tls_iteration_destructor(void *p) {
    int count;
    if (p != (void *)(uintptr_t)0x1A7E) return;
    count = atomic_fetch_add(&tls_iteration_dtor_count, 1) + 1;
    if (count == 1 && setspecific_fn(tls_iteration_key,
            (void *)(uintptr_t)0x1A7E) != 0)
        atomic_store(&tls_iteration_dtor_error, 1);
}
static void *TITAN_GUEST_ABI tls_iteration_worker(void *unused) {
    (void)unused;
    if (setspecific_fn(tls_iteration_key, (void *)(uintptr_t)0x1A7E) != 0)
        return (void *)(uintptr_t)1;
    return (void *)(uintptr_t)0x1A7E;
}
static void *TITAN_GUEST_ABI tls_live_delete_worker(void *unused) {
    (void)unused;
    if (setspecific_fn(tls_live_delete_key,
            (void *)(uintptr_t)0x1234) != 0)
        return (void *)(uintptr_t)1;
    atomic_store(&tls_live_delete_ready, 1);
    while (!atomic_load(&tls_live_delete_release)) sched_yield();
    return (void *)(uintptr_t)0x1D;
}
static void TITAN_GUEST_ABI once_callback(void){atomic_fetch_add(&once_count,1);}
static void TITAN_GUEST_ABI once_cancel_initializer(void) {
    atomic_store(&once_cancel_init_started, 1);
    for (;;) {
        testcancel_fn();
        sched_yield_fn();
    }
}
static void TITAN_GUEST_ABI once_cancel_retry_initializer(void) {
    atomic_fetch_add(&once_cancel_retry_count, 1);
}
static void *TITAN_GUEST_ABI once_cancel_worker(void *unused) {
    (void)unused;
    if (once_fn(guest_once_cancel, once_cancel_initializer) != 0)
        return (void *)(uintptr_t)0xFA;
    return (void *)(uintptr_t)0xFB;
}
static void *TITAN_GUEST_ABI timed_mutex_worker(void *opaque){
    int rc=mtimedlock_fn(guest_mutex,(const struct timespec *)opaque);
    return (void *)(uintptr_t)rc;
}
static void *TITAN_GUEST_ABI detached_worker(void *unused) {
    (void)unused;
    atomic_store(&detached_started, 1);
    while (!atomic_load(&detached_release)) sched_yield();
    atomic_store(&detached_completed, 1);
    return (void *)(uintptr_t)0x77;
}
static void *TITAN_GUEST_ABI named_worker(void *unused) {
    (void)unused;
    if (!self_fn()) return (void *)1;
    atomic_store(&name_ready, 1);
    while (!atomic_load(&name_release)) sched_yield();
    return (void *)(uintptr_t)0x66;
}
static void *TITAN_GUEST_ABI getattr_worker(void *unused) {
    (void)unused;
    uint32_t id = self_fn();
    if (!id || getattr_np_fn(id, guest_worker_attr_storage) != 0)
        return (void *)1;
    size_t stack_size = 0, guard_size = 0;
    if (attr_getstacksize_fn(guest_worker_attr_storage, &stack_size) != 0 ||
        stack_size == 0 ||
        attr_getguardsize_fn(guest_worker_attr_storage, &guard_size) != 0)
        return (void *)2;
    if (attr_destroy_fn(guest_worker_attr_storage) != 0) return (void *)3;
    return (void *)(uintptr_t)0xDD;
}
static void *TITAN_GUEST_ABI semaphore_worker(void *unused) {
    (void)unused;
    atomic_store(&sem_worker_ready, 1);
    if (sem_wait_fn(guest_semaphore) != 0) return (void *)1;
    atomic_store(&sem_worker_passed, 1);
    return (void *)(uintptr_t)0xCC;
}
static void *TITAN_GUEST_ABI semaphore_cancel_worker(void *unused) {
    (void)unused;
    atomic_store(&sem_cancel_worker_ready, 1);
    if (sem_wait_fn(guest_semaphore) != 0) return (void *)1;
    return (void *)(uintptr_t)0xCD;
}
static void *TITAN_GUEST_ABI semaphore_timed_cancel_worker(void *unused) {
    (void)unused;
    struct timespec deadline;
    if (clock_gettime(CLOCK_REALTIME, &deadline) != 0) return (void *)1;
    deadline.tv_sec += 30;
    atomic_store(&sem_timed_cancel_worker_ready, 1);
    if (sem_timedwait_fn(guest_semaphore, &deadline) != 0) return (void *)2;
    return (void *)(uintptr_t)0xCE;
}
static void *TITAN_GUEST_ABI cxa_guard_waiter_worker(void *unused) {
    (void)unused;
    atomic_store(&cxa_guard_waiter_ready, 1);
    int result = cxa_guard_acquire_fn(&guest_cxa_guard_main);
    atomic_store(&cxa_guard_waiter_result, result);
    return (void *)(uintptr_t)0xEE;
}
static void TITAN_GUEST_ABI cxa_exit_test_destructor(void *opaque) {
    int value = (int)(uintptr_t)opaque;
    if (cxa_exit_order_count < 8)
        cxa_exit_order[cxa_exit_order_count++] = value;
    if (value == 3 && cxa_atexit_fn(cxa_exit_test_destructor,
            (void *)(uintptr_t)4, &cxa_dso_a_token) != 0)
        cxa_exit_reentrant_error = 1;
}
static void TITAN_GUEST_ABI cxa_tls_test_destructor(void *opaque) {
    int value = (int)(uintptr_t)opaque;
    int sequence = atomic_fetch_add(&cxa_dtor_sequence, 1) + 1;
    if (value == 2) atomic_store(&cxa_dtor_first_order, sequence);
    else if (value == 1) atomic_store(&cxa_dtor_second_order, sequence);
    else if (value == 3) atomic_fetch_add(&cxa_cancel_dtor_count, 1);
    else if (value == 4) {
        atomic_store(&cxa_reentrant_outer_order, sequence);
        if (cxa_thread_atexit_fn(cxa_tls_test_destructor,
                (void *)(uintptr_t)5, (void *)0xC003) != 0)
            atomic_store(&cxa_reentrant_inner_order, -1);
    } else if (value == 5) {
        atomic_store(&cxa_reentrant_inner_order, sequence);
    } else if (value == 6) {
        atomic_fetch_add(&cxa_main_dtor_count, 1);
    } else if (value == 7) {
        atomic_fetch_add(&cxa_worker7_dtor_count, 1);
    } else if (value == 8) {
        atomic_fetch_add(&cxa_worker8_dtor_count, 1);
    } else if (value == 9) {
        atomic_store(&cxa_cancel_reentrant_outer_order, sequence);
        if (cxa_thread_atexit_fn(cxa_tls_test_destructor,
                (void *)(uintptr_t)10, (void *)0xC006) != 0)
            atomic_store(&cxa_cancel_reentrant_inner_order, -1);
    } else if (value == 10) {
        atomic_store(&cxa_cancel_reentrant_inner_order, sequence);
    }
}
static void *TITAN_GUEST_ABI cxa_tls_worker(void *unused) {
    (void)unused;
    if (cxa_thread_atexit_fn(cxa_tls_test_destructor,
            (void *)(uintptr_t)1, (void *)0xC001) != 0) return (void *)1;
    if (cxa_thread_atexit_fn(cxa_tls_test_destructor,
            (void *)(uintptr_t)2, (void *)0xC001) != 0) return (void *)2;
    return (void *)(uintptr_t)0xDE;
}
static void *TITAN_GUEST_ABI cxa_isolation_worker(void *opaque) {
    uintptr_t value = (uintptr_t)opaque;
    if (cxa_thread_atexit_fn(cxa_tls_test_destructor,
            (void *)value, (void *)0xC005) != 0) return (void *)1;
    return (void *)(value + 0x100);
}
static void *TITAN_GUEST_ABI cxa_reentrant_worker(void *unused) {
    (void)unused;
    if (cxa_thread_atexit_fn(cxa_tls_test_destructor,
            (void *)(uintptr_t)4, (void *)0xC003) != 0) return (void *)1;
    return (void *)(uintptr_t)0xD5;
}
static void *TITAN_GUEST_ABI cxa_cancel_reentrant_worker(void *unused) {
    (void)unused;
    if (cxa_thread_atexit_fn(cxa_tls_test_destructor,
            (void *)(uintptr_t)9, (void *)0xC006) != 0) return (void *)1;
    atomic_store(&cancel_worker_ready, 1);
    for (;;) {
        sched_yield();
        testcancel_fn();
    }
    return NULL;
}
static void *TITAN_GUEST_ABI cxa_cancel_worker(void *unused) {
    (void)unused;
    if (cxa_thread_atexit_fn(cxa_tls_test_destructor,
            (void *)(uintptr_t)3, (void *)0xC002) != 0) return (void *)1;
    atomic_store(&cancel_worker_ready, 1);
    for (;;) {
        sched_yield();
        testcancel_fn();
    }
    return NULL;
}
static void *TITAN_GUEST_ABI cancel_worker(void *unused) {
    (void)unused;
    atomic_store(&cancel_worker_ready, 1);
    for (;;) {
        sched_yield();
        testcancel_fn();
    }
    return NULL;
}
static void *TITAN_GUEST_ABI barrier_worker(void *unused) {
    (void)unused;
    int result = barrier_wait_fn(guest_barrier);
    if (result != 0 && result != PTHREAD_BARRIER_SERIAL_THREAD)
        return (void *)1;
    atomic_store(&barrier_worker_passed, 1);
    return (void *)(uintptr_t)0xAA;
}
static void *TITAN_GUEST_ABI robust_owner_worker(void *unused) {
    (void)unused;
    if (mlock_fn(guest_robust_mutex) != 0) return (void *)1;
    /* Deliberately return while still owning the robust mutex. */
    return (void *)(uintptr_t)0xBB;
}
static void *TITAN_GUEST_ABI spinlock_worker(void *unused) {
    (void)unused;
    if (spin_lock_fn(guest_spinlock) != 0) return (void *)1;
    atomic_store(&spin_worker_acquired, 1);
    if (spin_unlock_fn(guest_spinlock) != 0) return (void *)2;
    return (void *)(uintptr_t)0x99;
}
static void *TITAN_GUEST_ABI rwlock_writer_worker(void *unused) {
    (void)unused;
    if (rwlock_wrlock_fn(guest_rwlock) != 0) return (void *)1;
    atomic_store(&rwlock_writer_acquired, 1);
    if (rwlock_unlock_fn(guest_rwlock) != 0) return (void *)2;
    return (void *)(uintptr_t)0x88;
}
static void *TITAN_GUEST_ABI worker(void *unused){
    (void)unused;
    if(!self_fn())return (void *)1;
    if(setspecific_fn(tls_key,(void *)(uintptr_t)0x9999)!=0)return (void *)2;
    if(setspecific_fn(tls_key,(void *)(uintptr_t)0x1234)!=0)return (void *)5;
    if(getspecific_fn(tls_key)!=(void *)(uintptr_t)0x1234)return (void *)4;
    if(mlock_fn(guest_mutex)!=0)return (void *)3;
    atomic_store(&ready,1);
    csignal_fn(guest_cond);
    munlock_fn(guest_mutex);
    return (void *)(uintptr_t)0x55;
}
#define FIND(name,var,type) do{for(size_t i=0;i<n;i++)if(!strcmp(s[i].symbol,name))var=(type)s[i].func;}while(0)
int main(void){
    size_t n=0;DynLibFunction *s=titan_platform_base_symbols(&n);
    FIND("pthread_mutex_init",minit_fn,InitFn); FIND("pthread_mutex_destroy",mdestroy_fn,MutexFn);
    FIND("pthread_mutex_lock",mlock_fn,MutexFn); FIND("pthread_mutex_unlock",munlock_fn,MutexFn); FIND("pthread_mutex_timedlock",mtimedlock_fn,MutexTimedLockFn);
    FIND("pthread_cond_init",cinit_fn,InitFn); FIND("pthread_cond_signal",csignal_fn,CondFn);
    FIND("pthread_cond_destroy",cdestroy_fn,CondFn); FIND("pthread_cond_wait",cwait_fn,CondWaitFn); FIND("pthread_cond_timedwait",ctimedwait_fn,CondTimedWaitFn);
    FIND("pthread_create",create_fn,CreateFn); FIND("pthread_join",join_fn,JoinFn);
    FIND("__cxa_atexit",cxa_atexit_fn,CxaAtExitFn);
    FIND("__cxa_finalize",cxa_finalize_fn,CxaFinalizeFn);
    FIND("__cxa_thread_atexit_impl",cxa_thread_atexit_fn,CxaThreadAtExitFn);
    FIND("__cxa_guard_acquire",cxa_guard_acquire_fn,CxaGuardAcquireFn);
    FIND("__cxa_guard_release",cxa_guard_release_fn,CxaGuardFn);
    FIND("__cxa_guard_abort",cxa_guard_abort_fn,CxaGuardFn);
    if (cxa_thread_atexit_fn(cxa_tls_test_destructor,
            (void *)(uintptr_t)6, (void *)0xC004) != 0) return 250;
    FIND("pthread_getcpuclockid",getcpuclockid_fn,GetCpuClockIdFn);
    FIND("pthread_kill",pthread_kill_fn,KillFn);
    FIND("pthread_exit",pthread_exit_fn,PthreadExitFn);
    FIND("pthread_cancel",cancel_fn,CancelFn);
    FIND("pthread_testcancel",testcancel_fn,TestCancelFn);
    FIND("pthread_setcancelstate",setcancelstate_fn,SetCancelStateFn);
    FIND("pthread_setcanceltype",setcanceltype_fn,SetCancelTypeFn);
    FIND("pthread_once",once_fn,OnceFn); FIND("pthread_key_create",key_create_fn,KeyCreateFn);
    FIND("pthread_setspecific",setspecific_fn,SetSpecificFn); FIND("pthread_getspecific",getspecific_fn,GetSpecificFn);
    FIND("pthread_key_delete",key_delete_fn,KeyDeleteFn); FIND("pthread_self",self_fn,SelfFn);
    FIND("pthread_setname_np",setname_fn,SetNameFn); FIND("pthread_getname_np",getname_fn,GetNameFn);
    FIND("pthread_getschedparam",getschedparam_fn,GetSchedParamFn);
    FIND("pthread_setschedparam",setschedparam_fn,SetSchedParamFn);
    FIND("pthread_setschedprio",setschedprio_fn,SetSchedPrioFn);
    FIND("sched_yield",sched_yield_fn,SchedYieldFn);
    FIND("pthread_getattr_np",getattr_np_fn,GetAttrNpFn);
    FIND("pthread_attr_init",attr_init_fn,AttrInitFn);
    FIND("pthread_attr_destroy",attr_destroy_fn,AttrDestroyFn);
    FIND("pthread_attr_setdetachstate",attr_setdetachstate_fn,AttrSetDetachStateFn);
    FIND("pthread_attr_getdetachstate",attr_getdetachstate_fn,AttrGetDetachStateFn);
    FIND("pthread_attr_setstacksize",attr_setstacksize_fn,AttrSetSizeFn);
    FIND("pthread_attr_setstack",attr_setstack_fn,AttrSetStackFn);
    FIND("pthread_attr_getstack",attr_getstack_fn,AttrGetStackFn);
    FIND("pthread_attr_getstacksize",attr_getstacksize_fn,AttrGetSizeFn);
    FIND("pthread_attr_setguardsize",attr_setguardsize_fn,AttrSetSizeFn);
    FIND("pthread_attr_getguardsize",attr_getguardsize_fn,AttrGetSizeFn);
    FIND("pthread_attr_setschedpolicy",attr_setschedpolicy_fn,AttrSetPolicyFn);
    FIND("pthread_attr_getschedpolicy",attr_getschedpolicy_fn,AttrGetPolicyFn);
    FIND("pthread_attr_setschedparam",attr_setschedparam_fn,AttrSetSchedParamFn);
    FIND("pthread_attr_getschedparam",attr_getschedparam_fn,AttrGetSchedParamFn);
    FIND("pthread_attr_setinheritsched",attr_setinheritsched_fn,AttrSetInheritFn);
    FIND("pthread_attr_getinheritsched",attr_getinheritsched_fn,AttrGetInheritFn);
    FIND("pthread_attr_setscope",attr_setscope_fn,AttrSetScopeFn);
    FIND("pthread_attr_getscope",attr_getscope_fn,AttrGetScopeFn);
    FIND("pthread_attr_setaffinity_np",attr_setaffinity_fn,AttrSetAffinityFn);
    FIND("pthread_attr_getaffinity_np",attr_getaffinity_fn,AttrGetAffinityFn);
    FIND("pthread_mutexattr_init",mutexattr_init_fn,MutexAttrInitFn);
    FIND("pthread_mutexattr_destroy",mutexattr_destroy_fn,MutexAttrDestroyFn);
    FIND("pthread_mutexattr_settype",mutexattr_settype_fn,MutexAttrSetTypeFn);
    FIND("pthread_mutexattr_gettype",mutexattr_gettype_fn,MutexAttrGetTypeFn);
    FIND("pthread_mutexattr_setrobust",mutexattr_setrobust_fn,MutexAttrSetRobustFn);
    FIND("pthread_mutexattr_getrobust",mutexattr_getrobust_fn,MutexAttrGetRobustFn);
    FIND("pthread_mutex_consistent",mutex_consistent_fn,MutexConsistentFn);
    FIND("pthread_mutexattr_setprotocol",mutexattr_setprotocol_fn,MutexAttrSetProtocolFn);
    FIND("pthread_mutexattr_getprotocol",mutexattr_getprotocol_fn,MutexAttrGetProtocolFn);
    FIND("pthread_mutexattr_setprioceiling",mutexattr_setprioceiling_fn,MutexAttrSetCeilingFn);
    FIND("pthread_mutexattr_getprioceiling",mutexattr_getprioceiling_fn,MutexAttrGetCeilingFn);
    FIND("pthread_mutex_getprioceiling",mutex_getprioceiling_fn,MutexGetCeilingFn);
    FIND("pthread_mutex_setprioceiling",mutex_setprioceiling_fn,MutexSetCeilingFn);
    FIND("pthread_mutexattr_setpshared",mutexattr_setpshared_fn,MutexAttrSetPsharedFn);
    FIND("pthread_mutexattr_getpshared",mutexattr_getpshared_fn,MutexAttrGetPsharedFn);
    FIND("pthread_condattr_init",condattr_init_fn,CondAttrInitFn);
    FIND("pthread_condattr_destroy",condattr_destroy_fn,CondAttrDestroyFn);
    FIND("pthread_condattr_setclock",condattr_setclock_fn,CondAttrSetClockFn);
    FIND("pthread_condattr_getclock",condattr_getclock_fn,CondAttrGetClockFn);
    FIND("pthread_condattr_setpshared",condattr_setpshared_fn,CondAttrSetPsharedFn);
    FIND("pthread_condattr_getpshared",condattr_getpshared_fn,CondAttrGetPsharedFn);
    FIND("pthread_spin_init",spin_init_fn,SpinInitFn);
    FIND("pthread_spin_destroy",spin_destroy_fn,SpinOpFn);
    FIND("pthread_spin_lock",spin_lock_fn,SpinOpFn);
    FIND("pthread_spin_trylock",spin_trylock_fn,SpinOpFn);
    FIND("pthread_spin_unlock",spin_unlock_fn,SpinOpFn);
    FIND("pthread_barrierattr_init",barrierattr_init_fn,BarrierAttrInitFn);
    FIND("pthread_barrierattr_destroy",barrierattr_destroy_fn,BarrierAttrDestroyFn);
    FIND("pthread_barrierattr_setpshared",barrierattr_setpshared_fn,BarrierAttrSetPsharedFn);
    FIND("pthread_barrierattr_getpshared",barrierattr_getpshared_fn,BarrierAttrGetPsharedFn);
    FIND("pthread_barrier_init",barrier_init_fn,BarrierInitFn);
    FIND("pthread_barrier_destroy",barrier_destroy_fn,BarrierOpFn);
    FIND("pthread_barrier_wait",barrier_wait_fn,BarrierOpFn);
    FIND("sem_init",sem_init_fn,SemInitFn);
    FIND("sem_destroy",sem_destroy_fn,SemOpFn);
    FIND("sem_wait",sem_wait_fn,SemOpFn);
    FIND("sem_trywait",sem_trywait_fn,SemOpFn);
    FIND("sem_timedwait",sem_timedwait_fn,SemTimedWaitFn);
    FIND("sem_post",sem_post_fn,SemOpFn);
    FIND("sem_getvalue",sem_getvalue_fn,SemGetValueFn);
    FIND("pthread_rwlockattr_init",rwlockattr_init_fn,RwlockAttrInitFn);
    FIND("pthread_rwlockattr_destroy",rwlockattr_destroy_fn,RwlockAttrDestroyFn);
    FIND("pthread_rwlockattr_setpshared",rwlockattr_setpshared_fn,RwlockAttrSetPsharedFn);
    FIND("pthread_rwlockattr_getpshared",rwlockattr_getpshared_fn,RwlockAttrGetPsharedFn);
    FIND("pthread_rwlock_init",rwlock_init_fn,RwlockInitFn);
    FIND("pthread_rwlock_destroy",rwlock_destroy_fn,RwlockOpFn);
    FIND("pthread_rwlock_rdlock",rwlock_rdlock_fn,RwlockOpFn);
    FIND("pthread_rwlock_wrlock",rwlock_wrlock_fn,RwlockOpFn);
    FIND("pthread_rwlock_tryrdlock",rwlock_tryrdlock_fn,RwlockOpFn);
    FIND("pthread_rwlock_trywrlock",rwlock_trywrlock_fn,RwlockOpFn);
    FIND("pthread_rwlock_timedrdlock",rwlock_timedrdlock_fn,RwlockTimedFn);
    FIND("pthread_rwlock_timedwrlock",rwlock_timedwrlock_fn,RwlockTimedFn);
    FIND("pthread_rwlock_unlock",rwlock_unlock_fn,RwlockOpFn);
    if(!minit_fn||!mdestroy_fn||!mlock_fn||!munlock_fn||!mtimedlock_fn||!cinit_fn||!csignal_fn||!cdestroy_fn||!cwait_fn||!ctimedwait_fn||!create_fn||!join_fn||!cxa_atexit_fn||!cxa_finalize_fn||!cxa_thread_atexit_fn||!cxa_guard_acquire_fn||!cxa_guard_release_fn||!cxa_guard_abort_fn||!getcpuclockid_fn||!pthread_kill_fn||!pthread_exit_fn||!cancel_fn||!testcancel_fn||!setcancelstate_fn||!setcanceltype_fn||!once_fn||!key_create_fn||!setspecific_fn||!getspecific_fn||!key_delete_fn||!self_fn||!setname_fn||!getname_fn||!getschedparam_fn||!setschedparam_fn||!setschedprio_fn||!sched_yield_fn||!spin_init_fn||!spin_destroy_fn||!spin_lock_fn||!spin_trylock_fn||!spin_unlock_fn||!barrierattr_init_fn||!barrierattr_destroy_fn||!barrierattr_setpshared_fn||!barrierattr_getpshared_fn||!barrier_init_fn||!barrier_destroy_fn||!barrier_wait_fn||!sem_init_fn||!sem_destroy_fn||!sem_wait_fn||!sem_trywait_fn||!sem_timedwait_fn||!sem_post_fn||!sem_getvalue_fn||!getattr_np_fn||!attr_init_fn||!attr_destroy_fn||!attr_setdetachstate_fn||!attr_getdetachstate_fn||!attr_setstack_fn||!attr_getstack_fn||!attr_setstacksize_fn||!attr_getstacksize_fn||!attr_setguardsize_fn||!attr_getguardsize_fn||!attr_setschedpolicy_fn||!attr_getschedpolicy_fn||!attr_setschedparam_fn||!attr_getschedparam_fn||!attr_setinheritsched_fn||!attr_getinheritsched_fn||!attr_setscope_fn||!attr_getscope_fn||!attr_setaffinity_fn||!attr_getaffinity_fn||!mutexattr_init_fn||!mutexattr_destroy_fn||!mutexattr_settype_fn||!mutexattr_gettype_fn||!mutexattr_setrobust_fn||!mutexattr_getrobust_fn||!mutex_consistent_fn||!mutexattr_setprotocol_fn||!mutexattr_getprotocol_fn||!mutexattr_setprioceiling_fn||!mutexattr_getprioceiling_fn||!mutex_getprioceiling_fn||!mutex_setprioceiling_fn||!mutexattr_setpshared_fn||!mutexattr_getpshared_fn||!condattr_init_fn||!condattr_destroy_fn||!condattr_setclock_fn||!condattr_getclock_fn||!condattr_setpshared_fn||!condattr_getpshared_fn||!rwlockattr_init_fn||!rwlockattr_destroy_fn||!rwlockattr_setpshared_fn||!rwlockattr_getpshared_fn||!rwlock_init_fn||!rwlock_destroy_fn||!rwlock_rdlock_fn||!rwlock_wrlock_fn||!rwlock_tryrdlock_fn||!rwlock_trywrlock_fn||!rwlock_timedrdlock_fn||!rwlock_timedwrlock_fn||!rwlock_unlock_fn)return 1;
    if(minit_fn(guest_mutex,NULL)||cinit_fn(guest_cond,NULL))return 2;
    if(mlock_fn(guest_mutex))return 3;
    struct timespec deadline; if(clock_gettime(CLOCK_REALTIME,&deadline)!=0)return 14;
    deadline.tv_nsec+=20000000L; if(deadline.tv_nsec>=1000000000L){deadline.tv_sec++;deadline.tv_nsec-=1000000000L;}
    if(ctimedwait_fn(guest_cond,guest_mutex,&deadline)!=ETIMEDOUT)return 15;
    uint32_t timed_tid=0; if(create_fn(&timed_tid,NULL,timed_mutex_worker,&deadline)||!timed_tid)return 24;
    void *timed_result=NULL; if(join_fn(timed_tid,&timed_result)||timed_result!=(void *)(uintptr_t)ETIMEDOUT)return 25;
    if(munlock_fn(guest_mutex))return 16;

    unsigned char guest_cond_attr[64] = {0};
    clockid_t guest_cond_clock = (clockid_t)-1;
    int guest_cond_pshared = -1;
    if (condattr_init_fn(NULL) != EINVAL) return 105;
    if (condattr_init_fn(guest_cond_attr) != 0 ||
        condattr_init_fn(guest_cond_attr) != EBUSY) return 106;
    if (condattr_getclock_fn(guest_cond_attr, &guest_cond_clock) != 0 ||
        guest_cond_clock != CLOCK_REALTIME) return 107;
    if (condattr_getpshared_fn(guest_cond_attr, &guest_cond_pshared) != 0 ||
        guest_cond_pshared != PTHREAD_PROCESS_PRIVATE) return 108;
    if (condattr_setpshared_fn(guest_cond_attr, PTHREAD_PROCESS_SHARED) != ENOTSUP)
        return 109;
    if (condattr_setpshared_fn(guest_cond_attr, -1) != EINVAL ||
        condattr_setpshared_fn(guest_cond_attr, PTHREAD_PROCESS_PRIVATE) != 0)
        return 110;
    if (condattr_setclock_fn(guest_cond_attr, CLOCK_MONOTONIC) != 0 ||
        condattr_getclock_fn(guest_cond_attr, &guest_cond_clock) != 0 ||
        guest_cond_clock != CLOCK_MONOTONIC) return 111;
    if (condattr_setclock_fn(guest_cond_attr, (clockid_t)-1) != EINVAL)
        return 112;
    if (condattr_getclock_fn(guest_cond_attr, NULL) != EINVAL ||
        condattr_getpshared_fn(guest_cond_attr, NULL) != EINVAL) return 113;
    if (cinit_fn(guest_monotonic_cond, guest_cond_attr) != 0) return 114;
    if (cinit_fn(guest_monotonic_cond, guest_cond_attr) != EBUSY) return 115;
    if (cinit_fn(guest_cond_bad_attr, (const void *)0x1234) != EINVAL)
        return 116;
    if (mlock_fn(guest_mutex) != 0) return 117;
    struct timespec monotonic_deadline;
    if (clock_gettime(CLOCK_MONOTONIC, &monotonic_deadline) != 0) return 118;
    monotonic_deadline.tv_nsec += 20000000L;
    if (monotonic_deadline.tv_nsec >= 1000000000L) {
        monotonic_deadline.tv_sec++;
        monotonic_deadline.tv_nsec -= 1000000000L;
    }
    if (ctimedwait_fn(guest_monotonic_cond, guest_mutex,
                      &monotonic_deadline) != ETIMEDOUT) return 119;
    if (munlock_fn(guest_mutex) != 0) return 120;
    if (cdestroy_fn(guest_monotonic_cond) != 0 ||
        cdestroy_fn(guest_monotonic_cond) != EINVAL) return 121;
    if (condattr_destroy_fn(guest_cond_attr) != 0 ||
        condattr_destroy_fn(guest_cond_attr) != EINVAL) return 122;
    uint32_t main_guest_tid = self_fn();
    if (!main_guest_tid || setname_fn(main_guest_tid, "titan-main") != 0) return 26;
    char main_thread_name[16] = {0};
    if (getname_fn(main_guest_tid, main_thread_name,
                   sizeof(main_thread_name)) != 0 ||
        strcmp(main_thread_name, "titan-main") != 0) return 27;
    unsigned char guest_main_attr_storage[64] = {0};
    if (getattr_np_fn(main_guest_tid, guest_main_attr_storage) != 0) return 205;
    size_t main_stack_size = 0, main_guard_size = 0;
    if (attr_getstacksize_fn(guest_main_attr_storage, &main_stack_size) != 0 ||
        main_stack_size == 0 ||
        attr_getguardsize_fn(guest_main_attr_storage, &main_guard_size) != 0)
        return 206;
    void *main_stack_address = NULL;
    size_t main_stack_range = 0;
    if (attr_getstack_fn(guest_main_attr_storage, &main_stack_address,
                         &main_stack_range) != 0 ||
        main_stack_address == NULL || main_stack_range == 0 ||
        main_stack_range != main_stack_size) return 212;
    if (attr_getstack_fn(guest_main_attr_storage, NULL,
                         &main_stack_range) != EINVAL ||
        attr_getstack_fn(guest_main_attr_storage, &main_stack_address,
                         NULL) != EINVAL) return 213;
    unsigned char guest_custom_attr[64] = {0};
    if (attr_init_fn(guest_custom_attr) != 0) return 214;
    if (attr_setstack_fn(guest_custom_attr, guest_custom_stack,
                         sizeof(guest_custom_stack)) != 0) return 215;
    void *custom_stack_address = NULL;
    size_t custom_stack_size = 0;
    if (attr_getstack_fn(guest_custom_attr, &custom_stack_address,
                         &custom_stack_size) != 0 ||
        custom_stack_address != guest_custom_stack ||
        custom_stack_size != sizeof(guest_custom_stack)) return 216;
    if (attr_setstack_fn(guest_custom_attr, NULL,
                         sizeof(guest_custom_stack)) != EINVAL ||
        attr_setstack_fn(guest_custom_attr, guest_custom_stack, 1024) != EINVAL)
        return 217;
    if (attr_destroy_fn(guest_custom_attr) != 0) return 218;

    if (getattr_np_fn(UINT32_MAX, guest_main_attr_storage) != ESRCH ||
        getattr_np_fn(main_guest_tid, NULL) != EINVAL) return 207;
    /* Reusing the same opaque guest attr token refreshes its host snapshot. */
    if (getattr_np_fn(main_guest_tid, guest_main_attr_storage) != 0)
        return 208;
    if (attr_destroy_fn(guest_main_attr_storage) != 0) return 209;
    uint32_t getattr_tid = 0;
    if (create_fn(&getattr_tid, NULL, getattr_worker, NULL) != 0 ||
        !getattr_tid) return 210;
    void *getattr_result = NULL;
    if (join_fn(getattr_tid, &getattr_result) != 0 ||
        getattr_result != (void *)(uintptr_t)0xDD) return 211;

    if (setname_fn(main_guest_tid, NULL) != EINVAL) return 28;
    int main_sched_policy = -1;
    struct sched_param main_sched_param;
    memset(&main_sched_param, 0, sizeof(main_sched_param));
    if (getschedparam_fn(main_guest_tid, &main_sched_policy,
                         &main_sched_param) != 0 ||
        main_sched_policy != SCHED_OTHER ||
        main_sched_param.sched_priority != 0) return 123;
    if (setschedparam_fn(main_guest_tid, SCHED_OTHER,
                         &main_sched_param) != 0) return 124;
    if (setschedparam_fn(main_guest_tid, -1, &main_sched_param) != EINVAL)
        return 125;
    if (setschedparam_fn(main_guest_tid, SCHED_OTHER, NULL) != EINVAL)
        return 126;
    if (getschedparam_fn(main_guest_tid, NULL, &main_sched_param) != EINVAL ||
        getschedparam_fn(main_guest_tid, &main_sched_policy, NULL) != EINVAL)
        return 127;
    if (setschedprio_fn(main_guest_tid, 0) != 0 ||
        setschedprio_fn(main_guest_tid, 1) != EINVAL) return 128;
    if (getschedparam_fn(UINT32_MAX, &main_sched_policy,
                         &main_sched_param) != ESRCH ||
        setschedparam_fn(UINT32_MAX, SCHED_OTHER, &main_sched_param) != ESRCH ||
        setschedprio_fn(UINT32_MAX, 0) != ESRCH) return 129;
    if (sched_yield_fn() != 0) return 130;
    testcancel_fn();
    clockid_t guest_cpu_clock = (clockid_t)-1;
    struct timespec guest_cpu_time;
    uint32_t cpu_clock_guest_id = self_fn();
    if (!cpu_clock_guest_id ||
        getcpuclockid_fn(cpu_clock_guest_id, &guest_cpu_clock) != 0)
        return 219;
    if (clock_gettime(guest_cpu_clock, &guest_cpu_time) != 0 ||
        guest_cpu_time.tv_sec < 0 || guest_cpu_time.tv_nsec < 0)
        return 220;
    if (getcpuclockid_fn(cpu_clock_guest_id, NULL) != EINVAL ||
        getcpuclockid_fn(UINT32_MAX, &guest_cpu_clock) != ESRCH)
        return 221;
    if (pthread_kill_fn(cpu_clock_guest_id, 0) != 0 ||
        pthread_kill_fn(UINT32_MAX, 0) != ESRCH ||
        pthread_kill_fn(cpu_clock_guest_id, -1) != EINVAL) return 231;
    int previous_cancel_state = -1;
    if (setcancelstate_fn(PTHREAD_CANCEL_DISABLE, &previous_cancel_state) != 0 ||
        previous_cancel_state != PTHREAD_CANCEL_ENABLE) return 170;
    int disabled_old_state = -1;
    if (setcancelstate_fn(PTHREAD_CANCEL_ENABLE, &disabled_old_state) != 0 ||
        disabled_old_state != PTHREAD_CANCEL_DISABLE) return 171;
    if (setcancelstate_fn(99, NULL) != EINVAL) return 172;
    int previous_cancel_type = -1;
    if (setcanceltype_fn(PTHREAD_CANCEL_ASYNCHRONOUS,
                         &previous_cancel_type) != 0 ||
        previous_cancel_type != PTHREAD_CANCEL_DEFERRED) return 173;
    int async_old_type = -1;
    if (setcanceltype_fn(PTHREAD_CANCEL_DEFERRED, &async_old_type) != 0 ||
        async_old_type != PTHREAD_CANCEL_ASYNCHRONOUS) return 174;
    if (setcanceltype_fn(99, NULL) != EINVAL) return 175;

    uint32_t cancel_tid = 0;
    if (create_fn(&cancel_tid, NULL, cancel_worker, NULL) != 0 || !cancel_tid)
        return 176;
    while (!atomic_load(&cancel_worker_ready)) sched_yield();
    if (cancel_fn(cancel_tid) != 0) return 177;
    void *cancel_result = NULL;
    if (join_fn(cancel_tid, &cancel_result) != 0 ||
        cancel_result != PTHREAD_CANCELED) return 178;
    if (cancel_fn(UINT32_MAX) != ESRCH) return 179;
    atomic_store(&pthread_exit_tls_dtor_count, 0);
    uint32_t pthread_exit_tid = 0;
    if (create_fn(&pthread_exit_tid, NULL, pthread_exit_worker, NULL) != 0 ||
        !pthread_exit_tid) return 264;
    void *pthread_exit_result = NULL;
    if (join_fn(pthread_exit_tid, &pthread_exit_result) != 0 ||
        pthread_exit_result != (void *)(uintptr_t)0xE7 ||
        atomic_load(&pthread_exit_tls_dtor_count) != 1) return 265;

    if (cxa_thread_atexit_fn(NULL, NULL, NULL) != -1 || errno != EINVAL)
        return 240;
    atomic_store(&cxa_dtor_sequence, 0);
    atomic_store(&cxa_dtor_first_order, 0);
    atomic_store(&cxa_dtor_second_order, 0);
    uint32_t cxa_tid = 0;
    if (create_fn(&cxa_tid, NULL, cxa_tls_worker, NULL) != 0 || !cxa_tid)
        return 241;
    void *cxa_result = NULL;
    if (join_fn(cxa_tid, &cxa_result) != 0 ||
        cxa_result != (void *)(uintptr_t)0xDE) return 242;
    if (atomic_load(&cxa_dtor_sequence) != 2 ||
        atomic_load(&cxa_dtor_first_order) != 1 ||
        atomic_load(&cxa_dtor_second_order) != 2) return 243;

    atomic_store(&cancel_worker_ready, 0);
    atomic_store(&cxa_cancel_dtor_count, 0);
    uint32_t cxa_cancel_tid = 0;
    if (create_fn(&cxa_cancel_tid, NULL, cxa_cancel_worker, NULL) != 0 ||
        !cxa_cancel_tid) return 244;
    while (!atomic_load(&cancel_worker_ready)) sched_yield();
    if (cancel_fn(cxa_cancel_tid) != 0) return 245;
    void *cxa_cancel_result = NULL;
    if (join_fn(cxa_cancel_tid, &cxa_cancel_result) != 0 ||
        cxa_cancel_result != PTHREAD_CANCELED ||
        atomic_load(&cxa_cancel_dtor_count) != 1) return 246;
    errno = 0;
    if (cxa_guard_acquire_fn(NULL) != 0 || errno != EINVAL) return 247;
    if (cxa_guard_acquire_fn(&guest_cxa_guard_main) != 1) return 248;
    uint32_t guard_waiter_tid = 0;
    if (create_fn(&guard_waiter_tid, NULL, cxa_guard_waiter_worker, NULL) != 0 ||
        !guard_waiter_tid) return 249;
    while (!atomic_load(&cxa_guard_waiter_ready)) sched_yield();
    cxa_guard_release_fn(&guest_cxa_guard_main);
    void *guard_waiter_result = NULL;
    if (join_fn(guard_waiter_tid, &guard_waiter_result) != 0 ||
        guard_waiter_result != (void *)(uintptr_t)0xEE ||
        atomic_load(&cxa_guard_waiter_result) != 0) return 250;
    if (cxa_guard_acquire_fn(&guest_cxa_guard_main) != 0 ||
        ((volatile unsigned char *)&guest_cxa_guard_main)[0] != 1) return 251;

    if (cxa_guard_acquire_fn(&guest_cxa_guard_abort) != 1) return 252;
    cxa_guard_abort_fn(&guest_cxa_guard_abort);
    if (cxa_guard_acquire_fn(&guest_cxa_guard_abort) != 1) return 253;
    cxa_guard_release_fn(&guest_cxa_guard_abort);
    if (cxa_guard_acquire_fn(&guest_cxa_guard_abort) != 0) return 254;
    errno = 0;
    cxa_guard_release_fn(NULL);
    if (errno != EINVAL) return 255;
    errno = 0;
    cxa_guard_abort_fn(NULL);
    if (errno != EINVAL) return 256;

    cxa_exit_order_count = 0;
    cxa_exit_reentrant_error = 0;
    if (cxa_atexit_fn(NULL, NULL, &cxa_dso_a_token) != -1 ||
        errno != EINVAL) return 257;
    if (cxa_atexit_fn(cxa_exit_test_destructor,
            (void *)(uintptr_t)1, &cxa_dso_a_token) != 0 ||
        cxa_atexit_fn(cxa_exit_test_destructor,
            (void *)(uintptr_t)2, &cxa_dso_b_token) != 0 ||
        cxa_atexit_fn(cxa_exit_test_destructor,
            (void *)(uintptr_t)3, &cxa_dso_a_token) != 0) return 258;
    cxa_finalize_fn(&cxa_dso_a_token);
    if (cxa_exit_order_count != 3 ||
        cxa_exit_order[0] != 3 || cxa_exit_order[1] != 4 ||
        cxa_exit_order[2] != 1 || cxa_exit_reentrant_error) return 259;
    cxa_finalize_fn(&cxa_dso_a_token);
    if (cxa_exit_order_count != 3) return 260;
    cxa_finalize_fn(&cxa_dso_b_token);
    if (cxa_exit_order_count != 4 || cxa_exit_order[3] != 2) return 261;
    if (cxa_atexit_fn(cxa_exit_test_destructor,
            (void *)(uintptr_t)5, NULL) != 0) return 262;
    cxa_finalize_fn(NULL);
    if (cxa_exit_order_count != 5 || cxa_exit_order[4] != 5) return 263;



    /* A destructor may register another destructor; it must run immediately
     * before the older callback, preserving LIFO order during cleanup. */
    atomic_store(&cxa_dtor_sequence, 0);
    atomic_store(&cxa_reentrant_outer_order, 0);
    atomic_store(&cxa_reentrant_inner_order, 0);
    uint32_t cxa_reentrant_tid = 0;
    if (create_fn(&cxa_reentrant_tid, NULL, cxa_reentrant_worker, NULL) != 0 ||
        !cxa_reentrant_tid) return 247;
    void *cxa_reentrant_result = NULL;
    if (join_fn(cxa_reentrant_tid, &cxa_reentrant_result) != 0 ||
        cxa_reentrant_result != (void *)(uintptr_t)0xD5) return 248;
    if (atomic_load(&cxa_dtor_sequence) != 2 ||
        atomic_load(&cxa_reentrant_outer_order) != 1 ||
        atomic_load(&cxa_reentrant_inner_order) != 2) return 249;
    /* Two live workers own independent TLS destructor lists, even when they
     * register the same callback concurrently with distinct object values. */
    atomic_store(&cxa_worker7_dtor_count, 0);
    atomic_store(&cxa_worker8_dtor_count, 0);
    uint32_t cxa_worker7_tid = 0, cxa_worker8_tid = 0;
    if (create_fn(&cxa_worker7_tid, NULL, cxa_isolation_worker,
            (void *)(uintptr_t)7) != 0 || !cxa_worker7_tid) return 252;
    if (create_fn(&cxa_worker8_tid, NULL, cxa_isolation_worker,
            (void *)(uintptr_t)8) != 0 || !cxa_worker8_tid) return 253;
    void *cxa_worker7_result = NULL, *cxa_worker8_result = NULL;
    if (join_fn(cxa_worker7_tid, &cxa_worker7_result) != 0 ||
        cxa_worker7_result != (void *)(uintptr_t)0x107) return 254;
    if (join_fn(cxa_worker8_tid, &cxa_worker8_result) != 0 ||
        cxa_worker8_result != (void *)(uintptr_t)0x108) return 255;
    if (atomic_load(&cxa_worker7_dtor_count) != 1 ||
        atomic_load(&cxa_worker8_dtor_count) != 1) return 256;
    /* Cancellation cleanup must also drain destructors registered
     * reentrantly by another destructor, preserving LIFO order. */
    atomic_store(&cancel_worker_ready, 0);
    atomic_store(&cxa_dtor_sequence, 0);
    atomic_store(&cxa_cancel_reentrant_outer_order, 0);
    atomic_store(&cxa_cancel_reentrant_inner_order, 0);
    uint32_t cxa_cancel_reentrant_tid = 0;
    if (create_fn(&cxa_cancel_reentrant_tid, NULL,
            cxa_cancel_reentrant_worker, NULL) != 0 ||
        !cxa_cancel_reentrant_tid) return 257;
    while (!atomic_load(&cancel_worker_ready)) sched_yield();
    if (cancel_fn(cxa_cancel_reentrant_tid) != 0) return 258;
    void *cxa_cancel_reentrant_result = NULL;
    if (join_fn(cxa_cancel_reentrant_tid, &cxa_cancel_reentrant_result) != 0 ||
        cxa_cancel_reentrant_result != PTHREAD_CANCELED) return 259;
    if (atomic_load(&cxa_dtor_sequence) != 2 ||
        atomic_load(&cxa_cancel_reentrant_outer_order) != 1 ||
        atomic_load(&cxa_cancel_reentrant_inner_order) != 2) return 260;
    /* Worker cleanup must not drain the main thread's TLS destructor list. */
    if (atomic_load(&cxa_main_dtor_count) != 0) return 251;
    if (setname_fn(main_guest_tid, "thread-name-is-too-long") != ERANGE) return 29;
    if (getname_fn(main_guest_tid, main_thread_name, 0) != EINVAL) return 30;
    if (setname_fn(UINT32_MAX, "missing") != ESRCH) return 31;
    if (getname_fn(UINT32_MAX, main_thread_name,
                   sizeof(main_thread_name)) != ESRCH) return 32;

    uint32_t named_tid = 0;
    if (create_fn(&named_tid, NULL, named_worker, NULL) != 0 || !named_tid)
        return 33;
    while (!atomic_load(&name_ready)) sched_yield();
    if (setname_fn(named_tid, "titan-worker") != 0) return 34;
    char named_thread_name[16] = {0};
    if (getname_fn(named_tid, named_thread_name, sizeof(named_thread_name)) != 0 ||
        strcmp(named_thread_name, "titan-worker") != 0) return 35;
    if (getname_fn(named_tid, named_thread_name, 4) != ERANGE) return 36;
    atomic_store(&name_release, 1);
    void *named_result = NULL;
    if (join_fn(named_tid, &named_result) != 0 ||
        named_result != (void *)(uintptr_t)0x66) return 37;
    uint32_t ignored=0;if(create_fn(&ignored,(void *)1,worker,NULL)==0)return 4;
    if(key_create_fn(&tls_key,tls_destructor))return 5;
    uint32_t tid=0;if(create_fn(&tid,NULL,worker,NULL)||!tid)return 6;
    if(mlock_fn(guest_mutex))return 19;
    while(!atomic_load(&ready))if(cwait_fn(guest_cond,guest_mutex))return 7;
    if(munlock_fn(guest_mutex))return 8;
    void *result=NULL;if(join_fn(tid,&result)||result!=(void *)(uintptr_t)0x55)return 9;
    if(atomic_load(&destructor_count)!=1)return 10;
    if(once_fn(guest_once,once_callback)||once_fn(guest_once,once_callback)||atomic_load(&once_count)!=1)return 11;

    /* A canceled pthread_once initializer must reset its control word so a
     * later caller can run the initializer instead of waiting forever. */
    atomic_store(&once_cancel_init_started, 0);
    atomic_store(&once_cancel_retry_count, 0);
    uint32_t once_cancel_tid = 0;
    if (create_fn(&once_cancel_tid, NULL, once_cancel_worker, NULL) != 0 ||
        !once_cancel_tid) return 278;
    while (!atomic_load(&once_cancel_init_started)) sched_yield();
    if (cancel_fn(once_cancel_tid) != 0) return 279;
    void *once_cancel_result = NULL;
    if (join_fn(once_cancel_tid, &once_cancel_result) != 0 ||
        once_cancel_result != PTHREAD_CANCELED) return 280;
    if (once_fn(guest_once_cancel, once_cancel_retry_initializer) != 0 ||
        atomic_load(&once_cancel_retry_count) != 1) return 281;

    if(key_delete_fn(tls_key))return 12;
    if(key_create_fn(&tls_delete_key,tls_destructor))return 20;
    if(setspecific_fn(tls_delete_key,(void *)(uintptr_t)0x1234))return 21;
    if(key_delete_fn(tls_delete_key))return 22;
    if(atomic_load(&destructor_count)!=1)return 23;

    /* POSIX TLS destructors may repopulate their key; the host must invoke
     * the destructor again during the same thread-exit sequence. */
    atomic_store(&tls_iteration_dtor_count, 0);
    atomic_store(&tls_iteration_dtor_error, 0);
    if (key_create_fn(&tls_iteration_key, tls_iteration_destructor) != 0)
        return 261;
    uint32_t tls_iteration_tid = 0;
    if (create_fn(&tls_iteration_tid, NULL, tls_iteration_worker, NULL) != 0 ||
        !tls_iteration_tid) return 262;
    void *tls_iteration_result = NULL;
    if (join_fn(tls_iteration_tid, &tls_iteration_result) != 0 ||
        tls_iteration_result != (void *)(uintptr_t)0x1A7E) return 263;
    if (atomic_load(&tls_iteration_dtor_count) != 2 ||
        atomic_load(&tls_iteration_dtor_error) != 0) return 264;
    if (key_delete_fn(tls_iteration_key) != 0) return 265;

    /* Deleting a key while another thread owns a value must suppress its
     * destructor when that thread subsequently exits. */
    atomic_store(&tls_live_delete_ready, 0);
    atomic_store(&tls_live_delete_release, 0);
    int destructor_count_before_delete = atomic_load(&destructor_count);
    if (key_create_fn(&tls_live_delete_key, tls_destructor) != 0)
        return 266;
    uint32_t tls_live_delete_tid = 0;
    if (create_fn(&tls_live_delete_tid, NULL,
            tls_live_delete_worker, NULL) != 0 || !tls_live_delete_tid)
        return 267;
    while (!atomic_load(&tls_live_delete_ready)) sched_yield();
    if (key_delete_fn(tls_live_delete_key) != 0) return 268;
    atomic_store(&tls_live_delete_release, 1);
    void *tls_live_delete_result = NULL;
    if (join_fn(tls_live_delete_tid, &tls_live_delete_result) != 0 ||
        tls_live_delete_result != (void *)(uintptr_t)0x1D)
        return 269;
    if (atomic_load(&destructor_count) != destructor_count_before_delete)
        return 270;

    /* Reusing a deleted TLS slot must advance its generation: an old guest
     * key handle must not read or overwrite the new key occupying that slot. */
    uint32_t stale_tls_key = tls_live_delete_key;
    uint32_t reused_tls_key = 0;
    if (key_create_fn(&reused_tls_key, tls_destructor) != 0)
        return 271;
    if ((stale_tls_key & 0xffu) != (reused_tls_key & 0xffu))
        return 272;
    if (setspecific_fn(reused_tls_key, (void *)(uintptr_t)0x5678) != 0 ||
        getspecific_fn(reused_tls_key) != (void *)(uintptr_t)0x5678)
        return 273;
    if (getspecific_fn(stale_tls_key) != NULL ||
        setspecific_fn(stale_tls_key, (void *)(uintptr_t)0x9999) != EINVAL)
        return 274;
    if (getspecific_fn(reused_tls_key) != (void *)(uintptr_t)0x5678)
        return 275;
    if (key_delete_fn(reused_tls_key) != 0) return 276;

    /* The encoded guest handle has no bits above the 16-bit generation. */
    if (setspecific_fn(reused_tls_key | 0x01000000u,
            (void *)(uintptr_t)0xABCD) != EINVAL)
        return 277;
    if (getspecific_fn(reused_tls_key | 0x01000000u) != NULL)
        return 278;

    unsigned char guest_attr_storage[64] = {0};
    if (attr_init_fn(guest_attr_storage) != 0) return 38;
    if (attr_init_fn(guest_attr_storage) != EBUSY) return 39;
    int guest_detach_state = -1;
    if (attr_getdetachstate_fn(guest_attr_storage, &guest_detach_state) != 0 ||
        guest_detach_state != PTHREAD_CREATE_JOINABLE) return 40;
    if (attr_setdetachstate_fn(guest_attr_storage,
                               PTHREAD_CREATE_DETACHED) != 0) return 41;
    if (attr_getdetachstate_fn(guest_attr_storage, &guest_detach_state) != 0 ||
        guest_detach_state != PTHREAD_CREATE_DETACHED) return 42;
    size_t guest_stack_size = 0, guest_guard_size = 0;
    if (attr_getstacksize_fn(guest_attr_storage, &guest_stack_size) != 0 ||
        guest_stack_size == 0) return 51;
    if (attr_setstacksize_fn(guest_attr_storage, 1024u * 1024u) != 0 ||
        attr_getstacksize_fn(guest_attr_storage, &guest_stack_size) != 0 ||
        guest_stack_size != 1024u * 1024u) return 52;
    if (attr_setstacksize_fn(guest_attr_storage, 0) != EINVAL) return 53;
    if (attr_getstacksize_fn(guest_attr_storage, NULL) != EINVAL) return 54;
    if (attr_setguardsize_fn(guest_attr_storage, 4096) != 0 ||
        attr_getguardsize_fn(guest_attr_storage, &guest_guard_size) != 0 ||
        guest_guard_size != 4096) return 55;
    if (attr_getguardsize_fn(guest_attr_storage, NULL) != EINVAL) return 56;
    int guest_policy = -1;
    if (attr_getschedpolicy_fn(guest_attr_storage, &guest_policy) != 0 ||
        guest_policy != SCHED_OTHER) return 57;
    if (attr_setschedpolicy_fn(guest_attr_storage, SCHED_OTHER) != 0 ||
        attr_setschedpolicy_fn(guest_attr_storage, -1) != EINVAL) return 58;
    struct sched_param guest_sched_param;
    memset(&guest_sched_param, 0, sizeof(guest_sched_param));
    if (attr_getschedparam_fn(guest_attr_storage, &guest_sched_param) != 0 ||
        guest_sched_param.sched_priority != 0) return 59;
    if (attr_setschedparam_fn(guest_attr_storage, &guest_sched_param) != 0)
        return 60;
    guest_sched_param.sched_priority = 1;
    if (attr_setschedparam_fn(guest_attr_storage, &guest_sched_param) != EINVAL)
        return 61;
    int guest_inherit = -1;
    if (attr_getinheritsched_fn(guest_attr_storage, &guest_inherit) != 0 ||
        guest_inherit != PTHREAD_INHERIT_SCHED) return 62;
    if (attr_setinheritsched_fn(guest_attr_storage, PTHREAD_EXPLICIT_SCHED) != 0 ||
        attr_getinheritsched_fn(guest_attr_storage, &guest_inherit) != 0 ||
        guest_inherit != PTHREAD_EXPLICIT_SCHED) return 63;
    if (attr_setinheritsched_fn(guest_attr_storage, PTHREAD_INHERIT_SCHED) != 0 ||
        attr_setinheritsched_fn(guest_attr_storage, -1) != EINVAL) return 64;
    int guest_scope = -1;
    if (attr_getscope_fn(guest_attr_storage, &guest_scope) != 0 ||
        guest_scope != PTHREAD_SCOPE_SYSTEM) return 232;
    if (attr_setscope_fn(guest_attr_storage, PTHREAD_SCOPE_SYSTEM) != 0 ||
        attr_getscope_fn(guest_attr_storage, &guest_scope) != 0 ||
        guest_scope != PTHREAD_SCOPE_SYSTEM) return 233;
    if (attr_setscope_fn(guest_attr_storage, PTHREAD_SCOPE_PROCESS) != ENOTSUP)
        return 234;
    if (attr_setscope_fn(guest_attr_storage, -1) != EINVAL ||
        attr_getscope_fn(guest_attr_storage, NULL) != EINVAL ||
        attr_setscope_fn(NULL, PTHREAD_SCOPE_SYSTEM) != EINVAL) return 235;
    cpu_set_t allowed_cpus, roundtrip_cpus;
    CPU_ZERO(&allowed_cpus);
    CPU_ZERO(&roundtrip_cpus);
    if (sched_getaffinity(0, sizeof(allowed_cpus), &allowed_cpus) != 0 ||
        CPU_COUNT(&allowed_cpus) == 0) return 236;
    if (attr_setaffinity_fn(guest_attr_storage, sizeof(allowed_cpus),
                            &allowed_cpus) != 0) return 237;
    if (attr_getaffinity_fn(guest_attr_storage, sizeof(roundtrip_cpus),
                            &roundtrip_cpus) != 0 ||
        memcmp(&allowed_cpus, &roundtrip_cpus, sizeof(allowed_cpus)) != 0)
        return 238;
    if (attr_setaffinity_fn(guest_attr_storage, 0, &allowed_cpus) != EINVAL ||
        attr_setaffinity_fn(guest_attr_storage, sizeof(allowed_cpus), NULL) != EINVAL ||
        attr_getaffinity_fn(guest_attr_storage, sizeof(roundtrip_cpus), NULL) != EINVAL ||
        attr_getaffinity_fn(guest_attr_storage, 0, &roundtrip_cpus) != EINVAL)
        return 239;

    if (attr_setdetachstate_fn(guest_attr_storage, -1) != EINVAL) return 43;
    if (attr_getdetachstate_fn(guest_attr_storage, NULL) != EINVAL) return 44;
    uint32_t detached_tid = 0;
    if (create_fn(&detached_tid, guest_attr_storage,
                  detached_worker, NULL) != 0 || !detached_tid) return 45;
    while (!atomic_load(&detached_started)) sched_yield();
    if (join_fn(detached_tid, NULL) != EINVAL) return 46;
    if (attr_destroy_fn(guest_attr_storage) != 0) return 47;
    if (attr_destroy_fn(guest_attr_storage) != EINVAL) return 48;
    atomic_store(&detached_release, 1);
    while (!atomic_load(&detached_completed)) sched_yield();

    unsigned char invalid_guest_attr[64] = {0};
    uint32_t invalid_attr_tid = 0;
    if (create_fn(&invalid_attr_tid, invalid_guest_attr,
                  detached_worker, NULL) != EINVAL) return 49;
    if (attr_init_fn(NULL) != EINVAL) return 50;
    unsigned char guest_mutex_attr[64] = {0};
    int mutex_attr_type = -1, mutex_attr_pshared = -1;
    if (mutexattr_init_fn(NULL) != EINVAL) return 85;
    if (mutexattr_init_fn(guest_mutex_attr) != 0 ||
        mutexattr_init_fn(guest_mutex_attr) != EBUSY) return 86;
    if (mutexattr_gettype_fn(guest_mutex_attr, &mutex_attr_type) != 0 ||
        mutex_attr_type != PTHREAD_MUTEX_TIMED_NP) return 87;
    if (mutexattr_getpshared_fn(guest_mutex_attr, &mutex_attr_pshared) != 0 ||
        mutex_attr_pshared != PTHREAD_PROCESS_PRIVATE) return 88;
    if (mutexattr_setpshared_fn(guest_mutex_attr, PTHREAD_PROCESS_SHARED) !=
        ENOTSUP) return 89;
    if (mutexattr_setpshared_fn(guest_mutex_attr, -1) != EINVAL ||
        mutexattr_setpshared_fn(guest_mutex_attr, PTHREAD_PROCESS_PRIVATE) != 0)
        return 90;
    if (mutexattr_settype_fn(guest_mutex_attr, -1) != EINVAL) return 91;
    if (mutexattr_gettype_fn(guest_mutex_attr, NULL) != EINVAL) return 92;

    int mutex_protocol = -1;
    if (mutexattr_getprotocol_fn(guest_mutex_attr, &mutex_protocol) != 0 ||
        mutex_protocol != PTHREAD_PRIO_NONE) return 195;
    if (mutexattr_setprotocol_fn(guest_mutex_attr, PTHREAD_PRIO_NONE) != 0 ||
        mutexattr_getprotocol_fn(guest_mutex_attr, &mutex_protocol) != 0 ||
        mutex_protocol != PTHREAD_PRIO_NONE) return 196;
    if (mutexattr_setprotocol_fn(guest_mutex_attr, -1) != EINVAL ||
        mutexattr_getprotocol_fn(guest_mutex_attr, NULL) != EINVAL) return 197;
    int attr_priority_ceiling = -1;
    if (mutexattr_getprioceiling_fn(guest_mutex_attr,
                                    &attr_priority_ceiling) != 0 ||
        attr_priority_ceiling < 1) return 198;
    if (mutexattr_setprioceiling_fn(guest_mutex_attr, 5) != 0 ||
        mutexattr_getprioceiling_fn(guest_mutex_attr,
                                    &attr_priority_ceiling) != 0 ||
        attr_priority_ceiling != 5) return 199;
    if (mutexattr_setprioceiling_fn(guest_mutex_attr, -1) != EINVAL ||
        mutexattr_getprioceiling_fn(guest_mutex_attr, NULL) != EINVAL)
        return 200;
    if (minit_fn(guest_prio_mutex, guest_mutex_attr) != 0) return 201;
    int live_mutex_ceiling = -1, old_mutex_ceiling = -1;
    /* A PTHREAD_PRIO_NONE mutex has no active ceiling protocol. The host
     * implementation reports EINVAL for these live-mutex operations. */
    if (mutex_getprioceiling_fn(guest_prio_mutex,
                                &live_mutex_ceiling) != EINVAL ||
        mutex_setprioceiling_fn(guest_prio_mutex, 5,
                                &old_mutex_ceiling) != EINVAL) return 202;
    if (mutex_getprioceiling_fn(guest_prio_mutex, NULL) != EINVAL ||
        mutex_setprioceiling_fn(guest_prio_mutex, 5, NULL) != EINVAL ||
        mutex_getprioceiling_fn(NULL, &live_mutex_ceiling) != EINVAL)
        return 203;
    if (mdestroy_fn(guest_prio_mutex) != 0) return 204;

    if (mutexattr_settype_fn(guest_mutex_attr, PTHREAD_MUTEX_RECURSIVE_NP) != 0 ||
        minit_fn(guest_recursive_mutex, guest_mutex_attr) != 0) return 93;
    if (mlock_fn(guest_recursive_mutex) != 0 ||
        mlock_fn(guest_recursive_mutex) != 0) return 94;
    if (munlock_fn(guest_recursive_mutex) != 0 ||
        munlock_fn(guest_recursive_mutex) != 0) return 95;
    if (mdestroy_fn(guest_recursive_mutex) != 0) return 96;

    if (mutexattr_settype_fn(guest_mutex_attr, PTHREAD_MUTEX_ERRORCHECK_NP) != 0 ||
        minit_fn(guest_errorcheck_mutex, guest_mutex_attr) != 0) return 97;
    if (mlock_fn(guest_errorcheck_mutex) != 0) return 98;
    if (mlock_fn(guest_errorcheck_mutex) != EDEADLK) return 99;
    if (munlock_fn(guest_errorcheck_mutex) != 0 ||
        mdestroy_fn(guest_errorcheck_mutex) != 0) return 100;
    if (minit_fn(guest_errorcheck_mutex, guest_mutex_attr) != 0) return 101;
    if (minit_fn(guest_invalid_attr_mutex, (const void *)0x1234) != EINVAL)
        return 102;
    if (mdestroy_fn(guest_errorcheck_mutex) != 0) return 103;
    int robust_state = -1;
    if (mutexattr_getrobust_fn(guest_mutex_attr, &robust_state) != 0 ||
        robust_state != PTHREAD_MUTEX_STALLED) return 157;
    if (mutexattr_setrobust_fn(guest_mutex_attr, PTHREAD_MUTEX_ROBUST) != 0 ||
        mutexattr_getrobust_fn(guest_mutex_attr, &robust_state) != 0 ||
        robust_state != PTHREAD_MUTEX_ROBUST) return 158;
    if (mutexattr_setrobust_fn(guest_mutex_attr, -1) != EINVAL ||
        mutexattr_getrobust_fn(guest_mutex_attr, NULL) != EINVAL) return 159;
    if (minit_fn(guest_robust_mutex, guest_mutex_attr) != 0) return 160;
    if (getenv("TITAN_QEMU_SKIP_ROBUST_OWNERDEAD") != NULL) {
        /* qemu-user returns ETIMEDOUT rather than the Linux robust-futex
         * EOWNERDEAD transition when a guest pthread exits owning the mutex.
         * Native host validation below keeps the complete recovery test. */
        fprintf(stderr, "robust owner-death recovery: SKIP under qemu-user (emulator limitation)\\n");
    } else {
        uint32_t robust_tid = 0;
        if (create_fn(&robust_tid, NULL, robust_owner_worker, NULL) != 0 ||
            !robust_tid) return 161;
        void *robust_worker_result = NULL;
        if (join_fn(robust_tid, &robust_worker_result) != 0 ||
            robust_worker_result != (void *)(uintptr_t)0xBB) return 162;
        struct timespec robust_deadline;
        if (clock_gettime(CLOCK_REALTIME, &robust_deadline) != 0) return 163;
        robust_deadline.tv_sec += 3;
        int robust_lock_result = mtimedlock_fn(guest_robust_mutex, &robust_deadline);
        if (robust_lock_result != EOWNERDEAD) {
            fprintf(stderr, "robust mutex recovery returned %d, expected EOWNERDEAD=%d\\n",
                    robust_lock_result, EOWNERDEAD);
            return 169;
        }
        if (mutex_consistent_fn(guest_robust_mutex) != 0) return 164;
        if (munlock_fn(guest_robust_mutex) != 0) return 165;
        if (mlock_fn(guest_robust_mutex) != 0 ||
            munlock_fn(guest_robust_mutex) != 0) return 166;
    }
    if (mdestroy_fn(guest_robust_mutex) != 0) return 167;
    if (mutex_consistent_fn(guest_mutex) != EINVAL ||
        mutex_consistent_fn(NULL) != EINVAL) return 168;

    if (mutexattr_destroy_fn(guest_mutex_attr) != 0 ||
        mutexattr_destroy_fn(guest_mutex_attr) != EINVAL) return 104;

    if (spin_init_fn(NULL, PTHREAD_PROCESS_PRIVATE) != EINVAL) return 131;
    if (spin_init_fn(guest_spinlock, PTHREAD_PROCESS_SHARED) != ENOTSUP)
        return 132;
    if (spin_init_fn(guest_spinlock, -1) != EINVAL) return 133;
    if (spin_init_fn(guest_spinlock, PTHREAD_PROCESS_PRIVATE) != 0 ||
        spin_init_fn(guest_spinlock, PTHREAD_PROCESS_PRIVATE) != EBUSY)
        return 134;
    if (spin_lock_fn(guest_spinlock) != 0 ||
        spin_trylock_fn(guest_spinlock) != EBUSY) return 135;
    if (spin_unlock_fn(guest_spinlock) != 0) return 136;
    uint32_t spin_tid = 0;
    if (create_fn(&spin_tid, NULL, spinlock_worker, NULL) != 0 || !spin_tid)
        return 137;
    void *spin_result = NULL;
    if (join_fn(spin_tid, &spin_result) != 0 ||
        spin_result != (void *)(uintptr_t)0x99 ||
        !atomic_load(&spin_worker_acquired)) return 138;
    if (spin_trylock_fn(guest_spinlock) != 0 ||
        spin_unlock_fn(guest_spinlock) != 0) return 139;
    if (spin_destroy_fn(guest_spinlock) != 0 ||
        spin_destroy_fn(guest_spinlock) != EINVAL) return 140;
    if (spin_lock_fn(NULL) != EINVAL ||
        spin_trylock_fn(NULL) != EINVAL ||
        spin_unlock_fn(NULL) != EINVAL ||
        spin_destroy_fn(NULL) != EINVAL) return 141;

    unsigned char guest_barrier_attr[64] = {0};
    int barrier_pshared = -1;
    if (barrierattr_init_fn(NULL) != EINVAL) return 142;
    if (barrierattr_init_fn(guest_barrier_attr) != 0 ||
        barrierattr_init_fn(guest_barrier_attr) != EBUSY) return 143;
    if (barrierattr_getpshared_fn(guest_barrier_attr, &barrier_pshared) != 0 ||
        barrier_pshared != PTHREAD_PROCESS_PRIVATE) return 144;
    if (barrierattr_setpshared_fn(guest_barrier_attr,
                                  PTHREAD_PROCESS_SHARED) != ENOTSUP)
        return 145;
    if (barrierattr_setpshared_fn(guest_barrier_attr, -1) != EINVAL ||
        barrierattr_setpshared_fn(guest_barrier_attr,
                                  PTHREAD_PROCESS_PRIVATE) != 0)
        return 146;
    if (barrierattr_getpshared_fn(guest_barrier_attr, NULL) != EINVAL)
        return 147;
    if (barrier_init_fn(NULL, guest_barrier_attr, 2) != EINVAL ||
        barrier_init_fn(guest_barrier, guest_barrier_attr, 0) != EINVAL)
        return 148;
    if (barrier_init_fn(guest_barrier, (const void *)0x1234, 2) != EINVAL)
        return 149;
    if (barrier_init_fn(guest_barrier, guest_barrier_attr, 2) != 0 ||
        barrier_init_fn(guest_barrier, guest_barrier_attr, 2) != EBUSY)
        return 150;
    uint32_t barrier_tid = 0;
    if (create_fn(&barrier_tid, NULL, barrier_worker, NULL) != 0 ||
        !barrier_tid) return 151;
    int barrier_main_result = barrier_wait_fn(guest_barrier);
    if (barrier_main_result != 0 &&
        barrier_main_result != PTHREAD_BARRIER_SERIAL_THREAD) return 152;
    void *barrier_worker_result = NULL;
    if (join_fn(barrier_tid, &barrier_worker_result) != 0 ||
        barrier_worker_result != (void *)(uintptr_t)0xAA ||
        !atomic_load(&barrier_worker_passed)) return 153;
    if (barrier_destroy_fn(guest_barrier) != 0 ||
        barrier_destroy_fn(guest_barrier) != EINVAL) return 154;
    if (barrier_wait_fn(guest_barrier) != EINVAL ||
        barrier_wait_fn(NULL) != EINVAL ||
        barrier_destroy_fn(NULL) != EINVAL) return 155;
    if (barrierattr_destroy_fn(guest_barrier_attr) != 0 ||
        barrierattr_destroy_fn(guest_barrier_attr) != EINVAL) return 156;

    if (sem_init_fn(NULL, 0, 0) != EINVAL) return 180;
    if (sem_init_fn(guest_semaphore, 1, 0) != ENOTSUP) return 181;
    if (sem_init_fn(guest_semaphore, 0, 0) != 0 ||
        sem_init_fn(guest_semaphore, 0, 0) != EBUSY) return 182;
    int sem_value = -1;
    if (sem_getvalue_fn(guest_semaphore, &sem_value) != 0 || sem_value != 0)
        return 183;
    errno = 0;
    if (sem_trywait_fn(guest_semaphore) != -1 || errno != EAGAIN) return 184;
    struct timespec sem_deadline;
    if (clock_gettime(CLOCK_REALTIME, &sem_deadline) != 0) return 185;
    sem_deadline.tv_nsec += 20000000L;
    if (sem_deadline.tv_nsec >= 1000000000L) {
        sem_deadline.tv_sec++;
        sem_deadline.tv_nsec -= 1000000000L;
    }
    errno = 0;
    if (sem_timedwait_fn(guest_semaphore, &sem_deadline) != -1 ||
        errno != ETIMEDOUT) return 186;
    if (sem_post_fn(guest_semaphore) != 0 ||
        sem_getvalue_fn(guest_semaphore, &sem_value) != 0 ||
        sem_value != 1) return 187;
    if (sem_wait_fn(guest_semaphore) != 0 ||
        sem_getvalue_fn(guest_semaphore, &sem_value) != 0 ||
        sem_value != 0) return 188;
    uint32_t sem_tid = 0;
    if (create_fn(&sem_tid, NULL, semaphore_worker, NULL) != 0 || !sem_tid)
        return 189;
    while (!atomic_load(&sem_worker_ready)) sched_yield();
    if (sem_post_fn(guest_semaphore) != 0) return 190;
    void *sem_worker_result = NULL;
    if (join_fn(sem_tid, &sem_worker_result) != 0 ||
        sem_worker_result != (void *)(uintptr_t)0xCC ||
        !atomic_load(&sem_worker_passed)) return 191;

    /* sem_wait is a cancellation point: canceling a blocked waiter must not
     * consume a semaphore token or return normally from the guest wrapper. */
    atomic_store(&sem_cancel_worker_ready, 0);
    uint32_t sem_cancel_tid = 0;
    if (create_fn(&sem_cancel_tid, NULL, semaphore_cancel_worker, NULL) != 0 ||
        !sem_cancel_tid) return 282;
    while (!atomic_load(&sem_cancel_worker_ready)) sched_yield();
    struct timespec sem_cancel_pause = { .tv_sec = 0, .tv_nsec = 20000000L };
    nanosleep(&sem_cancel_pause, NULL);
    if (cancel_fn(sem_cancel_tid) != 0) return 283;
    void *sem_cancel_result = NULL;
    if (join_fn(sem_cancel_tid, &sem_cancel_result) != 0 ||
        sem_cancel_result != PTHREAD_CANCELED) return 284;
    if (sem_post_fn(guest_semaphore) != 0 ||
        sem_trywait_fn(guest_semaphore) != 0 ||
        sem_getvalue_fn(guest_semaphore, &sem_value) != 0 ||
        sem_value != 0) return 285;

    /* sem_timedwait is also a cancellation point. A canceled timed waiter
     * must not consume a token posted after it has been joined. */
    atomic_store(&sem_timed_cancel_worker_ready, 0);
    uint32_t sem_timed_cancel_tid = 0;
    if (create_fn(&sem_timed_cancel_tid, NULL,
            semaphore_timed_cancel_worker, NULL) != 0 ||
        !sem_timed_cancel_tid) return 286;
    while (!atomic_load(&sem_timed_cancel_worker_ready)) sched_yield();
    nanosleep(&sem_cancel_pause, NULL);
    if (cancel_fn(sem_timed_cancel_tid) != 0) return 287;
    void *sem_timed_cancel_result = NULL;
    if (join_fn(sem_timed_cancel_tid, &sem_timed_cancel_result) != 0 ||
        sem_timed_cancel_result != PTHREAD_CANCELED) return 288;
    if (sem_post_fn(guest_semaphore) != 0 ||
        sem_trywait_fn(guest_semaphore) != 0 ||
        sem_getvalue_fn(guest_semaphore, &sem_value) != 0 ||
        sem_value != 0) return 289;

    if (sem_getvalue_fn(NULL, &sem_value) != -1 || errno != EINVAL ||
        sem_getvalue_fn(guest_semaphore, NULL) != -1 || errno != EFAULT)
        return 192;
    if (sem_destroy_fn(guest_semaphore) != 0 ||
        sem_destroy_fn(guest_semaphore) != EINVAL) return 193;
    if (sem_wait_fn(guest_semaphore) != -1 || errno != EINVAL ||
        sem_post_fn(NULL) != -1 || errno != EINVAL) return 194;

    if (rwlockattr_init_fn(NULL) != EINVAL) return 222;
    if (rwlockattr_init_fn(guest_rwlock_attr) != 0 ||
        rwlockattr_init_fn(guest_rwlock_attr) != EBUSY) return 223;
    int rwlock_pshared = -1;
    if (rwlockattr_getpshared_fn(guest_rwlock_attr, &rwlock_pshared) != 0 ||
        rwlock_pshared != PTHREAD_PROCESS_PRIVATE) return 224;
    if (rwlockattr_setpshared_fn(guest_rwlock_attr,
                                 PTHREAD_PROCESS_SHARED) != ENOTSUP)
        return 225;
    if (rwlockattr_setpshared_fn(guest_rwlock_attr, -1) != EINVAL ||
        rwlockattr_setpshared_fn(guest_rwlock_attr,
                                 PTHREAD_PROCESS_PRIVATE) != 0 ||
        rwlockattr_getpshared_fn(guest_rwlock_attr, NULL) != EINVAL)
        return 226;
    if (rwlock_init_fn(NULL, guest_rwlock_attr) != EINVAL) return 227;
    if (rwlock_init_fn(guest_rwlock, guest_mutex) != EINVAL) return 228;
    if (rwlock_init_fn(guest_rwlock, guest_rwlock_attr) != 0 ||
        rwlock_init_fn(guest_rwlock, guest_rwlock_attr) != EBUSY) return 229;
    if (rwlock_rdlock_fn(guest_rwlock) != 0) return 69;
    if (rwlock_trywrlock_fn(guest_rwlock) != EBUSY) return 70;

    /* A writer must wait without holding the global registry lock, so the
     * current reader can enter the guest unlock wrapper and release it. */
    uint32_t rwlock_writer_tid = 0;
    if (create_fn(&rwlock_writer_tid, NULL, rwlock_writer_worker, NULL) != 0 ||
        !rwlock_writer_tid) return 71;
    sched_yield();
    if (rwlock_unlock_fn(guest_rwlock) != 0) return 72;
    void *rwlock_writer_result = NULL;
    if (join_fn(rwlock_writer_tid, &rwlock_writer_result) != 0 ||
        rwlock_writer_result != (void *)(uintptr_t)0x88 ||
        !atomic_load(&rwlock_writer_acquired)) return 73;

    if (rwlock_wrlock_fn(guest_rwlock) != 0) return 74;
    if (rwlock_tryrdlock_fn(guest_rwlock) != EBUSY ||
        rwlock_trywrlock_fn(guest_rwlock) != EBUSY) return 75;
    if (rwlock_unlock_fn(guest_rwlock) != 0) return 76;
    struct timespec rwlock_deadline;
    if (clock_gettime(CLOCK_REALTIME, &rwlock_deadline) != 0) return 77;
    rwlock_deadline.tv_sec += 1;
    if (rwlock_timedrdlock_fn(guest_rwlock, &rwlock_deadline) != 0) return 78;
    if (rwlock_unlock_fn(guest_rwlock) != 0) return 79;
    if (rwlock_timedwrlock_fn(guest_rwlock, &rwlock_deadline) != 0) return 80;
    if (rwlock_unlock_fn(guest_rwlock) != 0) return 81;
    if (rwlock_timedrdlock_fn(guest_rwlock, NULL) != EINVAL ||
        rwlock_timedwrlock_fn(guest_rwlock, NULL) != EINVAL) return 82;
    if (rwlock_destroy_fn(guest_rwlock) != 0 ||
        rwlock_destroy_fn(guest_rwlock) != EINVAL) return 83;
    if (rwlockattr_destroy_fn(guest_rwlock_attr) != 0 ||
        rwlockattr_destroy_fn(guest_rwlock_attr) != EINVAL) return 230;
    if (rwlock_rdlock_fn(NULL) != EINVAL ||
        rwlock_wrlock_fn(NULL) != EINVAL ||
        rwlock_unlock_fn(NULL) != EINVAL) return 84;

    if(mdestroy_fn(guest_mutex))return 17;
    if(cdestroy_fn(guest_cond))return 18;
    titan_guest_pthread_reset();
    if (atomic_load(&cxa_main_dtor_count) != 1) return 252;
    puts("Titan Bionic pthread/TLS guest-PCS test: PASS");
    return 0;
}
