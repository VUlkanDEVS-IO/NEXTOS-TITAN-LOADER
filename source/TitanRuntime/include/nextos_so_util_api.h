#ifndef NEXTOS_SO_UTIL_API_H
#define NEXTOS_SO_UTIL_API_H
#include <stddef.h>
#include <stdint.h>
typedef struct {
    char *symbol;
    uintptr_t func;
} DynLibFunction;
int so_load(const char *filename, void *base, size_t max_size);
int so_relocate(void);
int so_resolve(DynLibFunction *funcs, int num_funcs, int taint_missing_imports);
int so_unresolved_import_count(void);
DynLibFunction *so_snapshot_symbols(int *out_count);
void so_make_text_writable(void);
void so_make_text_executable(void);
void so_flush_caches(void);
void so_free_temp(void);
void so_execute_init_array(void);
void so_finalize(void);
#endif

[executed on device: SnyX-PC (cde0589c-0418-41c7-a0c5-371e66fb4eb6)]