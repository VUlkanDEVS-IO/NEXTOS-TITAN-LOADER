#define _GNU_SOURCE
#include "titan_native_loader.h"
#include "titan_abi_bridge.h"
#include <math.h>
#include "titan_platform_imports.h"
#include "titan_abi_bridge.h"
#include <elf.h>
#include <dlfcn.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

typedef void *(TITAN_GUEST_ABI *GuestDlopen)(const char *, int);
typedef void *(TITAN_GUEST_ABI *GuestDlsym)(void *, const char *);
typedef int (TITAN_GUEST_ABI *GuestDlclose)(void *);
typedef char *(TITAN_GUEST_ABI *GuestDlerror)(void);
typedef int (TITAN_GUEST_ABI *GuestDladdr)(const void *, TitanGuestDlInfo *);
typedef const uint32_t *(TITAN_GUEST_ABI *GuestExidx)(const void *, int *);
static int g_constructor_calls;
static int g_so_load_calls;
static void *g_last_base;
static char g_snapshot_name[] = "test_export";
int so_load(const char *filename, void *base, size_t max_size) {
    (void)max_size; ++g_so_load_calls; g_last_base=base; (void)filename; return 0;
}
int so_relocate(void) { return 0; }
int so_resolve(DynLibFunction *funcs, int num_funcs, int taint_missing_imports) {
    (void)funcs; (void)taint_missing_imports; return num_funcs > 0 ? 0 : -1;
}
int so_unresolved_import_count(void) { return 0; }
DynLibFunction *so_snapshot_symbols(int *out_count) {
    DynLibFunction *snapshot = (DynLibFunction *)malloc(sizeof(*snapshot));
    if (!snapshot) { if (out_count) *out_count = 0; return NULL; }
    snapshot->symbol=g_snapshot_name;
    snapshot->func=(uintptr_t)g_last_base+0x1100u;
    if (out_count) *out_count = 1;
    return snapshot;
}
void so_make_text_writable(void) {}
void so_make_text_executable(void) {}
void so_flush_caches(void) {}
void so_free_temp(void) {}
void so_execute_init_array(void) { ++g_constructor_calls; }
void so_finalize(void) {}

static int write_minimal_elf(const char *path, uint32_t flags) {
    Elf32_Ehdr eh; Elf32_Phdr ph[4]; Elf32_Dyn dyn[3];
    const char strings[] = "\0";
    FILE *fp=fopen(path,"wb"); if(!fp)return -1;
    memset(&eh,0,sizeof(eh)); memcpy(eh.e_ident,ELFMAG,SELFMAG);
    eh.e_ident[EI_CLASS]=ELFCLASS32; eh.e_ident[EI_DATA]=ELFDATA2LSB;
    eh.e_ident[EI_VERSION]=EV_CURRENT; eh.e_type=ET_DYN; eh.e_machine=EM_ARM;
    eh.e_version=EV_CURRENT; eh.e_phoff=sizeof(eh); eh.e_ehsize=sizeof(eh);
    eh.e_phentsize=sizeof(Elf32_Phdr); eh.e_phnum=4; eh.e_flags=flags;
    memset(ph,0,sizeof(ph)); memset(dyn,0,sizeof(dyn));
    ph[0].p_type=PT_LOAD; ph[0].p_flags=PF_R|PF_X;
    ph[0].p_vaddr=0x1000; ph[0].p_memsz=0x1000; ph[0].p_align=0x1000;
    uint32_t dynoff=(uint32_t)(sizeof(eh)+sizeof(ph));
    ph[1].p_type=PT_LOAD; ph[1].p_flags=PF_R|PF_W;
    ph[1].p_offset=dynoff; ph[1].p_vaddr=0x2000;
    ph[1].p_filesz=sizeof(dyn)+sizeof(strings); ph[1].p_memsz=0x1000;
    ph[1].p_align=0x1000;
    ph[2].p_type=0x70000001; ph[2].p_flags=PF_R;
    ph[2].p_vaddr=0x2100; ph[2].p_memsz=16; ph[2].p_filesz=16; ph[2].p_align=4;
    ph[3].p_type=PT_DYNAMIC; ph[3].p_offset=dynoff; ph[3].p_vaddr=0x2000;
    ph[3].p_filesz=sizeof(dyn); ph[3].p_memsz=sizeof(dyn); ph[3].p_align=4;
    dyn[0].d_tag=DT_STRTAB; dyn[0].d_un.d_ptr=0x2000+sizeof(dyn);
    dyn[1].d_tag=DT_STRSZ; dyn[1].d_un.d_val=sizeof(strings);
    dyn[2].d_tag=DT_NULL;
    int ok=fwrite(&eh,sizeof(eh),1,fp)==1 && fwrite(ph,sizeof(ph),1,fp)==1 &&
      fwrite(dyn,sizeof(dyn),1,fp)==1 && fwrite(strings,sizeof(strings),1,fp)==1;
    fclose(fp); return ok?0:-1;
}


static int TITAN_GUEST_ABI titan_test_compare_ints(const void *a, const void *b) {
    int x, y;
    memcpy(&x, a, sizeof(x));
    memcpy(&y, b, sizeof(y));
    return (x > y) - (x < y);
}

int main(void) {
    static const char *const expected[] = {
        "libc++_shared.so", "libfmod.so", "libfmodstudio.so",
        "libsentry.so", "libsentry-android.so", "libscid_sdk.so", "libg.so"
    };
    char dir[] = "/tmp/titan-cr-provider-XXXXXX";
    TitanNativeLoader loader;
    DynLibFunction base = { (char *)"platform_stub", (uintptr_t)0x1234 };
    if (!mkdtemp(dir)) return 1;
    for (size_t i = 0; i < sizeof(expected) / sizeof(expected[0]); ++i) {
        char path[512];
        snprintf(path, sizeof(path), "%s/%s", dir, expected[i]);
        if (write_minimal_elf(path, 0x05000200u) != 0) return 2;
    }
    size_t provider_count = 0;
    DynLibFunction *provider_symbols = titan_platform_base_symbols(&provider_count);
    fprintf(stderr, "native-loader provider table: ptr=%p count=%zu\n",
            (void *)provider_symbols, provider_count);
    if (!provider_symbols || provider_count != 605u || provider_count > 640u) return 30;
    int loader_result = titan_native_loader_init_clash_royale_platform(&loader, dir);
    if (loader_result != 0) {
        fprintf(stderr, "constructor-deferred provider loader failed (rc=%d)\n",
                loader_result);
        return 3;
    }
    if (loader.module_count != 7 || loader.initialized != 1) return 4;
    for (size_t i = 0; i < 7; ++i) {
        if (!loader.modules[i].loaded || loader.modules[i].constructors_ran ||
            strcmp(loader.modules[i].soname, expected[i]) != 0) return 5;
    }
    if (g_constructor_calls != 0) return 6;
    if (loader.modules[0].arm_exidx_count != 2 ||
        loader.modules[0].arm_exidx != (const uint32_t *)((uintptr_t)loader.modules[0].mapping + 0x2100u)) return 19;
    {
        int count = 0;
        const uint32_t *exidx = titan_native_loader_dl_unwind_find_exidx(
            &loader, (const void *)((uintptr_t)loader.modules[0].mapping + 0x1100u), &count);
        if (exidx != loader.modules[0].arm_exidx || count != 2) return 20;
        TitanGuestDlInfo info;
        if (!titan_native_loader_dladdr(&loader,
            (const void *)((uintptr_t)loader.modules[0].mapping + 0x1100u), &info) ||
            strcmp(info.dli_fname, "libc++_shared.so") != 0 ||
            info.dli_fbase != loader.modules[0].mapping ||
            !info.dli_sname || strcmp(info.dli_sname, "test_export") != 0 ||
            info.dli_saddr != (void *)((uintptr_t)loader.modules[0].mapping + 0x1100u)) return 21;
    }
    {
        size_t count = 0;
        DynLibFunction *symbols = titan_platform_base_symbols(&count);
        GuestDlopen open_fn = NULL; GuestDlsym sym_fn = NULL;
        GuestDlclose close_fn = NULL; GuestDlerror error_fn = NULL;
        GuestDladdr addr_fn = NULL; GuestExidx exidx_fn = NULL;
        for (size_t i = 0; i < count; ++i) {
            if (!strcmp(symbols[i].symbol, "dlopen")) open_fn = (GuestDlopen)symbols[i].func;
            if (!strcmp(symbols[i].symbol, "dlsym")) sym_fn = (GuestDlsym)symbols[i].func;
            if (!strcmp(symbols[i].symbol, "dlclose")) close_fn = (GuestDlclose)symbols[i].func;
            if (!strcmp(symbols[i].symbol, "dlerror")) error_fn = (GuestDlerror)symbols[i].func;
            if (!strcmp(symbols[i].symbol, "dladdr")) addr_fn = (GuestDladdr)symbols[i].func;
            if (!strcmp(symbols[i].symbol, "dl_unwind_find_exidx")) exidx_fn = (GuestExidx)symbols[i].func;
        }
        if (!open_fn || !sym_fn || !close_fn || !error_fn || !addr_fn || !exidx_fn) return 10;
        TitanGuestDlInfo guest_info;
        const void *pc = (const void *)((uintptr_t)loader.modules[0].mapping + 0x1100u);
        int exidx_count = 0;
        if (!addr_fn(pc, &guest_info) || strcmp(guest_info.dli_fname, "libc++_shared.so") != 0) return 22;
        if (exidx_fn(pc, &exidx_count) != loader.modules[0].arm_exidx || exidx_count != 2) return 23;
        void *handle = open_fn("libc++_shared.so", RTLD_NOW);
        if (!handle) return 11;
        if (!sym_fn(handle, "memcpy")) return 12;
        if (sym_fn(handle, "symbol_that_does_not_exist")) return 13;
        if (!error_fn()) return 14;
        if (error_fn() != NULL) return 15;
        if (close_fn(handle) != 0) return 16;
        if (open_fn("libnot-loaded.so", RTLD_NOW) != NULL) return 17;
        if (!error_fn()) return 18;
    }

    {
        size_t count = 0;
        DynLibFunction *symbols = titan_platform_base_symbols(&count);
        typedef void (TITAN_GUEST_ABI *GuestMemFn)(void *, const void *, size_t);
        typedef void (TITAN_GUEST_ABI *GuestSetFn)(void *, size_t, int);
        typedef char *(TITAN_GUEST_ABI *GuestStrdupFn)(const char *);
        typedef int (TITAN_GUEST_ABI *GuestCompareFn)(const void *, const void *);
        typedef void (TITAN_GUEST_ABI *GuestQsortFn)(void *, size_t, size_t, GuestCompareFn);
        typedef void *(TITAN_GUEST_ABI *GuestBsearchFn)(const void *, const void *,
                                                         size_t, size_t, GuestCompareFn);
        typedef float (TITAN_GUEST_ABI *GuestAcosfFn)(float);
        GuestMemFn aeabi_memcpy8 = NULL, aeabi_memmove8 = NULL;
        GuestSetFn aeabi_memset4 = NULL;
        GuestStrdupFn guest_strdup = NULL;
        GuestQsortFn guest_qsort = NULL;
        GuestBsearchFn guest_bsearch = NULL;
        GuestAcosfFn guest_acosf = NULL;
        uint32_t *guest_guard = NULL;
        if (!symbols || count != 602u || count > 640u) return 30;
        for (size_t i = 0; i < count; ++i) {
            if (!strcmp(symbols[i].symbol, "__aeabi_memcpy8"))
                aeabi_memcpy8 = (GuestMemFn)symbols[i].func;
            if (!strcmp(symbols[i].symbol, "__aeabi_memmove8"))
                aeabi_memmove8 = (GuestMemFn)symbols[i].func;
            if (!strcmp(symbols[i].symbol, "__aeabi_memset4"))
                aeabi_memset4 = (GuestSetFn)symbols[i].func;
            if (!strcmp(symbols[i].symbol, "strdup"))
                guest_strdup = (GuestStrdupFn)symbols[i].func;
            if (!strcmp(symbols[i].symbol, "qsort"))
                guest_qsort = (GuestQsortFn)symbols[i].func;
            if (!strcmp(symbols[i].symbol, "bsearch"))
                guest_bsearch = (GuestBsearchFn)symbols[i].func;
            if (!strcmp(symbols[i].symbol, "acosf"))
                guest_acosf = (GuestAcosfFn)symbols[i].func;
            if (!strcmp(symbols[i].symbol, "__stack_chk_guard"))
                guest_guard = (uint32_t *)symbols[i].func;
        }
        if (!aeabi_memcpy8 || !aeabi_memmove8 || !aeabi_memset4 ||
            !guest_strdup || !guest_qsort || !guest_bsearch || !guest_acosf ||
            !guest_guard || *guest_guard == 0 || (*guest_guard & 0xffu) != 0) return 31;
        {
            const char source[] = "guest-abi";
            char copy[sizeof(source)] = {0};
            aeabi_memcpy8(copy, source, sizeof(source));
            if (strcmp(copy, source) != 0) return 32;
            aeabi_memmove8(copy + 1, copy, sizeof(source) - 1u);
            if (copy[1] != 'g') return 33;
            aeabi_memset4(copy, sizeof(copy), 0);
            if (copy[0] != '\0') return 34;
        }
        {
            char *copy = guest_strdup("Titan-696");
            int values[] = {9, 1, 7, 3, 2};
            int key = 7;
            if (!copy || strcmp(copy, "Titan-696") != 0) return 35;
            free(copy);
            guest_qsort(values, sizeof(values)/sizeof(values[0]), sizeof(values[0]),
                        titan_test_compare_ints);
            if (values[0] != 1 || values[4] != 9 ||
                guest_bsearch(&key, values, sizeof(values)/sizeof(values[0]),
                              sizeof(values[0]), titan_test_compare_ints) == NULL) return 36;
        }
        if (fabsf(guest_acosf(1.0f)) > 0.0001f) return 37;
    }

    titan_native_loader_dispose(&loader);
    {
        char bad_path[512];
        snprintf(bad_path, sizeof(bad_path), "%s/%s", dir, "libfmod.so");
        if (write_minimal_elf(bad_path, 0x05000400u) != 0) return 7;
        g_so_load_calls = 0;
        if (titan_native_loader_init_clash_royale(&loader, &base, 1, dir) == 0)
            return 8;
        if (g_so_load_calls != 1 || g_constructor_calls != 0) return 9;
    }
    for (size_t i = 0; i < 7; ++i) {
        char path[512];
        snprintf(path, sizeof(path), "%s/%s", dir, expected[i]);
        unlink(path);
    }
    rmdir(dir);
    puts("Clash Royale provider order, soft-ABI gate and deferred-constructor test: PASS");
    return 0;
}