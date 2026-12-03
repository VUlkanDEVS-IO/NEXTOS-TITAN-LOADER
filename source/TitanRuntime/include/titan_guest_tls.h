#ifndef TITAN_GUEST_TLS_H
#define TITAN_GUEST_TLS_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Android 10 / API 29 ARM32 Bionic TLS slot numbering.
 * The host process keeps its own TPIDRURW/TPIDRURO and GLIBC TLS untouched.
 * This is Titan's guest-side slot image, not a replacement hardware TP. */
enum {
    TITAN_BIONIC_TLS_MIN_SLOT = -1,
    TITAN_BIONIC_TLS_SLOT_BIONIC_TLS = -1,
    TITAN_BIONIC_TLS_SLOT_DTV = 0,
    TITAN_BIONIC_TLS_SLOT_THREAD_ID = 1,
    TITAN_BIONIC_TLS_SLOT_APP = 2,
    TITAN_BIONIC_TLS_SLOT_OPENGL = 3,
    TITAN_BIONIC_TLS_SLOT_OPENGL_API = 4,
    TITAN_BIONIC_TLS_SLOT_STACK_GUARD = 5,
    TITAN_BIONIC_TLS_SLOT_SANITIZER = 6,
    TITAN_BIONIC_TLS_SLOT_ART_THREAD_SELF = 7,
    TITAN_BIONIC_TLS_MAX_SLOT = 7,
    TITAN_BIONIC_TLS_SLOT_COUNT = 9
};

typedef void *(*TitanGuestTlsContextCreate)(void *namespace_context);
typedef void (*TitanGuestTlsContextDestroy)(void *thread_context);
typedef void *(*TitanGuestTlsAddressResolver)(void *thread_context,
                                              uint32_t module_id,
                                              uint32_t offset);
typedef void *(*TitanGuestTlsDtvResolver)(void *thread_context);

typedef struct TitanGuestTlsState {
    void *slots[TITAN_BIONIC_TLS_SLOT_COUNT];
    void *elf_tls_context;
    uint32_t guest_thread_id;
    uint32_t stack_guard;
    int errno_value;
    int last_host_errno;
    int last_guest_errno;
    uint32_t initialized;
} TitanGuestTlsState;

/* Attach/detach the current host thread to a private guest TLS context. */
int titan_guest_tls_attach(uint32_t guest_thread_id, uint32_t stack_guard);
void titan_guest_tls_detach(void);
TitanGuestTlsState *titan_guest_tls_current(void);
void **titan_guest_tls_thread_pointer(void);
uintptr_t titan_guest_tls_get_slot(int slot);
int titan_guest_tls_set_slot(int slot, uintptr_t value);
int *titan_guest_tls_errno_location(void);
void titan_guest_tls_set_stack_guard(uint32_t stack_guard);
/* Configure per-thread ELF TLS contexts before starting guest threads. */
int titan_guest_tls_configure_elf_tls(void *namespace_context,
                                      TitanGuestTlsContextCreate create_context,
                                      TitanGuestTlsContextDestroy destroy_context,
                                      TitanGuestTlsAddressResolver resolve_address,
                                      TitanGuestTlsDtvResolver resolve_dtv);
void titan_guest_tls_unconfigure_elf_tls(void);
void *titan_guest_tls_get_dynamic_addr(uint32_t module_id, uint32_t offset);

#ifdef __cplusplus
}
#endif
#endif