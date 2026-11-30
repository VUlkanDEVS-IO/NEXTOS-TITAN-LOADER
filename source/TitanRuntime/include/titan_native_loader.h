#ifndef TITAN_NATIVE_LOADER_H
#define TITAN_NATIVE_LOADER_H
#include <stddef.h>
#include <stdint.h>
#include "nextos_so_util_api.h"
#include "titan_platform_imports.h"
#include "titan_elf32_linker.h"
#define TITAN_NATIVE_MAX_MODULES 64
#ifdef __cplusplus
extern "C" {
#endif
typedef struct TitanNativeModule {
    const char *soname;
    char soname_storage[128];
    void *mapping;
    size_t mapping_size;
    int loaded;
    int constructors_ran;
    uintptr_t load_start;
    uintptr_t load_end;
    size_t symbol_start;
    size_t symbol_count;
    const uint32_t *arm_exidx;
    int arm_exidx_count;
} TitanNativeModule;
typedef struct TitanNativeLoader {
    DynLibFunction *symbols;
    int symbol_count;
    TitanNativeModule modules[TITAN_NATIVE_MAX_MODULES];
    size_t module_count;
    int initialized;
    TitanElf32Namespace *elf32_namespace;
} TitanNativeLoader;
/* Clash Royale modules are mapped and relocated in dependency order. This
 * API NEVER runs ELF constructors; the caller must not invoke JNI_OnLoad. */
/* base_symbols are copied during initialization. They must describe a
 * complete platform import surface for the selected modules. The loader
 * stops on unresolved imports. JNI_OnLoad is never called by this API. */
int titan_native_loader_init_clash_royale(TitanNativeLoader *loader,
                                         DynLibFunction *base_symbols,
                                         size_t base_symbol_count,
                                         const char *native_lib_dir);
int titan_native_loader_init_clash_royale_platform(TitanNativeLoader *loader,
                                                  const char *native_lib_dir);
int titan_native_loader_init_clash_royale_with_backend(
    TitanNativeLoader *loader, const char *native_lib_dir,
    const DynLibFunction *backend_symbols, size_t backend_symbol_count);
/* Opt-in ARM32 ELF linker. Provider entries are guest-PCS thunks with
 * process-lifetime validity. The linker path never runs constructors/JNI_OnLoad. */
int titan_native_loader_init_elf32(TitanNativeLoader *loader,
                                   const char *native_lib_dir,
                                   const char *const *roots,
                                   size_t root_count,
                                   const DynLibFunction *providers,
                                   size_t provider_count,
                                   int require_android_soft_abi);
int titan_native_loader_init_clash_royale_elf32(
    TitanNativeLoader *loader, const char *native_lib_dir,
    const DynLibFunction *providers, size_t provider_count);

int titan_native_loader_init(TitanNativeLoader *loader,
                             DynLibFunction *base_symbols,
                             size_t base_symbol_count,
                             const char *native_lib_dir,
                             int run_elf_constructors);
uintptr_t titan_native_loader_find(TitanNativeLoader *loader,
                                   const char *symbol_name);
int titan_native_loader_dladdr(TitanNativeLoader *loader, const void *address,
                               TitanGuestDlInfo *info);
const uint32_t *titan_native_loader_dl_unwind_find_exidx(
    TitanNativeLoader *loader, const void *pc, int *count);
/* Call only after all guest threads stop, immediately before process exit. */
void titan_native_loader_dispose(TitanNativeLoader *loader);
#ifdef __cplusplus
}
#endif
#endif
