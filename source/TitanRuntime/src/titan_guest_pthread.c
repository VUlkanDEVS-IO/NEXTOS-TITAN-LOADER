#define _GNU_SOURCE
#include "titan_guest_pthread.h"
#include "titan_abi_bridge.h"
#include "titan_guest_tls.h"

#include <errno.h>
#include <pthread.h>
#include <signal.h>
#include <sched.h>
#include <semaphore.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <stdatomic.h>
#include <time.h>

#define GUEST_MUTEX_MAX 64
#define GUEST_MUTEX_ATTR_MAX 32
#define GUEST_COND_MAX 64
#define GUEST_COND_ATTR_MAX 32
#define GUEST_ONCE_MAX 64
#define GUEST_THREAD_MAX 32
#define GUEST_TLS_MAX 64
#define GUEST_ATTR_MAX 32
#define GUEST_RWLOCK_MAX 32
#define GUEST_RWLOCK_ATTR_MAX 32
#define GUEST_SPINLOCK_MAX 32
#define GUEST_BARRIER_MAX 16
#define GUEST_BARRIER_ATTR_MAX 16
#define GUEST_SEM_MAX 32
#define GUEST_CXA_GUARD_MAX 128

typedef struct { const void *guest; pthread_mutex_t host; int used; } MutexEntry;
typedef struct { const void *guest; pthread_mutexattr_t host; int used; } MutexAttrEntry;
typedef struct { const void *guest; pthread_cond_t host; int used; } CondEntry;
typedef struct { const void *guest; pthread_condattr_t host; int used; } CondAttrEntry;
typedef struct { const void *guest; pthread_mutex_t lock; pthread_cond_t changed; int state; int used; } OnceEntry;
typedef struct { uint32_t id; pthread_t host; int used; int detached; int finished; } ThreadEntry;
typedef struct { const void *guest; pthread_attr_t host; int used; } AttrEntry;
typedef struct { const void *guest; pthread_rwlock_t host; int used; } RwlockEntry;
typedef struct { const void *guest; pthread_rwlockattr_t host; int used; } RwlockAttrEntry;
typedef struct { const void *guest; pthread_spinlock_t host; int used; } SpinlockEntry;
typedef struct { const void *guest; pthread_barrier_t host; int used; } BarrierEntry;
typedef struct { const void *guest; pthread_barrierattr_t host; int used; } BarrierAttrEntry;
typedef struct { const void *guest; sem_t host; int used; } SemEntry;
typedef void (TITAN_GUEST_ABI *GuestTlsDestructor)(void *);
typedef struct { pthread_key_t host; GuestTlsDestructor destructor; uint16_t generation; int used; } TlsEntry;
typedef struct TlsValue { GuestTlsDestructor fn; void *value; uint32_t key; struct TlsValue *next; } TlsValue;
typedef void (TITAN_GUEST_ABI *CxaTlsDestructor)(void *);
typedef struct { const void *guest; pthread_mutex_t lock; pthread_cond_t changed; pthread_t owner; int state; int used; } CxaGuardEntry;
typedef struct CxaExitNode {
    CxaTlsDestructor destructor;
    void *object;
    void *dso_handle;
    struct CxaExitNode *next;
} CxaExitNode;
typedef struct CxaTlsDtorNode {
    CxaTlsDestructor destructor;
    void *object;
    void *dso_handle;
    struct CxaTlsDtorNode *next;
} CxaTlsDtorNode;
typedef struct { void *(TITAN_GUEST_ABI *start)(void *); void *argument; uint32_t id; } StartContext;

static MutexEntry g_mutexes[GUEST_MUTEX_MAX];
static MutexAttrEntry g_mutex_attrs[GUEST_MUTEX_ATTR_MAX];
static CondEntry g_conds[GUEST_COND_MAX];
static CondAttrEntry g_cond_attrs[GUEST_COND_ATTR_MAX];
static OnceEntry g_onces[GUEST_ONCE_MAX];
static ThreadEntry g_threads[GUEST_THREAD_MAX];
static AttrEntry g_attrs[GUEST_ATTR_MAX];
static RwlockEntry g_rwlocks[GUEST_RWLOCK_MAX];
static RwlockAttrEntry g_rwlock_attrs[GUEST_RWLOCK_ATTR_MAX];
static SpinlockEntry g_spinlocks[GUEST_SPINLOCK_MAX];
static BarrierEntry g_barriers[GUEST_BARRIER_MAX];
static BarrierAttrEntry g_barrier_attrs[GUEST_BARRIER_ATTR_MAX];
static SemEntry g_semaphores[GUEST_SEM_MAX];
static CxaGuardEntry g_cxa_guards[GUEST_CXA_GUARD_MAX];
static TlsEntry g_tls[GUEST_TLS_MAX];
static atomic_flag g_registry_lock = ATOMIC_FLAG_INIT;
static uint32_t g_next_thread_id = 1;
static TlsValue *g_tls_values;
static _Thread_local uint32_t g_current_guest_id;
static _Thread_local TitanGuestTlsState g_guest_tls;
#define TITAN_GUEST_TLS_MAGIC 0x544c5339u
static void *g_elf_tls_namespace;
static TitanGuestTlsContextCreate g_elf_tls_create;
static TitanGuestTlsContextDestroy g_elf_tls_destroy;
static TitanGuestTlsAddressResolver g_elf_tls_resolve;
static TitanGuestTlsDtvResolver g_elf_tls_dtv;

static int guest_tls_slot_index(int slot) {
    if (slot < TITAN_BIONIC_TLS_MIN_SLOT || slot > TITAN_BIONIC_TLS_MAX_SLOT)
        return -1;
    return slot - TITAN_BIONIC_TLS_MIN_SLOT;
}

int titan_guest_tls_attach(uint32_t guest_thread_id, uint32_t stack_guard) {
    if (guest_thread_id == 0) { errno = EINVAL; return -1; }
    if (g_guest_tls.initialized == TITAN_GUEST_TLS_MAGIC)
        titan_guest_tls_detach();
    memset(&g_guest_tls, 0, sizeof(g_guest_tls));
    g_guest_tls.guest_thread_id = guest_thread_id;
    g_guest_tls.stack_guard = stack_guard;
    g_guest_tls.errno_value = *__errno_location();
    g_guest_tls.last_host_errno = g_guest_tls.errno_value;
    g_guest_tls.last_guest_errno = g_guest_tls.errno_value;
    g_guest_tls.initialized = TITAN_GUEST_TLS_MAGIC;
    g_guest_tls.slots[guest_tls_slot_index(TITAN_BIONIC_TLS_SLOT_THREAD_ID)] =
        (void *)&g_guest_tls;
    g_guest_tls.slots[guest_tls_slot_index(TITAN_BIONIC_TLS_SLOT_STACK_GUARD)] =
        (void *)(uintptr_t)stack_guard;
    if (g_elf_tls_create) {
        g_guest_tls.elf_tls_context = g_elf_tls_create(g_elf_tls_namespace);
        if (!g_guest_tls.elf_tls_context) {
            memset(&g_guest_tls, 0, sizeof(g_guest_tls));
            errno = ENOMEM;
            return -1;
        }
        if (g_elf_tls_dtv) {
            void *dtv = g_elf_tls_dtv(g_guest_tls.elf_tls_context);
            if (!dtv) {
                if (g_elf_tls_destroy) g_elf_tls_destroy(g_guest_tls.elf_tls_context);
                memset(&g_guest_tls, 0, sizeof(g_guest_tls));
                errno = EINVAL;
                return -1;
            }
            g_guest_tls.slots[guest_tls_slot_index(TITAN_BIONIC_TLS_SLOT_DTV)] = dtv;
        }
    }
    return 0;
}

void titan_guest_tls_detach(void) {
    if (g_guest_tls.elf_tls_context && g_elf_tls_destroy)
        g_elf_tls_destroy(g_guest_tls.elf_tls_context);
    memset(&g_guest_tls, 0, sizeof(g_guest_tls));
}

TitanGuestTlsState *titan_guest_tls_current(void) {
    if (g_guest_tls.initialized != TITAN_GUEST_TLS_MAGIC) {
        uint32_t id = (uint32_t)(uintptr_t)&g_guest_tls;
        if (id == 0) id = 1;
        (void)titan_guest_tls_attach(id, 0);
    }
    return &g_guest_tls;
}

void **titan_guest_tls_thread_pointer(void) {
    return &titan_guest_tls_current()->slots[1];
}

uintptr_t titan_guest_tls_get_slot(int slot) {
    int index = guest_tls_slot_index(slot);
    if (index < 0) { errno = EINVAL; return 0; }
    return (uintptr_t)titan_guest_tls_current()->slots[index];
}

int titan_guest_tls_set_slot(int slot, uintptr_t value) {
    int index = guest_tls_slot_index(slot);
    if (index < 0) { errno = EINVAL; return -1; }
    titan_guest_tls_current()->slots[index] = (void *)value;
    if (slot == TITAN_BIONIC_TLS_SLOT_STACK_GUARD)
        titan_guest_tls_current()->stack_guard = (uint32_t)value;
    return 0;
}

int *titan_guest_tls_errno_location(void) {
    TitanGuestTlsState *state = titan_guest_tls_current();
    int *host_errno = __errno_location();
    if (*host_errno != state->last_host_errno) state->errno_value = *host_errno;
    else if (state->errno_value != state->last_guest_errno) *host_errno = state->errno_value;
    state->last_host_errno = *host_errno;
    state->last_guest_errno = state->errno_value;
    return &state->errno_value;
}

void titan_guest_tls_set_stack_guard(uint32_t stack_guard) {
    TitanGuestTlsState *state = titan_guest_tls_current();
    state->stack_guard = stack_guard;
    state->slots[guest_tls_slot_index(TITAN_BIONIC_TLS_SLOT_STACK_GUARD)] =
        (void *)(uintptr_t)stack_guard;
}

int titan_guest_tls_configure_elf_tls(void *namespace_context,
        TitanGuestTlsContextCreate create_context,
        TitanGuestTlsContextDestroy destroy_context,
        TitanGuestTlsAddressResolver resolve_address,
        TitanGuestTlsDtvResolver resolve_dtv) {
    if (!namespace_context || !create_context || !destroy_context ||
        !resolve_address || !resolve_dtv) return EINVAL;
    if (g_guest_tls.elf_tls_context && g_elf_tls_destroy) {
        g_elf_tls_destroy(g_guest_tls.elf_tls_context);
        g_guest_tls.elf_tls_context = NULL;
        g_guest_tls.slots[guest_tls_slot_index(TITAN_BIONIC_TLS_SLOT_DTV)] = NULL;
    }
    g_elf_tls_namespace = namespace_context;
    g_elf_tls_create = create_context;
    g_elf_tls_destroy = destroy_context;
    g_elf_tls_resolve = resolve_address;
    g_elf_tls_dtv = resolve_dtv;
    if (g_guest_tls.initialized == TITAN_GUEST_TLS_MAGIC &&
        !g_guest_tls.elf_tls_context) {
        if (titan_guest_tls_attach(g_guest_tls.guest_thread_id,
                                   g_guest_tls.stack_guard) != 0) return ENOMEM;
    }
    return 0;
}

void titan_guest_tls_unconfigure_elf_tls(void) {
    titan_guest_tls_detach();
    g_elf_tls_namespace = NULL;
    g_elf_tls_create = NULL;
    g_elf_tls_destroy = NULL;
    g_elf_tls_resolve = NULL;
    g_elf_tls_dtv = NULL;
}

void *titan_guest_tls_get_dynamic_addr(uint32_t module_id, uint32_t offset) {
    TitanGuestTlsState *state = titan_guest_tls_current();
    if (!state->elf_tls_context || !g_elf_tls_resolve) {
        errno = ENOENT;
        return NULL;
    }
    void *address = g_elf_tls_resolve(state->elf_tls_context, module_id, offset);
    if (g_elf_tls_dtv) {
        void *dtv = g_elf_tls_dtv(state->elf_tls_context);
        if (!dtv) { errno = EINVAL; return NULL; }
        state->slots[guest_tls_slot_index(TITAN_BIONIC_TLS_SLOT_DTV)] = dtv;
    }
    if (!address) errno = EINVAL;
    return address;
}

static _Thread_local CxaTlsDtorNode *g_cxa_tls_dtors;
static _Thread_local size_t g_cxa_tls_dtor_count;
static CxaExitNode *g_cxa_exit_dtors;

/* Forward declarations for wrappers whose helpers are defined below. */
static AttrEntry *attr_entry(const void *guest, int create);
static int guest_host_thread(uint32_t guest_id, pthread_t *host_thread);

static void registry_lock(void) {
    while (atomic_flag_test_and_set_explicit(&g_registry_lock, memory_order_acquire)) {}
}
static void registry_unlock(void) {
    atomic_flag_clear_explicit(&g_registry_lock, memory_order_release);
}

static MutexEntry *mutex_entry_with_attr(const void *guest, int create,
        const pthread_mutexattr_t *attribute) {
    MutexEntry *free_entry = NULL;
    for (size_t i=0;i<GUEST_MUTEX_MAX;i++) {
        if (g_mutexes[i].used && g_mutexes[i].guest==guest) return &g_mutexes[i];
        if (!g_mutexes[i].used && !free_entry) free_entry=&g_mutexes[i];
    }
    if (!create || !free_entry) return NULL;
    if (pthread_mutex_init(&free_entry->host, attribute) != 0) return NULL;
    free_entry->guest=guest; free_entry->used=1;
    return free_entry;
}
static MutexEntry *mutex_entry(const void *guest, int create) {
    return mutex_entry_with_attr(guest, create, NULL);
}
static MutexAttrEntry *mutex_attr_entry(const void *guest, int create) {
    MutexAttrEntry *free_entry = NULL;
    for (size_t i = 0; i < GUEST_MUTEX_ATTR_MAX; ++i) {
        if (g_mutex_attrs[i].used && g_mutex_attrs[i].guest == guest)
            return &g_mutex_attrs[i];
        if (!g_mutex_attrs[i].used && !free_entry)
            free_entry = &g_mutex_attrs[i];
    }
    if (!create || !free_entry) return NULL;
    if (pthread_mutexattr_init(&free_entry->host) != 0) return NULL;
    free_entry->guest = guest;
    free_entry->used = 1;
    return free_entry;
}
static int TITAN_GUEST_ABI guest_pthread_getattr_np(uint32_t guest_id,
        void *guest_attribute) {
    pthread_t host_thread;
    if (!guest_attribute) return EINVAL;
    int rc = guest_host_thread(guest_id, &host_thread);
    if (rc != 0) return rc;

    registry_lock();
    AttrEntry *entry = attr_entry(guest_attribute, 1);
    pthread_attr_t *host_attribute = entry ? &entry->host : NULL;
    registry_unlock();
    if (!host_attribute) return EAGAIN;

    /* pthread_getattr_np initializes the output attr object. Our table entry
     * already owns an initialized host attr, so destroy it before reuse. */
    rc = pthread_attr_destroy(host_attribute);
    if (rc != 0) return rc;
    rc = pthread_getattr_np(host_thread, host_attribute);
    if (rc != 0) {
        (void)pthread_attr_init(host_attribute);
        return rc;
    }
    return 0;
}

static int TITAN_GUEST_ABI guest_mutexattr_init(void *object) {
    if (!object) return EINVAL;
    registry_lock();
    if (mutex_attr_entry(object, 0)) {
        registry_unlock();
        return EBUSY;
    }
    MutexAttrEntry *entry = mutex_attr_entry(object, 1);
    registry_unlock();
    return entry ? 0 : EAGAIN;
}
static int TITAN_GUEST_ABI guest_mutexattr_destroy(void *object) {
    if (!object) return EINVAL;
    registry_lock();
    MutexAttrEntry *entry = mutex_attr_entry(object, 0);
    if (!entry) {
        registry_unlock();
        return EINVAL;
    }
    int result = pthread_mutexattr_destroy(&entry->host);
    if (result == 0) {
        entry->used = 0;
        entry->guest = NULL;
    }
    registry_unlock();
    return result;
}
static int TITAN_GUEST_ABI guest_mutexattr_settype(void *object, int type) {
    if (!object) return EINVAL;
    registry_lock();
    MutexAttrEntry *entry = mutex_attr_entry(object, 0);
    int result = entry ? pthread_mutexattr_settype(&entry->host, type) : EINVAL;
    registry_unlock();
    return result;
}
static int TITAN_GUEST_ABI guest_mutexattr_gettype(const void *object, int *type) {
    if (!object || !type) return EINVAL;
    registry_lock();
    MutexAttrEntry *entry = mutex_attr_entry(object, 0);
    int result = entry ? pthread_mutexattr_gettype(&entry->host, type) : EINVAL;
    registry_unlock();
    return result;
}

static int TITAN_GUEST_ABI guest_mutexattr_setprotocol(void *object,
        int protocol) {
    if (!object) return EINVAL;
    registry_lock();
    MutexAttrEntry *entry = mutex_attr_entry(object, 0);
    int result = entry ? pthread_mutexattr_setprotocol(&entry->host, protocol) : EINVAL;
    registry_unlock();
    return result;
}
static int TITAN_GUEST_ABI guest_mutexattr_getprotocol(const void *object,
        int *protocol) {
    if (!object || !protocol) return EINVAL;
    registry_lock();
    MutexAttrEntry *entry = mutex_attr_entry(object, 0);
    int result = entry ? pthread_mutexattr_getprotocol(&entry->host, protocol) : EINVAL;
    registry_unlock();
    return result;
}
static int TITAN_GUEST_ABI guest_mutexattr_setprioceiling(void *object,
        int ceiling) {
    if (!object) return EINVAL;
    registry_lock();
    MutexAttrEntry *entry = mutex_attr_entry(object, 0);
    int result = entry ? pthread_mutexattr_setprioceiling(&entry->host, ceiling) : EINVAL;
    registry_unlock();
    return result;
}
static int TITAN_GUEST_ABI guest_mutexattr_getprioceiling(const void *object,
        int *ceiling) {
    if (!object || !ceiling) return EINVAL;
    registry_lock();
    MutexAttrEntry *entry = mutex_attr_entry(object, 0);
    int result = entry ? pthread_mutexattr_getprioceiling(&entry->host, ceiling) : EINVAL;
    registry_unlock();
    return result;
}

static int TITAN_GUEST_ABI guest_mutexattr_setrobust(void *object, int robust) {
    if (!object) return EINVAL;
    registry_lock();
    MutexAttrEntry *entry = mutex_attr_entry(object, 0);
    int result = entry ? pthread_mutexattr_setrobust(&entry->host, robust) : EINVAL;
    registry_unlock();
    return result;
}
static int TITAN_GUEST_ABI guest_mutexattr_getrobust(const void *object,
        int *robust) {
    if (!object || !robust) return EINVAL;
    registry_lock();
    MutexAttrEntry *entry = mutex_attr_entry(object, 0);
    int result = entry ? pthread_mutexattr_getrobust(&entry->host, robust) : EINVAL;
    registry_unlock();
    return result;
}
static int TITAN_GUEST_ABI guest_mutexattr_setpshared(void *object, int process_shared) {
    if (!object) return EINVAL;
    if (process_shared == PTHREAD_PROCESS_SHARED) return ENOTSUP;
    if (process_shared != PTHREAD_PROCESS_PRIVATE) return EINVAL;
    registry_lock();
    MutexAttrEntry *entry = mutex_attr_entry(object, 0);
    int result = entry ? pthread_mutexattr_setpshared(&entry->host, process_shared) : EINVAL;
    registry_unlock();
    return result;
}
static int TITAN_GUEST_ABI guest_mutexattr_getpshared(const void *object,
                                                       int *process_shared) {
    if (!object || !process_shared) return EINVAL;
    registry_lock();
    MutexAttrEntry *entry = mutex_attr_entry(object, 0);
    int result = entry ? pthread_mutexattr_getpshared(&entry->host, process_shared) : EINVAL;
    registry_unlock();
    return result;
}

static CondEntry *cond_entry_with_attr(const void *guest, int create,
        const pthread_condattr_t *attribute) {
    CondEntry *free_entry = NULL;
    for (size_t i=0;i<GUEST_COND_MAX;i++) {
        if (g_conds[i].used && g_conds[i].guest==guest) return &g_conds[i];
        if (!g_conds[i].used && !free_entry) free_entry=&g_conds[i];
    }
    if (!create || !free_entry) return NULL;
    if (pthread_cond_init(&free_entry->host, attribute) != 0) return NULL;
    free_entry->guest=guest; free_entry->used=1;
    return free_entry;
}
static CondEntry *cond_entry(const void *guest, int create) {
    return cond_entry_with_attr(guest, create, NULL);
}
static CondAttrEntry *cond_attr_entry(const void *guest, int create) {
    CondAttrEntry *free_entry = NULL;
    for (size_t i = 0; i < GUEST_COND_ATTR_MAX; ++i) {
        if (g_cond_attrs[i].used && g_cond_attrs[i].guest == guest)
            return &g_cond_attrs[i];
        if (!g_cond_attrs[i].used && !free_entry)
            free_entry = &g_cond_attrs[i];
    }
    if (!create || !free_entry) return NULL;
    if (pthread_condattr_init(&free_entry->host) != 0) return NULL;
    free_entry->guest = guest;
    free_entry->used = 1;
    return free_entry;
}
static SemEntry *sem_entry(const void *guest, int create,
        unsigned int initial_value) {
    SemEntry *free_entry = NULL;
    for (size_t i = 0; i < GUEST_SEM_MAX; ++i) {
        if (g_semaphores[i].used && g_semaphores[i].guest == guest)
            return &g_semaphores[i];
        if (!g_semaphores[i].used && !free_entry)
            free_entry = &g_semaphores[i];
    }
    if (!create) return NULL;
    if (!free_entry) { errno = ENOSPC; return NULL; }
    if (sem_init(&free_entry->host, 0, initial_value) != 0) return NULL;
    free_entry->guest = guest;
    free_entry->used = 1;
    return free_entry;
}
static sem_t *sem_host_ptr(const void *object) {
    sem_t *host_semaphore = NULL;
    registry_lock();
    SemEntry *entry = sem_entry(object, 0, 0);
    if (entry) host_semaphore = &entry->host;
    registry_unlock();
    return host_semaphore;
}

static BarrierEntry *barrier_entry_with_attr(const void *guest, int create,
        const pthread_barrierattr_t *attribute, unsigned count) {
    BarrierEntry *free_entry = NULL;
    for (size_t i = 0; i < GUEST_BARRIER_MAX; ++i) {
        if (g_barriers[i].used && g_barriers[i].guest == guest)
            return &g_barriers[i];
        if (!g_barriers[i].used && !free_entry)
            free_entry = &g_barriers[i];
    }
    if (!create || !free_entry) return NULL;
    if (pthread_barrier_init(&free_entry->host, attribute, count) != 0)
        return NULL;
    free_entry->guest = guest;
    free_entry->used = 1;
    return free_entry;
}
static BarrierAttrEntry *barrier_attr_entry(const void *guest, int create) {
    BarrierAttrEntry *free_entry = NULL;
    for (size_t i = 0; i < GUEST_BARRIER_ATTR_MAX; ++i) {
        if (g_barrier_attrs[i].used && g_barrier_attrs[i].guest == guest)
            return &g_barrier_attrs[i];
        if (!g_barrier_attrs[i].used && !free_entry)
            free_entry = &g_barrier_attrs[i];
    }
    if (!create || !free_entry) return NULL;
    if (pthread_barrierattr_init(&free_entry->host) != 0) return NULL;
    free_entry->guest = guest;
    free_entry->used = 1;
    return free_entry;
}
static pthread_barrier_t *barrier_host_ptr(const void *object) {
    pthread_barrier_t *host_barrier = NULL;
    registry_lock();
    BarrierEntry *entry = barrier_entry_with_attr(object, 0, NULL, 0);
    if (entry) host_barrier = &entry->host;
    registry_unlock();
    return host_barrier;
}

static SpinlockEntry *spinlock_entry(const void *guest, int create,
        int process_shared) {
    SpinlockEntry *free_entry = NULL;
    for (size_t i = 0; i < GUEST_SPINLOCK_MAX; ++i) {
        if (g_spinlocks[i].used && g_spinlocks[i].guest == guest)
            return &g_spinlocks[i];
        if (!g_spinlocks[i].used && !free_entry)
            free_entry = &g_spinlocks[i];
    }
    if (!create || !free_entry) return NULL;
    if (pthread_spin_init(&free_entry->host, process_shared) != 0) return NULL;
    free_entry->guest = guest;
    free_entry->used = 1;
    return free_entry;
}

/* Spin waits must not retain the global registry lock. */
static pthread_spinlock_t *spinlock_host_ptr(const void *object) {
    pthread_spinlock_t *host_lock = NULL;
    registry_lock();
    SpinlockEntry *entry = spinlock_entry(object, 0, PTHREAD_PROCESS_PRIVATE);
    if (entry) host_lock = &entry->host;
    registry_unlock();
    return host_lock;
}

static RwlockEntry *rwlock_entry_with_attr(const void *guest, int create,
        const pthread_rwlockattr_t *attribute) {
    RwlockEntry *free_entry = NULL;
    for (size_t i = 0; i < GUEST_RWLOCK_MAX; ++i) {
        if (g_rwlocks[i].used && g_rwlocks[i].guest == guest)
            return &g_rwlocks[i];
        if (!g_rwlocks[i].used && !free_entry)
            free_entry = &g_rwlocks[i];
    }
    if (!create || !free_entry) return NULL;
    if (pthread_rwlock_init(&free_entry->host, attribute) != 0) return NULL;
    free_entry->guest = guest;
    free_entry->used = 1;
    return free_entry;
}
static RwlockEntry *rwlock_entry(const void *guest, int create) {
    return rwlock_entry_with_attr(guest, create, NULL);
}
static RwlockAttrEntry *rwlock_attr_entry(const void *guest, int create) {
    RwlockAttrEntry *free_entry = NULL;
    for (size_t i = 0; i < GUEST_RWLOCK_ATTR_MAX; ++i) {
        if (g_rwlock_attrs[i].used && g_rwlock_attrs[i].guest == guest)
            return &g_rwlock_attrs[i];
        if (!g_rwlock_attrs[i].used && !free_entry)
            free_entry = &g_rwlock_attrs[i];
    }
    if (!create || !free_entry) return NULL;
    if (pthread_rwlockattr_init(&free_entry->host) != 0) return NULL;
    free_entry->guest = guest;
    free_entry->used = 1;
    return free_entry;
}

static AttrEntry *attr_entry(const void *guest, int create) {
    AttrEntry *free_entry = NULL;
    for (size_t i = 0; i < GUEST_ATTR_MAX; ++i) {
        if (g_attrs[i].used && g_attrs[i].guest == guest) return &g_attrs[i];
        if (!g_attrs[i].used && !free_entry) free_entry = &g_attrs[i];
    }
    if (!create || !free_entry) return NULL;
    if (pthread_attr_init(&free_entry->host) != 0) return NULL;
    free_entry->guest = guest;
    free_entry->used = 1;
    return free_entry;
}

/* Return a stable pointer into the static table, then release the registry
 * lock before any operation that may block on the rwlock itself. */
static pthread_rwlock_t *rwlock_host_ptr(const void *object) {
    pthread_rwlock_t *host_lock = NULL;
    registry_lock();
    RwlockEntry *entry = rwlock_entry(object, 0);
    if (entry) host_lock = &entry->host;
    registry_unlock();
    return host_lock;
}

static int TITAN_GUEST_ABI guest_sem_init(void *object, int process_shared,
        unsigned int initial_value) {
    if (!object) return EINVAL;
    if (process_shared != 0) return ENOTSUP;
    registry_lock();
    if (sem_entry(object, 0, 0)) {
        registry_unlock();
        return EBUSY;
    }
    SemEntry *entry = sem_entry(object, 1, initial_value);
    registry_unlock();
    return entry ? 0 : (errno ? errno : ENOSPC);
}
static int TITAN_GUEST_ABI guest_sem_destroy(void *object) {
    if (!object) return EINVAL;
    registry_lock();
    SemEntry *entry = sem_entry(object, 0, 0);
    if (!entry) {
        registry_unlock();
        return EINVAL;
    }
    int result = sem_destroy(&entry->host);
    if (result == 0) {
        entry->used = 0;
        entry->guest = NULL;
    }
    registry_unlock();
    return result;
}
static int TITAN_GUEST_ABI guest_sem_wait(void *object) {
    if (!object) { errno = EINVAL; return -1; }
    sem_t *host_semaphore = sem_host_ptr(object);
    if (!host_semaphore) { errno = EINVAL; return -1; }
    return sem_wait(host_semaphore);
}
static int TITAN_GUEST_ABI guest_sem_trywait(void *object) {
    if (!object) { errno = EINVAL; return -1; }
    sem_t *host_semaphore = sem_host_ptr(object);
    if (!host_semaphore) { errno = EINVAL; return -1; }
    return sem_trywait(host_semaphore);
}
static int TITAN_GUEST_ABI guest_sem_timedwait(void *object,
        const struct timespec *deadline) {
    if (!object || !deadline) { errno = EINVAL; return -1; }
    sem_t *host_semaphore = sem_host_ptr(object);
    if (!host_semaphore) { errno = EINVAL; return -1; }
    return sem_timedwait(host_semaphore, deadline);
}
static int TITAN_GUEST_ABI guest_sem_post(void *object) {
    if (!object) { errno = EINVAL; return -1; }
    sem_t *host_semaphore = sem_host_ptr(object);
    if (!host_semaphore) { errno = EINVAL; return -1; }
    return sem_post(host_semaphore);
}
static int TITAN_GUEST_ABI guest_sem_getvalue(void *object, int *value) {
    if (!object) { errno = EINVAL; return -1; }
    if (!value) { errno = EFAULT; return -1; }
    sem_t *host_semaphore = sem_host_ptr(object);
    if (!host_semaphore) { errno = EINVAL; return -1; }
    return sem_getvalue(host_semaphore, value);
}

static int TITAN_GUEST_ABI guest_pthread_barrierattr_init(void *object) {
    if (!object) return EINVAL;
    registry_lock();
    if (barrier_attr_entry(object, 0)) {
        registry_unlock();
        return EBUSY;
    }
    BarrierAttrEntry *entry = barrier_attr_entry(object, 1);
    registry_unlock();
    return entry ? 0 : EAGAIN;
}
static int TITAN_GUEST_ABI guest_pthread_barrierattr_destroy(void *object) {
    if (!object) return EINVAL;
    registry_lock();
    BarrierAttrEntry *entry = barrier_attr_entry(object, 0);
    if (!entry) {
        registry_unlock();
        return EINVAL;
    }
    int result = pthread_barrierattr_destroy(&entry->host);
    if (result == 0) {
        entry->used = 0;
        entry->guest = NULL;
    }
    registry_unlock();
    return result;
}
static int TITAN_GUEST_ABI guest_pthread_barrierattr_setpshared(void *object,
        int process_shared) {
    if (!object) return EINVAL;
    if (process_shared == PTHREAD_PROCESS_SHARED) return ENOTSUP;
    if (process_shared != PTHREAD_PROCESS_PRIVATE) return EINVAL;
    registry_lock();
    BarrierAttrEntry *entry = barrier_attr_entry(object, 0);
    int result = entry ? pthread_barrierattr_setpshared(&entry->host,
                                                        process_shared) : EINVAL;
    registry_unlock();
    return result;
}
static int TITAN_GUEST_ABI guest_pthread_barrierattr_getpshared(
        const void *object, int *process_shared) {
    if (!object || !process_shared) return EINVAL;
    registry_lock();
    BarrierAttrEntry *entry = barrier_attr_entry(object, 0);
    int result = entry ? pthread_barrierattr_getpshared(&entry->host,
                                                        process_shared) : EINVAL;
    registry_unlock();
    return result;
}
static int TITAN_GUEST_ABI guest_pthread_barrier_init(void *object,
        const void *attribute, unsigned count) {
    if (!object || count == 0) return EINVAL;
    registry_lock();
    if (barrier_entry_with_attr(object, 0, NULL, 0)) {
        registry_unlock();
        return EBUSY;
    }
    const pthread_barrierattr_t *host_attribute = NULL;
    if (attribute) {
        BarrierAttrEntry *attribute_entry = barrier_attr_entry(attribute, 0);
        if (!attribute_entry) {
            registry_unlock();
            return EINVAL;
        }
        host_attribute = &attribute_entry->host;
    }
    BarrierEntry *entry = barrier_entry_with_attr(object, 1, host_attribute, count);
    registry_unlock();
    return entry ? 0 : EAGAIN;
}
static int TITAN_GUEST_ABI guest_pthread_barrier_destroy(void *object) {
    if (!object) return EINVAL;
    registry_lock();
    BarrierEntry *entry = barrier_entry_with_attr(object, 0, NULL, 0);
    if (!entry) {
        registry_unlock();
        return EINVAL;
    }
    int result = pthread_barrier_destroy(&entry->host);
    if (result == 0) {
        entry->used = 0;
        entry->guest = NULL;
    }
    registry_unlock();
    return result;
}
static int TITAN_GUEST_ABI guest_pthread_barrier_wait(void *object) {
    if (!object) return EINVAL;
    pthread_barrier_t *host_barrier = barrier_host_ptr(object);
    return host_barrier ? pthread_barrier_wait(host_barrier) : EINVAL;
}

static int TITAN_GUEST_ABI guest_pthread_spin_init(void *object,
        int process_shared) {
    if (!object) return EINVAL;
    if (process_shared == PTHREAD_PROCESS_SHARED) return ENOTSUP;
    if (process_shared != PTHREAD_PROCESS_PRIVATE) return EINVAL;
    registry_lock();
    if (spinlock_entry(object, 0, PTHREAD_PROCESS_PRIVATE)) {
        registry_unlock();
        return EBUSY;
    }
    SpinlockEntry *entry = spinlock_entry(object, 1, process_shared);
    registry_unlock();
    return entry ? 0 : EAGAIN;
}
static int TITAN_GUEST_ABI guest_pthread_spin_destroy(void *object) {
    if (!object) return EINVAL;
    registry_lock();
    SpinlockEntry *entry = spinlock_entry(object, 0, PTHREAD_PROCESS_PRIVATE);
    if (!entry) {
        registry_unlock();
        return EINVAL;
    }
    int result = pthread_spin_destroy(&entry->host);
    if (result == 0) {
        entry->used = 0;
        entry->guest = NULL;
    }
    registry_unlock();
    return result;
}
static int TITAN_GUEST_ABI guest_pthread_spin_lock(void *object) {
    if (!object) return EINVAL;
    pthread_spinlock_t *host_lock = spinlock_host_ptr(object);
    return host_lock ? pthread_spin_lock(host_lock) : EINVAL;
}
static int TITAN_GUEST_ABI guest_pthread_spin_trylock(void *object) {
    if (!object) return EINVAL;
    pthread_spinlock_t *host_lock = spinlock_host_ptr(object);
    return host_lock ? pthread_spin_trylock(host_lock) : EINVAL;
}
static int TITAN_GUEST_ABI guest_pthread_spin_unlock(void *object) {
    if (!object) return EINVAL;
    pthread_spinlock_t *host_lock = spinlock_host_ptr(object);
    return host_lock ? pthread_spin_unlock(host_lock) : EINVAL;
}

static int TITAN_GUEST_ABI guest_rwlockattr_init(void *object) {
    if (!object) return EINVAL;
    registry_lock();
    if (rwlock_attr_entry(object, 0)) {
        registry_unlock();
        return EBUSY;
    }
    RwlockAttrEntry *entry = rwlock_attr_entry(object, 1);
    registry_unlock();
    return entry ? 0 : EAGAIN;
}
static int TITAN_GUEST_ABI guest_rwlockattr_destroy(void *object) {
    if (!object) return EINVAL;
    registry_lock();
    RwlockAttrEntry *entry = rwlock_attr_entry(object, 0);
    if (!entry) {
        registry_unlock();
        return EINVAL;
    }
    int result = pthread_rwlockattr_destroy(&entry->host);
    if (result == 0) {
        entry->used = 0;
        entry->guest = NULL;
    }
    registry_unlock();
    return result;
}
static int TITAN_GUEST_ABI guest_rwlockattr_setpshared(void *object,
        int process_shared) {
    if (!object) return EINVAL;
    if (process_shared == PTHREAD_PROCESS_SHARED) return ENOTSUP;
    if (process_shared != PTHREAD_PROCESS_PRIVATE) return EINVAL;
    registry_lock();
    RwlockAttrEntry *entry = rwlock_attr_entry(object, 0);
    int result = entry ? pthread_rwlockattr_setpshared(&entry->host,
                                                       process_shared) : EINVAL;
    registry_unlock();
    return result;
}
static int TITAN_GUEST_ABI guest_rwlockattr_getpshared(const void *object,
        int *process_shared) {
    if (!object || !process_shared) return EINVAL;
    registry_lock();
    RwlockAttrEntry *entry = rwlock_attr_entry(object, 0);
    int result = entry ? pthread_rwlockattr_getpshared(&entry->host,
                                                       process_shared) : EINVAL;
    registry_unlock();
    return result;
}

static int TITAN_GUEST_ABI guest_pthread_rwlock_init(void *object,
        const void *attribute) {
    if (!object) return EINVAL;
    registry_lock();
    if (rwlock_entry(object, 0)) {
        registry_unlock();
        return EBUSY;
    }
    const pthread_rwlockattr_t *host_attribute = NULL;
    if (attribute) {
        RwlockAttrEntry *attribute_entry = rwlock_attr_entry(attribute, 0);
        if (!attribute_entry) {
            registry_unlock();
            return EINVAL;
        }
        host_attribute = &attribute_entry->host;
    }
    RwlockEntry *entry = rwlock_entry_with_attr(object, 1, host_attribute);
    registry_unlock();
    return entry ? 0 : EAGAIN;
}
static int TITAN_GUEST_ABI guest_pthread_rwlock_destroy(void *object) {
    if (!object) return EINVAL;
    registry_lock();
    RwlockEntry *entry = rwlock_entry(object, 0);
    if (!entry) {
        registry_unlock();
        return EINVAL;
    }
    int result = pthread_rwlock_destroy(&entry->host);
    if (result == 0) {
        entry->used = 0;
        entry->guest = NULL;
    }
    registry_unlock();
    return result;
}
static int TITAN_GUEST_ABI guest_pthread_rwlock_rdlock(void *object) {
    if (!object) return EINVAL;
    pthread_rwlock_t *host_lock = rwlock_host_ptr(object);
    return host_lock ? pthread_rwlock_rdlock(host_lock) : EINVAL;
}
static int TITAN_GUEST_ABI guest_pthread_rwlock_wrlock(void *object) {
    if (!object) return EINVAL;
    pthread_rwlock_t *host_lock = rwlock_host_ptr(object);
    return host_lock ? pthread_rwlock_wrlock(host_lock) : EINVAL;
}
static int TITAN_GUEST_ABI guest_pthread_rwlock_tryrdlock(void *object) {
    if (!object) return EINVAL;
    pthread_rwlock_t *host_lock = rwlock_host_ptr(object);
    return host_lock ? pthread_rwlock_tryrdlock(host_lock) : EINVAL;
}
static int TITAN_GUEST_ABI guest_pthread_rwlock_trywrlock(void *object) {
    if (!object) return EINVAL;
    pthread_rwlock_t *host_lock = rwlock_host_ptr(object);
    return host_lock ? pthread_rwlock_trywrlock(host_lock) : EINVAL;
}
static int TITAN_GUEST_ABI guest_pthread_rwlock_timedrdlock(void *object,
        const struct timespec *deadline) {
    if (!object || !deadline) return EINVAL;
    pthread_rwlock_t *host_lock = rwlock_host_ptr(object);
    return host_lock ? pthread_rwlock_timedrdlock(host_lock, deadline) : EINVAL;
}
static int TITAN_GUEST_ABI guest_pthread_rwlock_timedwrlock(void *object,
        const struct timespec *deadline) {
    if (!object || !deadline) return EINVAL;
    pthread_rwlock_t *host_lock = rwlock_host_ptr(object);
    return host_lock ? pthread_rwlock_timedwrlock(host_lock, deadline) : EINVAL;
}
static int TITAN_GUEST_ABI guest_pthread_rwlock_unlock(void *object) {
    if (!object) return EINVAL;
    pthread_rwlock_t *host_lock = rwlock_host_ptr(object);
    return host_lock ? pthread_rwlock_unlock(host_lock) : EINVAL;
}

static int TITAN_GUEST_ABI guest_pthread_attr_init(void *object) {
    if (!object) return EINVAL;
    registry_lock();
    if (attr_entry(object, 0)) {
        registry_unlock();
        return EBUSY;
    }
    AttrEntry *entry = attr_entry(object, 1);
    registry_unlock();
    return entry ? 0 : EAGAIN;
}

static int TITAN_GUEST_ABI guest_pthread_attr_destroy(void *object) {
    if (!object) return EINVAL;
    registry_lock();
    AttrEntry *entry = attr_entry(object, 0);
    if (!entry) {
        registry_unlock();
        return EINVAL;
    }
    int result = pthread_attr_destroy(&entry->host);
    if (result == 0) {
        entry->used = 0;
        entry->guest = NULL;
    }
    registry_unlock();
    return result;
}

static int TITAN_GUEST_ABI guest_pthread_attr_setdetachstate(void *object,
                                                              int state) {
    if (!object) return EINVAL;
    registry_lock();
    AttrEntry *entry = attr_entry(object, 0);
    int result = entry ? pthread_attr_setdetachstate(&entry->host, state) : EINVAL;
    registry_unlock();
    return result;
}

static int TITAN_GUEST_ABI guest_pthread_attr_getdetachstate(const void *object,
                                                              int *state) {
    if (!object || !state) return EINVAL;
    registry_lock();
    AttrEntry *entry = attr_entry(object, 0);
    int result = entry ? pthread_attr_getdetachstate(&entry->host, state) : EINVAL;
    registry_unlock();
    return result;
}

static __attribute__((noinline)) OnceEntry *once_entry(const void *guest, int create) {
    OnceEntry *free_entry = NULL;
    for (size_t i=0;i<GUEST_ONCE_MAX;i++) {
        if (g_onces[i].used && g_onces[i].guest==guest) return &g_onces[i];
        if (!g_onces[i].used && !free_entry) free_entry=&g_onces[i];
    }
    if (!create || !free_entry) return NULL;
    if (pthread_mutex_init(&free_entry->lock,NULL)!=0) return NULL;
    if (pthread_cond_init(&free_entry->changed,NULL)!=0) {
        pthread_mutex_destroy(&free_entry->lock); return NULL;
    }
    free_entry->guest=guest; free_entry->state=0; free_entry->used=1;
    return free_entry;
}

static int TITAN_GUEST_ABI guest_pthread_attr_setstack(void *object,
        void *stack_address, size_t stack_size) {
    if (!object || !stack_address) return EINVAL;
    registry_lock();
    AttrEntry *entry = attr_entry(object, 0);
    int result = entry ? pthread_attr_setstack(&entry->host, stack_address,
                                                stack_size) : EINVAL;
    registry_unlock();
    return result;
}
static int TITAN_GUEST_ABI guest_pthread_attr_getstack(const void *object,
        void **stack_address, size_t *stack_size) {
    if (!object || !stack_address || !stack_size) return EINVAL;
    registry_lock();
    AttrEntry *entry = attr_entry(object, 0);
    int result = entry ? pthread_attr_getstack(&entry->host, stack_address,
                                                stack_size) : EINVAL;
    registry_unlock();
    return result;
}

static int TITAN_GUEST_ABI guest_pthread_attr_setstacksize(void *object,
        size_t stack_size) {
    if (!object) return EINVAL;
    registry_lock();
    AttrEntry *entry = attr_entry(object, 0);
    int result = entry ? pthread_attr_setstacksize(&entry->host, stack_size) : EINVAL;
    registry_unlock();
    return result;
}
static int TITAN_GUEST_ABI guest_pthread_attr_getstacksize(const void *object,
        size_t *stack_size) {
    if (!object || !stack_size) return EINVAL;
    registry_lock();
    AttrEntry *entry = attr_entry(object, 0);
    int result = entry ? pthread_attr_getstacksize(&entry->host, stack_size) : EINVAL;
    registry_unlock();
    return result;
}
static int TITAN_GUEST_ABI guest_pthread_attr_setguardsize(void *object,
        size_t guard_size) {
    if (!object) return EINVAL;
    registry_lock();
    AttrEntry *entry = attr_entry(object, 0);
    int result = entry ? pthread_attr_setguardsize(&entry->host, guard_size) : EINVAL;
    registry_unlock();
    return result;
}
static int TITAN_GUEST_ABI guest_pthread_attr_getguardsize(const void *object,
        size_t *guard_size) {
    if (!object || !guard_size) return EINVAL;
    registry_lock();
    AttrEntry *entry = attr_entry(object, 0);
    int result = entry ? pthread_attr_getguardsize(&entry->host, guard_size) : EINVAL;
    registry_unlock();
    return result;
}
static int TITAN_GUEST_ABI guest_pthread_attr_setschedpolicy(void *object,
        int policy) {
    if (!object) return EINVAL;
    registry_lock();
    AttrEntry *entry = attr_entry(object, 0);
    int result = entry ? pthread_attr_setschedpolicy(&entry->host, policy) : EINVAL;
    registry_unlock();
    return result;
}
static int TITAN_GUEST_ABI guest_pthread_attr_getschedpolicy(const void *object,
        int *policy) {
    if (!object || !policy) return EINVAL;
    registry_lock();
    AttrEntry *entry = attr_entry(object, 0);
    int result = entry ? pthread_attr_getschedpolicy(&entry->host, policy) : EINVAL;
    registry_unlock();
    return result;
}
static int TITAN_GUEST_ABI guest_pthread_attr_setschedparam(void *object,
        const struct sched_param *parameter) {
    if (!object || !parameter) return EINVAL;
    registry_lock();
    AttrEntry *entry = attr_entry(object, 0);
    int result = entry ? pthread_attr_setschedparam(&entry->host, parameter) : EINVAL;
    registry_unlock();
    return result;
}
static int TITAN_GUEST_ABI guest_pthread_attr_getschedparam(const void *object,
        struct sched_param *parameter) {
    if (!object || !parameter) return EINVAL;
    registry_lock();
    AttrEntry *entry = attr_entry(object, 0);
    int result = entry ? pthread_attr_getschedparam(&entry->host, parameter) : EINVAL;
    registry_unlock();
    return result;
}
static int TITAN_GUEST_ABI guest_pthread_attr_setinheritsched(void *object,
        int inherit) {
    if (!object) return EINVAL;
    registry_lock();
    AttrEntry *entry = attr_entry(object, 0);
    int result = entry ? pthread_attr_setinheritsched(&entry->host, inherit) : EINVAL;
    registry_unlock();
    return result;
}
static int TITAN_GUEST_ABI guest_pthread_attr_getinheritsched(const void *object,
        int *inherit) {
    if (!object || !inherit) return EINVAL;
    registry_lock();
    AttrEntry *entry = attr_entry(object, 0);
    int result = entry ? pthread_attr_getinheritsched(&entry->host, inherit) : EINVAL;
    registry_unlock();
    return result;
}

static int TITAN_GUEST_ABI guest_pthread_attr_setscope(void *object,
        int scope) {
    if (!object) return EINVAL;
    if (scope == PTHREAD_SCOPE_PROCESS) return ENOTSUP;
    if (scope != PTHREAD_SCOPE_SYSTEM) return EINVAL;
    registry_lock();
    AttrEntry *entry = attr_entry(object, 0);
    int result = entry ? pthread_attr_setscope(&entry->host, scope) : EINVAL;
    registry_unlock();
    return result;
}

static int TITAN_GUEST_ABI guest_pthread_attr_getscope(const void *object,
        int *scope) {
    if (!object || !scope) return EINVAL;
    registry_lock();
    AttrEntry *entry = attr_entry(object, 0);
    int result = entry ? pthread_attr_getscope(&entry->host, scope) : EINVAL;
    registry_unlock();
    return result;
}

static int TITAN_GUEST_ABI guest_pthread_attr_setaffinity_np(void *object,
        size_t cpusetsize, const cpu_set_t *cpuset) {
    if (!object || !cpuset || cpusetsize == 0) return EINVAL;
    registry_lock();
    AttrEntry *entry = attr_entry(object, 0);
    int result = entry ? pthread_attr_setaffinity_np(&entry->host,
                    cpusetsize, cpuset) : EINVAL;
    registry_unlock();
    return result;
}

static int TITAN_GUEST_ABI guest_pthread_attr_getaffinity_np(const void *object,
        size_t cpusetsize, cpu_set_t *cpuset) {
    if (!object || !cpuset || cpusetsize == 0) return EINVAL;
    registry_lock();
    AttrEntry *entry = attr_entry(object, 0);
    int result = entry ? pthread_attr_getaffinity_np(&entry->host,
                    cpusetsize, cpuset) : EINVAL;
    registry_unlock();
    return result;
}

static CxaGuardEntry *cxa_guard_entry(const void *guest, int create) {
    CxaGuardEntry *free_entry = NULL;
    for (size_t i = 0; i < GUEST_CXA_GUARD_MAX; ++i) {
        if (g_cxa_guards[i].used && g_cxa_guards[i].guest == guest)
            return &g_cxa_guards[i];
        if (!g_cxa_guards[i].used && !free_entry)
            free_entry = &g_cxa_guards[i];
    }
    if (!create || !free_entry) return NULL;
    if (pthread_mutex_init(&free_entry->lock, NULL) != 0) return NULL;
    if (pthread_cond_init(&free_entry->changed, NULL) != 0) {
        pthread_mutex_destroy(&free_entry->lock);
        return NULL;
    }
    free_entry->guest = guest;
    free_entry->state = 0;
    free_entry->owner = (pthread_t)0;
    free_entry->used = 1;
    return free_entry;
}

static int TITAN_GUEST_ABI guest_cxa_guard_acquire(uint64_t *guard) {
    if (!guard) {
        errno = EINVAL;
        return 0;
    }
    volatile unsigned char *initialized = (volatile unsigned char *)guard;
    if (__atomic_load_n(initialized, __ATOMIC_ACQUIRE) != 0) return 0;

    registry_lock();
    CxaGuardEntry *entry = cxa_guard_entry(guard, 1);
    registry_unlock();
    if (!entry) {
        errno = EAGAIN;
        return 0;
    }

    int rc = pthread_mutex_lock(&entry->lock);
    if (rc != 0) {
        errno = rc;
        return 0;
    }
    while (entry->state == 1) {
        /* Recursive initialization of the same local static is undefined by
         * the C++ ABI. Return without deadlocking if that path is encountered. */
        if (pthread_equal(entry->owner, pthread_self())) {
            pthread_mutex_unlock(&entry->lock);
            return 0;
        }
        rc = pthread_cond_wait(&entry->changed, &entry->lock);
        if (rc != 0) {
            pthread_mutex_unlock(&entry->lock);
            errno = rc;
            return 0;
        }
    }
    if (entry->state == 2) {
        __atomic_store_n(initialized, 1, __ATOMIC_RELEASE);
        pthread_mutex_unlock(&entry->lock);
        return 0;
    }
    entry->state = 1;
    entry->owner = pthread_self();
    pthread_mutex_unlock(&entry->lock);
    return 1;
}

static void TITAN_GUEST_ABI guest_cxa_guard_release(uint64_t *guard) {
    if (!guard) {
        errno = EINVAL;
        return;
    }
    registry_lock();
    CxaGuardEntry *entry = cxa_guard_entry(guard, 0);
    registry_unlock();
    if (!entry) {
        errno = EINVAL;
        return;
    }
    pthread_mutex_lock(&entry->lock);
    if (entry->state == 1 && pthread_equal(entry->owner, pthread_self())) {
        entry->state = 2;
        entry->owner = (pthread_t)0;
        __atomic_store_n((volatile unsigned char *)guard, 1, __ATOMIC_RELEASE);
        pthread_cond_broadcast(&entry->changed);
    } else {
        errno = EINVAL;
    }
    pthread_mutex_unlock(&entry->lock);
}

static void TITAN_GUEST_ABI guest_cxa_guard_abort(uint64_t *guard) {
    if (!guard) {
        errno = EINVAL;
        return;
    }
    registry_lock();
    CxaGuardEntry *entry = cxa_guard_entry(guard, 0);
    registry_unlock();
    if (!entry) {
        errno = EINVAL;
        return;
    }
    pthread_mutex_lock(&entry->lock);
    if (entry->state == 1 && pthread_equal(entry->owner, pthread_self())) {
        entry->state = 0;
        entry->owner = (pthread_t)0;
        __atomic_store_n((volatile unsigned char *)guard, 0, __ATOMIC_RELEASE);
        pthread_cond_broadcast(&entry->changed);
    } else {
        errno = EINVAL;
    }
    pthread_mutex_unlock(&entry->lock);
}

static int TITAN_GUEST_ABI guest_cxa_atexit(CxaTlsDestructor destructor,
        void *object, void *dso_handle) {
    if (!destructor) {
        errno = EINVAL;
        return -1;
    }
    CxaExitNode *node = (CxaExitNode *)malloc(sizeof(*node));
    if (!node) {
        errno = ENOMEM;
        return -1;
    }
    node->destructor = destructor;
    node->object = object;
    node->dso_handle = dso_handle;
    registry_lock();
    node->next = g_cxa_exit_dtors;
    g_cxa_exit_dtors = node;
    registry_unlock();
    return 0;
}

static void TITAN_GUEST_ABI guest_cxa_finalize(void *dso_handle) {
    for (;;) {
        CxaExitNode *node = NULL;
        registry_lock();
        CxaExitNode **cursor = &g_cxa_exit_dtors;
        while (*cursor) {
            if (!dso_handle || (*cursor)->dso_handle == dso_handle) {
                node = *cursor;
                *cursor = node->next;
                node->next = NULL;
                break;
            }
            cursor = &(*cursor)->next;
        }
        registry_unlock();
        if (!node) break;

        CxaTlsDestructor destructor = node->destructor;
        void *object = node->object;
        free(node);
        /* Invoke outside the registry lock. Reentrant registrations are
         * pushed at the head and consumed on the next pass. */
        if (destructor) destructor(object);
    }
}

static void run_cxa_thread_dtors(void) {
    /* New registrations made by a destructor are pushed to the head and
     * therefore run before older registrations, preserving LIFO semantics. */
    while (g_cxa_tls_dtors) {
        CxaTlsDtorNode *node = g_cxa_tls_dtors;
        g_cxa_tls_dtors = node->next;
        if (g_cxa_tls_dtor_count) --g_cxa_tls_dtor_count;
        CxaTlsDestructor destructor = node->destructor;
        void *object = node->object;
        free(node);
        if (destructor) destructor(object);
    }
}

static int TITAN_GUEST_ABI guest_cxa_thread_atexit_impl(
        CxaTlsDestructor destructor, void *object, void *dso_handle) {
    if (!destructor) {
        errno = EINVAL;
        return -1;
    }
    CxaTlsDtorNode *node = (CxaTlsDtorNode *)malloc(sizeof(*node));
    if (!node) {
        errno = ENOMEM;
        return -1;
    }
    node->destructor = destructor;
    node->object = object;
    node->dso_handle = dso_handle;
    node->next = g_cxa_tls_dtors;
    g_cxa_tls_dtors = node;
    ++g_cxa_tls_dtor_count;
    return 0;
}

static int TITAN_GUEST_ABI guest_cxa_thread_atexit(
        CxaTlsDestructor destructor, void *object, void *dso_handle) {
    return guest_cxa_thread_atexit_impl(destructor, object, dso_handle);
}

static void host_thread_cleanup(void *opaque) {
    StartContext *ctx = (StartContext *)opaque;
    uint32_t id = ctx->id;
    run_cxa_thread_dtors();
    titan_guest_tls_detach();
    registry_lock();
    for (size_t i = 0; i < GUEST_THREAD_MAX; ++i) {
        if (g_threads[i].used && g_threads[i].id == id) {
            g_threads[i].finished = 1;
            if (g_threads[i].detached) g_threads[i].used = 0;
            break;
        }
    }
    registry_unlock();
    free(ctx);
}

static void *host_thread_start(void *opaque) {
    StartContext *ctx = (StartContext *)opaque;
    void *(TITAN_GUEST_ABI *fn)(void *) = ctx->start;
    void *arg = ctx->argument;
    void *result;
    g_current_guest_id = ctx->id;
    if (titan_guest_tls_attach(ctx->id, 0u) != 0) {
        free(ctx);
        return NULL;
    }
    /* Run the same cleanup path on normal return, pthread_exit, and cancel. */
    pthread_cleanup_push(host_thread_cleanup, ctx);
    result = fn(arg);
    pthread_cleanup_pop(1);
    return result;
}
static int TITAN_GUEST_ABI guest_pthread_create(uint32_t *thread_out,
    const void *attr, void *(TITAN_GUEST_ABI *start)(void *), void *arg) {
    if (!thread_out || !start) return EINVAL;
    StartContext *ctx=(StartContext *)malloc(sizeof(*ctx));
    if (!ctx) return EAGAIN;
    ctx->start=start; ctx->argument=arg;
    registry_lock();
    const pthread_attr_t *host_attr = NULL;
    int detach_state = PTHREAD_CREATE_JOINABLE;
    if (attr) {
        AttrEntry *attribute_entry = attr_entry(attr, 0);
        if (!attribute_entry) {
            registry_unlock();
            free(ctx);
            return EINVAL;
        }
        host_attr = &attribute_entry->host;
        int attr_rc = pthread_attr_getdetachstate(host_attr, &detach_state);
        if (attr_rc != 0) {
            registry_unlock();
            free(ctx);
            return attr_rc;
        }
    }
    ThreadEntry *slot=NULL;
    for(size_t i=0;i<GUEST_THREAD_MAX;i++) if(!g_threads[i].used){slot=&g_threads[i];break;}
    if(!slot){registry_unlock();free(ctx);return EAGAIN;}
    uint32_t id=g_next_thread_id++;
    if(id==0) id=g_next_thread_id++;
    ctx->id=id;
    slot->id=id; slot->used=1;
    slot->detached=(detach_state == PTHREAD_CREATE_DETACHED);
    slot->finished=0;
    int rc=pthread_create(&slot->host,host_attr,host_thread_start,ctx);
    if(rc!=0){slot->used=0;registry_unlock();free(ctx);return rc;}
    *thread_out=id;
    registry_unlock();
    return 0;
}
static int TITAN_GUEST_ABI guest_pthread_join(uint32_t id, void **result) {
    registry_lock(); ThreadEntry *slot=NULL;
    for(size_t i=0;i<GUEST_THREAD_MAX;i++) if(g_threads[i].used&&g_threads[i].id==id){slot=&g_threads[i];break;}
    if(!slot){registry_unlock();return ESRCH;}
    if(slot->detached){registry_unlock();return EINVAL;}
    pthread_t host=slot->host; registry_unlock();
    int rc=pthread_join(host,result);
    if(rc==0){registry_lock();for(size_t i=0;i<GUEST_THREAD_MAX;i++)if(g_threads[i].used&&g_threads[i].id==id){g_threads[i].used=0;break;}registry_unlock();}
    return rc;
}
static int TITAN_GUEST_ABI guest_pthread_detach(uint32_t id) {
    registry_lock(); ThreadEntry *slot=NULL;
    for(size_t i=0;i<GUEST_THREAD_MAX;i++)if(g_threads[i].used&&g_threads[i].id==id){slot=&g_threads[i];break;}
    if(!slot){registry_unlock();return ESRCH;}
    int rc=pthread_detach(slot->host); if(rc==0){slot->detached=1;if(slot->finished)slot->used=0;}
    registry_unlock(); return rc;
}
static uint32_t TITAN_GUEST_ABI guest_pthread_self(void) {
    if(g_current_guest_id)return g_current_guest_id;
    pthread_t self=pthread_self(); uint32_t id=0;
    registry_lock();
    for(size_t i=0;i<GUEST_THREAD_MAX;i++)if(g_threads[i].used&&pthread_equal(g_threads[i].host,self)){id=g_threads[i].id;break;}
    if(!id){id=g_next_thread_id++;if(!id)id=g_next_thread_id++;g_current_guest_id=id;}
    registry_unlock();
    if (titan_guest_tls_current()->guest_thread_id != id)
        (void)titan_guest_tls_attach(id, 0u);
    return id;
}
static int TITAN_GUEST_ABI guest_pthread_equal(uint32_t a,uint32_t b){return a==b;}

static int guest_host_thread(uint32_t guest_id, pthread_t *host_thread) {
    int found = 0;
    if (!guest_id || !host_thread) return EINVAL;
    if (g_current_guest_id == guest_id) {
        *host_thread = pthread_self();
        return 0;
    }
    registry_lock();
    for (size_t i = 0; i < GUEST_THREAD_MAX; ++i) {
        if (g_threads[i].used && g_threads[i].id == guest_id) {
            *host_thread = g_threads[i].host;
            found = 1;
            break;
        }
    }
    registry_unlock();
    return found ? 0 : ESRCH;
}

static int TITAN_GUEST_ABI guest_pthread_getcpuclockid(uint32_t guest_id,
        clockid_t *clock_id) {
    pthread_t host_thread;
    if (!clock_id) return EINVAL;
    int rc = guest_host_thread(guest_id, &host_thread);
    if (rc != 0) return rc;
    return pthread_getcpuclockid(host_thread, clock_id);
}

static int TITAN_GUEST_ABI guest_pthread_kill(uint32_t guest_id,
        int signal_number) {
    pthread_t host_thread;
    int rc = guest_host_thread(guest_id, &host_thread);
    if (rc != 0) return rc;
    return pthread_kill(host_thread, signal_number);
}

static void TITAN_GUEST_ABI guest_pthread_exit(void *return_value) {
    pthread_exit(return_value);
}

static int TITAN_GUEST_ABI guest_pthread_cancel(uint32_t guest_id) {
    pthread_t host_thread;
    int rc = guest_host_thread(guest_id, &host_thread);
    if (rc != 0) return rc;
    return pthread_cancel(host_thread);
}
static void TITAN_GUEST_ABI guest_pthread_testcancel(void) {
    pthread_testcancel();
}
static int TITAN_GUEST_ABI guest_pthread_setcancelstate(int state,
        int *old_state) {
    return pthread_setcancelstate(state, old_state);
}
static int TITAN_GUEST_ABI guest_pthread_setcanceltype(int type,
        int *old_type) {
    return pthread_setcanceltype(type, old_type);
}

static int TITAN_GUEST_ABI guest_pthread_setname_np(uint32_t guest_id,
                                                     const char *name) {
    pthread_t host_thread;
    if (!name) return EINVAL;
    if (strnlen(name, 16) >= 16) return ERANGE;
    int rc = guest_host_thread(guest_id, &host_thread);
    if (rc != 0) return rc;
    return pthread_setname_np(host_thread, name);
}

static int TITAN_GUEST_ABI guest_pthread_getname_np(uint32_t guest_id,
        char *name, size_t length) {
    pthread_t host_thread;
    if (!name || length == 0) return EINVAL;
    int rc = guest_host_thread(guest_id, &host_thread);
    if (rc != 0) return rc;
    return pthread_getname_np(host_thread, name, length);
}

static int TITAN_GUEST_ABI guest_pthread_getschedparam(uint32_t guest_id,
        int *policy, struct sched_param *parameter) {
    pthread_t host_thread;
    if (!policy || !parameter) return EINVAL;
    int rc = guest_host_thread(guest_id, &host_thread);
    if (rc != 0) return rc;
    return pthread_getschedparam(host_thread, policy, parameter);
}

static int TITAN_GUEST_ABI guest_pthread_setschedparam(uint32_t guest_id,
        int policy, const struct sched_param *parameter) {
    pthread_t host_thread;
    if (!parameter) return EINVAL;
    int rc = guest_host_thread(guest_id, &host_thread);
    if (rc != 0) return rc;
    return pthread_setschedparam(host_thread, policy, parameter);
}

static int TITAN_GUEST_ABI guest_pthread_setschedprio(uint32_t guest_id,
        int priority) {
    pthread_t host_thread;
    int rc = guest_host_thread(guest_id, &host_thread);
    if (rc != 0) return rc;
    return pthread_setschedprio(host_thread, priority);
}

static int TITAN_GUEST_ABI guest_sched_yield(void) {
    return sched_yield();
}

static int TITAN_GUEST_ABI guest_mutex_init(void *obj,const void *attr) {
    if (!obj) return EINVAL;
    registry_lock();
    if (mutex_entry(obj, 0)) {
        registry_unlock();
        return EBUSY;
    }
    const pthread_mutexattr_t *host_attribute = NULL;
    if (attr) {
        MutexAttrEntry *attribute_entry = mutex_attr_entry(attr, 0);
        if (!attribute_entry) {
            registry_unlock();
            return EINVAL;
        }
        host_attribute = &attribute_entry->host;
    }
    MutexEntry *entry = mutex_entry_with_attr(obj, 1, host_attribute);
    registry_unlock();
    return entry ? 0 : ENOMEM;
}
static int TITAN_GUEST_ABI guest_mutex_destroy(void *obj) {
    if(!obj)return EINVAL;
    registry_lock(); MutexEntry *e=mutex_entry(obj,0);
    if(!e){registry_unlock();return EINVAL;}
    int rc=pthread_mutex_destroy(&e->host);
    if(rc==0){e->used=0;e->guest=NULL;}
    registry_unlock();return rc;
}
static int TITAN_GUEST_ABI guest_mutex_lock(void *obj) {
    if(!obj)return EINVAL;
    registry_lock(); MutexEntry *e=mutex_entry(obj,1); registry_unlock();
    return e?pthread_mutex_lock(&e->host):ENOMEM;
}
static int TITAN_GUEST_ABI guest_mutex_trylock(void *obj) {
    if(!obj)return EINVAL;
    registry_lock(); MutexEntry *e=mutex_entry(obj,1); registry_unlock();
    return e?pthread_mutex_trylock(&e->host):ENOMEM;
}
static int TITAN_GUEST_ABI guest_mutex_unlock(void *obj) {
    if(!obj)return EINVAL;
    registry_lock(); MutexEntry *e=mutex_entry(obj,0); registry_unlock();
    return e?pthread_mutex_unlock(&e->host):EINVAL;
}
static pthread_mutex_t *guest_mutex_host_ptr(const void *object) {
    pthread_mutex_t *host_mutex = NULL;
    registry_lock();
    MutexEntry *entry = mutex_entry(object, 0);
    if (entry) host_mutex = &entry->host;
    registry_unlock();
    return host_mutex;
}
static int TITAN_GUEST_ABI guest_mutex_getprioceiling(void *object,
        int *ceiling) {
    if (!object || !ceiling) return EINVAL;
    pthread_mutex_t *host_mutex = guest_mutex_host_ptr(object);
    return host_mutex ? pthread_mutex_getprioceiling(host_mutex, ceiling) : EINVAL;
}
static int TITAN_GUEST_ABI guest_mutex_setprioceiling(void *object,
        int ceiling, int *old_ceiling) {
    if (!object || !old_ceiling) return EINVAL;
    pthread_mutex_t *host_mutex = guest_mutex_host_ptr(object);
    return host_mutex ? pthread_mutex_setprioceiling(host_mutex, ceiling,
                                                      old_ceiling) : EINVAL;
}

static int TITAN_GUEST_ABI guest_mutex_consistent(void *obj) {
    if (!obj) return EINVAL;
    registry_lock();
    MutexEntry *entry = mutex_entry(obj, 0);
    pthread_mutex_t *host_mutex = entry ? &entry->host : NULL;
    registry_unlock();
    return host_mutex ? pthread_mutex_consistent(host_mutex) : EINVAL;
}

static int TITAN_GUEST_ABI guest_mutex_timedlock(void *obj,const struct timespec *deadline) {
    if(!obj||!deadline)return EINVAL;
    registry_lock(); MutexEntry *e=mutex_entry(obj,1); registry_unlock();
    return e?pthread_mutex_timedlock(&e->host,deadline):ENOMEM;
}
static int TITAN_GUEST_ABI guest_condattr_init(void *object) {
    if (!object) return EINVAL;
    registry_lock();
    if (cond_attr_entry(object, 0)) {
        registry_unlock();
        return EBUSY;
    }
    CondAttrEntry *entry = cond_attr_entry(object, 1);
    registry_unlock();
    return entry ? 0 : EAGAIN;
}
static int TITAN_GUEST_ABI guest_condattr_destroy(void *object) {
    if (!object) return EINVAL;
    registry_lock();
    CondAttrEntry *entry = cond_attr_entry(object, 0);
    if (!entry) {
        registry_unlock();
        return EINVAL;
    }
    int result = pthread_condattr_destroy(&entry->host);
    if (result == 0) {
        entry->used = 0;
        entry->guest = NULL;
    }
    registry_unlock();
    return result;
}
static int TITAN_GUEST_ABI guest_condattr_setclock(void *object, clockid_t clock_id) {
    if (!object) return EINVAL;
    registry_lock();
    CondAttrEntry *entry = cond_attr_entry(object, 0);
    int result = entry ? pthread_condattr_setclock(&entry->host, clock_id) : EINVAL;
    registry_unlock();
    return result;
}
static int TITAN_GUEST_ABI guest_condattr_getclock(const void *object,
        clockid_t *clock_id) {
    if (!object || !clock_id) return EINVAL;
    registry_lock();
    CondAttrEntry *entry = cond_attr_entry(object, 0);
    int result = entry ? pthread_condattr_getclock(&entry->host, clock_id) : EINVAL;
    registry_unlock();
    return result;
}
static int TITAN_GUEST_ABI guest_condattr_setpshared(void *object,
        int process_shared) {
    if (!object) return EINVAL;
    if (process_shared == PTHREAD_PROCESS_SHARED) return ENOTSUP;
    if (process_shared != PTHREAD_PROCESS_PRIVATE) return EINVAL;
    registry_lock();
    CondAttrEntry *entry = cond_attr_entry(object, 0);
    int result = entry ? pthread_condattr_setpshared(&entry->host, process_shared) : EINVAL;
    registry_unlock();
    return result;
}
static int TITAN_GUEST_ABI guest_condattr_getpshared(const void *object,
        int *process_shared) {
    if (!object || !process_shared) return EINVAL;
    registry_lock();
    CondAttrEntry *entry = cond_attr_entry(object, 0);
    int result = entry ? pthread_condattr_getpshared(&entry->host, process_shared) : EINVAL;
    registry_unlock();
    return result;
}

static int TITAN_GUEST_ABI guest_cond_init(void *obj,const void *attr) {
    if (!obj) return EINVAL;
    registry_lock();
    if (cond_entry(obj, 0)) {
        registry_unlock();
        return EBUSY;
    }
    const pthread_condattr_t *host_attribute = NULL;
    if (attr) {
        CondAttrEntry *attribute_entry = cond_attr_entry(attr, 0);
        if (!attribute_entry) {
            registry_unlock();
            return EINVAL;
        }
        host_attribute = &attribute_entry->host;
    }
    CondEntry *entry = cond_entry_with_attr(obj, 1, host_attribute);
    registry_unlock();
    return entry ? 0 : ENOMEM;
}
static int TITAN_GUEST_ABI guest_cond_destroy(void *obj) {
    if(!obj)return EINVAL;
    registry_lock(); CondEntry *e=cond_entry(obj,0);
    if(!e){registry_unlock();return EINVAL;} int rc=pthread_cond_destroy(&e->host);
    if(rc==0){e->used=0;e->guest=NULL;} registry_unlock();return rc;
}
static int TITAN_GUEST_ABI guest_cond_wait(void *cond,void *mutex) {
    if(!cond||!mutex)return EINVAL;
    registry_lock(); CondEntry *c=cond_entry(cond,1); MutexEntry *m=mutex_entry(mutex,1); registry_unlock();
    return (!c||!m)?ENOMEM:pthread_cond_wait(&c->host,&m->host);
}
static int TITAN_GUEST_ABI guest_cond_timedwait(void *cond, void *mutex, const struct timespec *deadline) {
    if(!cond||!mutex||!deadline)return EINVAL;
    registry_lock();
    CondEntry *c=cond_entry(cond,1);
    MutexEntry *m=mutex_entry(mutex,1);
    registry_unlock();
    return (!c||!m)?ENOMEM:pthread_cond_timedwait(&c->host,&m->host,deadline);
}
static int TITAN_GUEST_ABI guest_cond_signal(void *cond) {
    if(!cond)return EINVAL;
    registry_lock(); CondEntry *e=cond_entry(cond,1); registry_unlock();
    return e?pthread_cond_signal(&e->host):ENOMEM;
}
static int TITAN_GUEST_ABI guest_cond_broadcast(void *cond) {
    if(!cond)return EINVAL;
    registry_lock(); CondEntry *e=cond_entry(cond,1); registry_unlock();
    return e?pthread_cond_broadcast(&e->host):ENOMEM;
}

static void once_reset_after_cancel(void *opaque) {
    OnceEntry *entry = (OnceEntry *)opaque;
    pthread_mutex_lock(&entry->lock);
    if (entry->state == 1) entry->state = 0;
    pthread_cond_broadcast(&entry->changed);
    pthread_mutex_unlock(&entry->lock);
}

static int TITAN_GUEST_ABI guest_pthread_once(void *obj,void (TITAN_GUEST_ABI *init_fn)(void)) {
    if(!obj||!init_fn)return EINVAL;
    registry_lock(); OnceEntry *e=once_entry(obj,1); registry_unlock(); if(!e)return ENOMEM;
    pthread_mutex_lock(&e->lock);
    while(e->state==1)pthread_cond_wait(&e->changed,&e->lock);
    if(e->state==2){pthread_mutex_unlock(&e->lock);return 0;}
    e->state=1; pthread_mutex_unlock(&e->lock);

    /* POSIX requires a canceled initializer to leave the once control
     * uninitialized so another thread can retry it. */
    pthread_cleanup_push(once_reset_after_cancel, e);
    init_fn();
    pthread_cleanup_pop(0);

    pthread_mutex_lock(&e->lock);
    e->state=2;
    pthread_cond_broadcast(&e->changed);
    pthread_mutex_unlock(&e->lock);
    return 0;
}
static void tls_value_unlink_locked(TlsValue *value) {
    TlsValue **cursor=&g_tls_values;
    while(*cursor) {
        if(*cursor==value) { *cursor=value->next; value->next=NULL; return; }
        cursor=&(*cursor)->next;
    }
}
static void host_tls_value_destructor(void *opaque) {
    TlsValue *v=(TlsValue *)opaque;
    if(!v)return;
    registry_lock();
    tls_value_unlink_locked(v);
    registry_unlock();
    GuestTlsDestructor fn=v->fn;
    void *value=v->value;
    free(v);
    if(fn)fn(value);
}
static int TITAN_GUEST_ABI guest_tls_key_create(uint32_t *out,GuestTlsDestructor destructor) {
    if(!out)return EINVAL;
    registry_lock();
    for(uint32_t i=0;i<GUEST_TLS_MAX;i++)if(!g_tls[i].used){
        int rc=pthread_key_create(&g_tls[i].host,host_tls_value_destructor);
        if(rc){registry_unlock();return rc;}
        g_tls[i].generation++;if(!g_tls[i].generation)g_tls[i].generation=1;
        g_tls[i].destructor=destructor;g_tls[i].used=1;
        *out=((uint32_t)g_tls[i].generation<<8)|(i+1);registry_unlock();return 0;
    }
    registry_unlock();return EAGAIN;
}
static TlsEntry *tls_lookup(uint32_t key) {
    /* Guest handles encode an 8-bit slot and a 16-bit generation only. */
    if (key & 0xff000000u) return NULL;
    uint32_t index=(key&0xffu);if(index==0||index>GUEST_TLS_MAX)return NULL;
    TlsEntry *e=&g_tls[index-1];
    return e->used&&e->generation==(uint16_t)(key>>8)?e:NULL;
}
static int TITAN_GUEST_ABI guest_tls_key_delete(uint32_t key) {
    registry_lock();
    TlsEntry *e=tls_lookup(key);
    if(!e){registry_unlock();return EINVAL;}
    int rc=pthread_key_delete(e->host);
    if(rc==0) {
        TlsValue **cursor=&g_tls_values;
        while(*cursor) {
            TlsValue *v=*cursor;
            if(v->key==key) { *cursor=v->next; free(v); }
            else cursor=&v->next;
        }
        e->used=0;e->destructor=NULL;
    }
    registry_unlock();
    return rc;
}
static int TITAN_GUEST_ABI guest_tls_setspecific(uint32_t key,const void *value) {
    TlsValue *v=NULL;
    registry_lock();
    TlsEntry *e=tls_lookup(key);
    if(!e){registry_unlock();return EINVAL;}
    pthread_key_t host=e->host;
    if(value) {
        v=(TlsValue *)malloc(sizeof(*v));
        if(!v){registry_unlock();return ENOMEM;}
        v->fn=e->destructor;v->value=(void *)value;v->key=key;v->next=NULL;
    }
    TlsValue *old=(TlsValue *)pthread_getspecific(host);
    int rc=pthread_setspecific(host,v);
    if(rc==0) {
        if(old)tls_value_unlink_locked(old);
        if(v){v->next=g_tls_values;g_tls_values=v;}
    }
    registry_unlock();
    if(rc!=0)free(v);else if(old)free(old);
    return rc;
}
static void *TITAN_GUEST_ABI guest_tls_getspecific(uint32_t key) {
    registry_lock();TlsEntry *e=tls_lookup(key);pthread_key_t host;
    if(!e){registry_unlock();return NULL;}host=e->host;registry_unlock();
    TlsValue *v=(TlsValue *)pthread_getspecific(host);return v?v->value:NULL;
}

#define PENTRY(n,f) { (char *)n, (uintptr_t)&f }
static DynLibFunction g_symbols[] = {
    PENTRY("pthread_create",guest_pthread_create),
    PENTRY("pthread_join",guest_pthread_join),
    PENTRY("pthread_detach",guest_pthread_detach),
    PENTRY("pthread_self",guest_pthread_self),
    PENTRY("pthread_equal",guest_pthread_equal),
    PENTRY("__cxa_guard_acquire",guest_cxa_guard_acquire),
    PENTRY("__cxa_guard_release",guest_cxa_guard_release),
    PENTRY("__cxa_guard_abort",guest_cxa_guard_abort),
    PENTRY("__cxa_atexit",guest_cxa_atexit),
    PENTRY("__cxa_finalize",guest_cxa_finalize),
    PENTRY("__cxa_thread_atexit_impl",guest_cxa_thread_atexit_impl),
    PENTRY("__cxa_thread_atexit",guest_cxa_thread_atexit),
    PENTRY("pthread_getcpuclockid",guest_pthread_getcpuclockid),
    PENTRY("pthread_kill",guest_pthread_kill),
    PENTRY("pthread_exit",guest_pthread_exit),
    PENTRY("pthread_cancel",guest_pthread_cancel),
    PENTRY("pthread_testcancel",guest_pthread_testcancel),
    PENTRY("pthread_setcancelstate",guest_pthread_setcancelstate),
    PENTRY("pthread_setcanceltype",guest_pthread_setcanceltype),
    PENTRY("sem_init",guest_sem_init),
    PENTRY("sem_destroy",guest_sem_destroy),
    PENTRY("sem_wait",guest_sem_wait),
    PENTRY("sem_trywait",guest_sem_trywait),
    PENTRY("sem_timedwait",guest_sem_timedwait),
    PENTRY("sem_post",guest_sem_post),
    PENTRY("sem_getvalue",guest_sem_getvalue),
    PENTRY("pthread_barrierattr_init",guest_pthread_barrierattr_init),
    PENTRY("pthread_barrierattr_destroy",guest_pthread_barrierattr_destroy),
    PENTRY("pthread_barrierattr_setpshared",guest_pthread_barrierattr_setpshared),
    PENTRY("pthread_barrierattr_getpshared",guest_pthread_barrierattr_getpshared),
    PENTRY("pthread_barrier_init",guest_pthread_barrier_init),
    PENTRY("pthread_barrier_destroy",guest_pthread_barrier_destroy),
    PENTRY("pthread_barrier_wait",guest_pthread_barrier_wait),
    PENTRY("pthread_spin_init",guest_pthread_spin_init),
    PENTRY("pthread_spin_destroy",guest_pthread_spin_destroy),
    PENTRY("pthread_spin_lock",guest_pthread_spin_lock),
    PENTRY("pthread_spin_trylock",guest_pthread_spin_trylock),
    PENTRY("pthread_spin_unlock",guest_pthread_spin_unlock),
    PENTRY("pthread_rwlockattr_init",guest_rwlockattr_init),
    PENTRY("pthread_rwlockattr_destroy",guest_rwlockattr_destroy),
    PENTRY("pthread_rwlockattr_setpshared",guest_rwlockattr_setpshared),
    PENTRY("pthread_rwlockattr_getpshared",guest_rwlockattr_getpshared),
    PENTRY("pthread_rwlock_init",guest_pthread_rwlock_init),
    PENTRY("pthread_rwlock_destroy",guest_pthread_rwlock_destroy),
    PENTRY("pthread_rwlock_rdlock",guest_pthread_rwlock_rdlock),
    PENTRY("pthread_rwlock_wrlock",guest_pthread_rwlock_wrlock),
    PENTRY("pthread_rwlock_tryrdlock",guest_pthread_rwlock_tryrdlock),
    PENTRY("pthread_rwlock_trywrlock",guest_pthread_rwlock_trywrlock),
    PENTRY("pthread_rwlock_timedrdlock",guest_pthread_rwlock_timedrdlock),
    PENTRY("pthread_rwlock_timedwrlock",guest_pthread_rwlock_timedwrlock),
    PENTRY("pthread_rwlock_unlock",guest_pthread_rwlock_unlock),
    PENTRY("pthread_getattr_np",guest_pthread_getattr_np),
    PENTRY("pthread_attr_init",guest_pthread_attr_init),
    PENTRY("pthread_attr_destroy",guest_pthread_attr_destroy),
    PENTRY("pthread_attr_setdetachstate",guest_pthread_attr_setdetachstate),
    PENTRY("pthread_attr_getdetachstate",guest_pthread_attr_getdetachstate),
    PENTRY("pthread_attr_setstack",guest_pthread_attr_setstack),
    PENTRY("pthread_attr_getstack",guest_pthread_attr_getstack),
    PENTRY("pthread_attr_setstacksize",guest_pthread_attr_setstacksize),
    PENTRY("pthread_attr_getstacksize",guest_pthread_attr_getstacksize),
    PENTRY("pthread_attr_setguardsize",guest_pthread_attr_setguardsize),
    PENTRY("pthread_attr_getguardsize",guest_pthread_attr_getguardsize),
    PENTRY("pthread_attr_setschedpolicy",guest_pthread_attr_setschedpolicy),
    PENTRY("pthread_attr_getschedpolicy",guest_pthread_attr_getschedpolicy),
    PENTRY("pthread_attr_setschedparam",guest_pthread_attr_setschedparam),
    PENTRY("pthread_attr_getschedparam",guest_pthread_attr_getschedparam),
    PENTRY("pthread_attr_setinheritsched",guest_pthread_attr_setinheritsched),
    PENTRY("pthread_attr_getinheritsched",guest_pthread_attr_getinheritsched),
    PENTRY("pthread_attr_setscope",guest_pthread_attr_setscope),
    PENTRY("pthread_attr_getscope",guest_pthread_attr_getscope),
    PENTRY("pthread_attr_setaffinity_np",guest_pthread_attr_setaffinity_np),
    PENTRY("pthread_attr_getaffinity_np",guest_pthread_attr_getaffinity_np),
    PENTRY("pthread_setname_np",guest_pthread_setname_np),
    PENTRY("pthread_getname_np",guest_pthread_getname_np),
    PENTRY("pthread_getschedparam",guest_pthread_getschedparam),
    PENTRY("pthread_setschedparam",guest_pthread_setschedparam),
    PENTRY("pthread_setschedprio",guest_pthread_setschedprio),
    PENTRY("sched_yield",guest_sched_yield),
    PENTRY("pthread_mutexattr_init",guest_mutexattr_init),
    PENTRY("pthread_mutexattr_destroy",guest_mutexattr_destroy),
    PENTRY("pthread_mutexattr_settype",guest_mutexattr_settype),
    PENTRY("pthread_mutexattr_gettype",guest_mutexattr_gettype),
    PENTRY("pthread_mutexattr_setprotocol",guest_mutexattr_setprotocol),
    PENTRY("pthread_mutexattr_getprotocol",guest_mutexattr_getprotocol),
    PENTRY("pthread_mutexattr_setprioceiling",guest_mutexattr_setprioceiling),
    PENTRY("pthread_mutexattr_getprioceiling",guest_mutexattr_getprioceiling),
    PENTRY("pthread_mutexattr_setrobust",guest_mutexattr_setrobust),
    PENTRY("pthread_mutexattr_getrobust",guest_mutexattr_getrobust),
    PENTRY("pthread_mutexattr_setpshared",guest_mutexattr_setpshared),
    PENTRY("pthread_mutexattr_getpshared",guest_mutexattr_getpshared),
    PENTRY("pthread_mutex_init",guest_mutex_init),
    PENTRY("pthread_mutex_destroy",guest_mutex_destroy),
    PENTRY("pthread_mutex_lock",guest_mutex_lock),
    PENTRY("pthread_mutex_trylock",guest_mutex_trylock),
    PENTRY("pthread_mutex_unlock",guest_mutex_unlock),
    PENTRY("pthread_mutex_timedlock",guest_mutex_timedlock),
    PENTRY("pthread_mutex_consistent",guest_mutex_consistent),
    PENTRY("pthread_mutex_getprioceiling",guest_mutex_getprioceiling),
    PENTRY("pthread_mutex_setprioceiling",guest_mutex_setprioceiling),
    PENTRY("pthread_condattr_init",guest_condattr_init),
    PENTRY("pthread_condattr_destroy",guest_condattr_destroy),
    PENTRY("pthread_condattr_setclock",guest_condattr_setclock),
    PENTRY("pthread_condattr_getclock",guest_condattr_getclock),
    PENTRY("pthread_condattr_setpshared",guest_condattr_setpshared),
    PENTRY("pthread_condattr_getpshared",guest_condattr_getpshared),
    PENTRY("pthread_cond_init",guest_cond_init),
    PENTRY("pthread_cond_destroy",guest_cond_destroy),
    PENTRY("pthread_cond_wait",guest_cond_wait),
    PENTRY("pthread_cond_timedwait",guest_cond_timedwait),
    PENTRY("pthread_cond_signal",guest_cond_signal),
    PENTRY("pthread_cond_broadcast",guest_cond_broadcast),
    PENTRY("pthread_once",guest_pthread_once),
    PENTRY("pthread_key_create",guest_tls_key_create),
    PENTRY("pthread_key_delete",guest_tls_key_delete),
    PENTRY("pthread_setspecific",guest_tls_setspecific),
    PENTRY("pthread_getspecific",guest_tls_getspecific)
};
size_t titan_guest_pthread_append_symbols(DynLibFunction *out,size_t capacity,size_t offset) {
    size_t n=sizeof(g_symbols)/sizeof(g_symbols[0]);
    if(!out||offset>capacity||n>capacity-offset)return 0;
    memcpy(out+offset,g_symbols,sizeof(g_symbols));return n;
}
void titan_guest_pthread_reset(void) {
    run_cxa_thread_dtors();
    guest_cxa_finalize(NULL);
    registry_lock();
    for(size_t i=0;i<GUEST_CXA_GUARD_MAX;i++)if(g_cxa_guards[i].used){pthread_cond_destroy(&g_cxa_guards[i].changed);pthread_mutex_destroy(&g_cxa_guards[i].lock);memset(&g_cxa_guards[i],0,sizeof(g_cxa_guards[i]));}
    for(size_t i=0;i<GUEST_ATTR_MAX;i++)if(g_attrs[i].used){pthread_attr_destroy(&g_attrs[i].host);memset(&g_attrs[i],0,sizeof(g_attrs[i]));}
    for(size_t i=0;i<GUEST_SEM_MAX;i++)if(g_semaphores[i].used){sem_destroy(&g_semaphores[i].host);memset(&g_semaphores[i],0,sizeof(g_semaphores[i]));}
    for(size_t i=0;i<GUEST_BARRIER_ATTR_MAX;i++)if(g_barrier_attrs[i].used){pthread_barrierattr_destroy(&g_barrier_attrs[i].host);memset(&g_barrier_attrs[i],0,sizeof(g_barrier_attrs[i]));}
    for(size_t i=0;i<GUEST_BARRIER_MAX;i++)if(g_barriers[i].used){pthread_barrier_destroy(&g_barriers[i].host);memset(&g_barriers[i],0,sizeof(g_barriers[i]));}
    for(size_t i=0;i<GUEST_SPINLOCK_MAX;i++)if(g_spinlocks[i].used){pthread_spin_destroy(&g_spinlocks[i].host);memset(&g_spinlocks[i],0,sizeof(g_spinlocks[i]));}
    for(size_t i=0;i<GUEST_RWLOCK_ATTR_MAX;i++)if(g_rwlock_attrs[i].used){pthread_rwlockattr_destroy(&g_rwlock_attrs[i].host);memset(&g_rwlock_attrs[i],0,sizeof(g_rwlock_attrs[i]));}
    for(size_t i=0;i<GUEST_RWLOCK_MAX;i++)if(g_rwlocks[i].used){pthread_rwlock_destroy(&g_rwlocks[i].host);memset(&g_rwlocks[i],0,sizeof(g_rwlocks[i]));}
    for(size_t i=0;i<GUEST_MUTEX_ATTR_MAX;i++)if(g_mutex_attrs[i].used){pthread_mutexattr_destroy(&g_mutex_attrs[i].host);memset(&g_mutex_attrs[i],0,sizeof(g_mutex_attrs[i]));}
    for(size_t i=0;i<GUEST_MUTEX_MAX;i++)if(g_mutexes[i].used){pthread_mutex_destroy(&g_mutexes[i].host);memset(&g_mutexes[i],0,sizeof(g_mutexes[i]));}
    for(size_t i=0;i<GUEST_COND_ATTR_MAX;i++)if(g_cond_attrs[i].used){pthread_condattr_destroy(&g_cond_attrs[i].host);memset(&g_cond_attrs[i],0,sizeof(g_cond_attrs[i]));}
    for(size_t i=0;i<GUEST_COND_MAX;i++)if(g_conds[i].used){pthread_cond_destroy(&g_conds[i].host);memset(&g_conds[i],0,sizeof(g_conds[i]));}
    for(size_t i=0;i<GUEST_ONCE_MAX;i++)if(g_onces[i].used){pthread_mutex_destroy(&g_onces[i].lock);pthread_cond_destroy(&g_onces[i].changed);memset(&g_onces[i],0,sizeof(g_onces[i]));}
    for(size_t i=0;i<GUEST_TLS_MAX;i++)if(g_tls[i].used){pthread_key_delete(g_tls[i].host);g_tls[i].used=0;g_tls[i].destructor=NULL;}
    while(g_tls_values){TlsValue *next=g_tls_values->next;free(g_tls_values);g_tls_values=next;}
    for(size_t i=0;i<GUEST_THREAD_MAX;i++)if(g_threads[i].used){if(g_threads[i].detached){} g_threads[i].used=0;}
    registry_unlock();
}