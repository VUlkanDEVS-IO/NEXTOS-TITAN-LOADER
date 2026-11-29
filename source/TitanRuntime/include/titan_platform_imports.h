#ifndef TITAN_PLATFORM_IMPORTS_H
#define TITAN_PLATFORM_IMPORTS_H

#include <stddef.h>
#include <stdint.h>
#include "nextos_so_util_api.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Returns the guest-PCS Android-compatible subset implemented by this layer.
 * The table is static and remains valid for the process lifetime. */
DynLibFunction *titan_platform_base_symbols(size_t *count);
size_t titan_platform_base_symbol_count(void);
/* Compose built-ins with an optional verified Android/EGL/GLES backend table.
 * Duplicate names are rejected. Function implementations must use guest PCS. */
int titan_platform_compose_symbols(const DynLibFunction *additional,
                                   size_t additional_count,
                                   DynLibFunction **out_symbols,
                                   size_t *out_count);
void titan_platform_free_symbols(DynLibFunction *symbols);

typedef void *(*TitanHostDlOpen)(void *opaque, const char *name, int flags);
typedef uintptr_t (*TitanHostDlsym)(void *opaque, void *handle, const char *symbol);
typedef int (*TitanHostDlClose)(void *opaque, void *handle);
typedef struct TitanGuestDlInfo {
    const char *dli_fname;
    void *dli_fbase;
    const char *dli_sname;
    void *dli_saddr;
} TitanGuestDlInfo;
typedef int (*TitanHostDlAddr)(void *opaque, const void *address, TitanGuestDlInfo *info);
typedef const uint32_t *(*TitanHostDlUnwindFindExidx)(void *opaque, const void *pc, int *count);
typedef struct TitanGuestDlInfo { const char *dli_fname; void *dli_fbase; const char *dli_sname; void *dli_saddr; } TitanGuestDlInfo;
typedef int (*TitanHostDlAddr)(void *opaque, const void *address, TitanGuestDlInfo *info);
typedef const uint32_t *(*TitanHostDlUnwindFindExidx)(void *opaque, const void *pc, int *count);
void titan_platform_set_dl_backend(void *opaque, TitanHostDlOpen open_fn,
                                   TitanHostDlsym sym_fn,
                                   TitanHostDlClose close_fn);
void titan_platform_set_dl_addr_backend(TitanHostDlAddr addr_fn,
                                       TitanHostDlUnwindFindExidx exidx_fn);

/* Explicitly report what this layer does NOT emulate yet. */
const char *titan_platform_imports_status(void);

#ifdef __cplusplus
}
#endif
#endif
