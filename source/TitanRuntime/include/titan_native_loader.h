#ifndef TITAN_NATIVE_LOADER_H
#define TITAN_NATIVE_LOADER_H
#include <stddef.h>
#include <stdint.h>
#include "nextos_so_util_api.h"
#include "titan_platform_imports.h"
#ifdef __cplusplus
extern "C" {
#endif
typedef struct TitanNativeModule {
    const char *soname;
    void *mapping;
    size_t mapping_size;
    int loaded;
    int constructors_ran;
} TitanNativeModule;
typedef struct TitanNativeLoader {
    DynLibFunction *symbols;
    int symbol_count;
    TitanNativeModule modules[14];
    size_t module_count;
    int initialized;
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
int titan_native_loader_init(TitanNativeLoader *loader,
                             DynLibFunction *base_symbols,
                             size_t base_symbol_count,
                             const char *native_lib_dir,
                             int run_elf_constructors);
uintptr_t titan_native_loader_find(TitanNativeLoader *loader,
                                   const char *symbol_name);
/* Call only after all guest threads stop, immediately before process exit. */
void titan_native_loader_dispose(TitanNativeLoader *loader);
#ifdef __cplusplus
}
#endif
#endif
