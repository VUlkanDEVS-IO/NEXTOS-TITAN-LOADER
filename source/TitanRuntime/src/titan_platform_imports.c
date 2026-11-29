#define _GNU_SOURCE
#define _FILE_OFFSET_BITS 64
#include "titan_platform_imports.h"
#include "titan_abi_bridge.h"
#include "titan_guest_fs.h"
#include "titan_guest_pthread.h"

#include <errno.h>
#include <dlfcn.h>
#include <fcntl.h>
#include <locale.h>
#include <math.h>
#include <stdarg.h>
#include <stdatomic.h>
#include <sched.h>
#include <sys/time.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <time.h>
#include <unistd.h>
#include <wchar.h>

static void *g_dl_opaque;
static TitanHostDlOpen g_dl_open;
static TitanHostDlsym g_dl_sym;
static TitanHostDlClose g_dl_close;
static TitanHostDlAddr g_dl_addr;
static TitanHostDlUnwindFindExidx g_dl_exidx;
static _Thread_local char g_dl_error[256];
static void set_dl_error(const char *message) {
    if (!message) message = "Titan guest dynamic linker: operation failed";
    snprintf(g_dl_error, sizeof(g_dl_error), "%s", message);
}
void titan_platform_set_dl_addr_backend(TitanHostDlAddr addr_fn, TitanHostDlUnwindFindExidx exidx_fn) {
    g_dl_addr = addr_fn;
    g_dl_exidx = exidx_fn;
}
void titan_platform_set_dl_backend(void *opaque, TitanHostDlOpen open_fn,
                                   TitanHostDlsym sym_fn,
                                   TitanHostDlClose close_fn) {
    g_dl_opaque = opaque;
    g_dl_open = open_fn;
    g_dl_sym = sym_fn;
    g_dl_close = close_fn;
    g_dl_error[0] = '\0';
}
static void *TITAN_GUEST_ABI guest_dlopen(const char *name, int flags) {
    if (!g_dl_open) { set_dl_error("Titan guest dlopen backend is not attached"); return NULL; }
    void *handle = g_dl_open(g_dl_opaque, name, flags);
    if (!handle) set_dl_error("Titan guest dlopen: library is not already mapped");
    else g_dl_error[0] = '\0';
    return handle;
}
static void *TITAN_GUEST_ABI guest_dlsym(void *handle, const char *symbol) {
    if (!g_dl_sym || !symbol) { set_dl_error("Titan guest dlsym: invalid request"); return NULL; }
    uintptr_t address = g_dl_sym(g_dl_opaque, handle, symbol);
    if (!address) set_dl_error("Titan guest dlsym: symbol not found in mapped guest scope");
    else g_dl_error[0] = '\0';
    return (void *)address;
}
static int TITAN_GUEST_ABI guest_dlclose(void *handle) {
    if (!g_dl_close) { set_dl_error("Titan guest dlclose backend is not attached"); return -1; }
    int result = g_dl_close(g_dl_opaque, handle);
    if (result != 0) set_dl_error("Titan guest dlclose: invalid handle");
    else g_dl_error[0] = '\0';
    return result;
}
static int TITAN_GUEST_ABI guest_dladdr(const void *address, TitanGuestDlInfo *info) {
    if (!g_dl_addr || !info) return 0;
    memset(info, 0, sizeof(*info));
    return g_dl_addr(g_dl_opaque, address, info);
}
static const uint32_t *TITAN_GUEST_ABI guest_dl_unwind_find_exidx(const void *pc, int *count) {
    if (!g_dl_exidx) { if (count) *count = 0; return NULL; }
    return g_dl_exidx(g_dl_opaque, pc, count);
}
static char *TITAN_GUEST_ABI guest_dlerror(void) {
    if (!g_dl_error[0]) return NULL;
    char *result = g_dl_error;
    g_dl_error[0] = '\0';
    return result;
}

/* Every exported function is a guest AAPCS entrypoint. Calls made from these
 * wrappers into the ARMHF host libc/libm use the compiler's normal host PCS. */
#define GUEST_RET(name, ret, params, args) \
    static ret TITAN_GUEST_ABI guest_##name params { return name args; }
#define GUEST_VOID(name, params, args) \
    static void TITAN_GUEST_ABI guest_##name params { name args; }

GUEST_RET(memchr, void *, (const void *p, int c, size_t n), (p,c,n))
GUEST_RET(memcmp, int, (const void *a, const void *b, size_t n), (a,b,n))
GUEST_RET(memcpy, void *, (void *d, const void *s, size_t n), (d,s,n))
GUEST_RET(memmove, void *, (void *d, const void *s, size_t n), (d,s,n))
GUEST_RET(memset, void *, (void *d, int c, size_t n), (d,c,n))
GUEST_RET(strcasecmp, int, (const char *a, const char *b), (a,b))
GUEST_RET(strcat, char *, (char *d, const char *s), (d,s))
GUEST_RET(strchr, char *, (const char *s, int c), (s,c))
GUEST_RET(strcmp, int, (const char *a, const char *b), (a,b))
GUEST_RET(strcpy, char *, (char *d, const char *s), (d,s))
GUEST_RET(strcspn, size_t, (const char *s, const char *reject), (s,reject))
GUEST_RET(strerror, char *, (int e), (e))
GUEST_RET(strlen, size_t, (const char *s), (s))
GUEST_RET(strncasecmp, int, (const char *a, const char *b, size_t n), (a,b,n))
GUEST_RET(strncat, char *, (char *d, const char *s, size_t n), (d,s,n))
GUEST_RET(strncmp, int, (const char *a, const char *b, size_t n), (a,b,n))
GUEST_RET(strncpy, char *, (char *d, const char *s, size_t n), (d,s,n))
GUEST_RET(strnlen, size_t, (const char *s, size_t n), (s,n))
GUEST_RET(strrchr, char *, (const char *s, int c), (s,c))
GUEST_RET(strspn, size_t, (const char *s, const char *accept), (s,accept))
GUEST_RET(strstr, char *, (const char *h, const char *n), (h,n))
GUEST_RET(wmemchr, wchar_t *, (const wchar_t *s, wchar_t c, size_t n), (s,c,n))

GUEST_RET(malloc, void *, (size_t n), (n))
GUEST_RET(calloc, void *, (size_t n, size_t s), (n,s))
GUEST_RET(realloc, void *, (void *p, size_t n), (p,n))
GUEST_VOID(free, (void *p), (p))
GUEST_RET(posix_memalign, int, (void **p, size_t a, size_t n), (p,a,n))

GUEST_RET(atoi, int, (const char *s), (s))
GUEST_RET(atof, double, (const char *s), (s))
GUEST_RET(atoll, long long, (const char *s), (s))
GUEST_RET(strtod, double, (const char *s, char **e), (s,e))
GUEST_RET(strtof, float, (const char *s, char **e), (s,e))
GUEST_RET(strtol, long, (const char *s, char **e, int b), (s,e,b))
GUEST_RET(strtoll, long long, (const char *s, char **e, int b), (s,e,b))
GUEST_RET(strtoul, unsigned long, (const char *s, char **e, int b), (s,e,b))

GUEST_RET(time, time_t, (time_t *t), (t))
GUEST_RET(difftime, double, (time_t a, time_t b), (a,b))
GUEST_RET(rand, int, (void), ())
GUEST_VOID(srand, (unsigned int s), (s))
GUEST_RET(getpid, pid_t, (void), ())
GUEST_RET(getuid, uid_t, (void), ())
GUEST_RET(getgid, gid_t, (void), ())
GUEST_RET(geteuid, uid_t, (void), ())
GUEST_RET(getegid, gid_t, (void), ())
GUEST_RET(clock_gettime, int, (clockid_t id, struct timespec *ts), (id,ts))
GUEST_RET(gettimeofday, int, (struct timeval *tv, void *tz), (tv,tz))
GUEST_RET(nanosleep, int, (const struct timespec *req, struct timespec *rem), (req,rem))
GUEST_RET(sched_yield, int, (void), ())


GUEST_RET(acos, double, (double x), (x))
GUEST_RET(asin, double, (double x), (x))
GUEST_RET(atan, double, (double x), (x))
GUEST_RET(atan2, double, (double y, double x), (y,x))
GUEST_RET(ceil, double, (double x), (x))
GUEST_RET(cos, double, (double x), (x))
GUEST_RET(cosh, double, (double x), (x))
GUEST_RET(exp, double, (double x), (x))
GUEST_RET(fabs, double, (double x), (x))
GUEST_RET(floor, double, (double x), (x))
GUEST_RET(fmod, double, (double x, double y), (x,y))
GUEST_RET(ldexp, double, (double x, int e), (x,e))
GUEST_RET(log, double, (double x), (x))
GUEST_RET(log10, double, (double x), (x))
GUEST_RET(log2, double, (double x), (x))
GUEST_RET(pow, double, (double x, double y), (x,y))
GUEST_RET(round, double, (double x), (x))
GUEST_RET(sin, double, (double x), (x))
GUEST_RET(sinh, double, (double x), (x))
GUEST_RET(sqrt, double, (double x), (x))
GUEST_RET(tan, double, (double x), (x))
GUEST_RET(tanh, double, (double x), (x))
GUEST_RET(asinf, float, (float x), (x))
GUEST_RET(atan2f, float, (float y, float x), (y,x))
GUEST_RET(atanf, float, (float x), (x))
GUEST_RET(ceilf, float, (float x), (x))
GUEST_RET(cosf, float, (float x), (x))
GUEST_RET(exp2f, float, (float x), (x))
GUEST_RET(expf, float, (float x), (x))
GUEST_RET(floorf, float, (float x), (x))
GUEST_RET(fmaf, float, (float x, float y, float z), (x,y,z))
GUEST_RET(fmaxf, float, (float x, float y), (x,y))
GUEST_RET(fminf, float, (float x, float y), (x,y))
GUEST_RET(fmodf, float, (float x, float y), (x,y))
GUEST_RET(hypotf, float, (float x, float y), (x,y))
GUEST_RET(ldexpf, float, (float x, int e), (x,e))
GUEST_RET(logf, float, (float x), (x))
GUEST_RET(lroundf, long, (float x), (x))
GUEST_RET(powf, float, (float x, float y), (x,y))
GUEST_RET(roundf, float, (float x), (x))
GUEST_RET(sinf, float, (float x), (x))
GUEST_RET(tanf, float, (float x), (x))
GUEST_RET(tanhf, float, (float x), (x))
static void TITAN_GUEST_ABI guest_sincosf(float x, float *s, float *c) {
    sincosf(x, s, c);
}

/* ARM EABI compiler helpers: argument order is part of the ABI.
 * These loops avoid compiler-generated calls back into the same helpers. */
static void TITAN_GUEST_ABI guest_aeabi_memclr(void *d, size_t n) {
    volatile unsigned char *p = (volatile unsigned char *)d;
    while (n--) *p++ = 0;
}
static void TITAN_GUEST_ABI guest_aeabi_memclr4(void *d, size_t n) {
    guest_aeabi_memclr(d, n);
}
static void TITAN_GUEST_ABI guest_aeabi_memclr8(void *d, size_t n) {
    guest_aeabi_memclr(d, n);
}
static void TITAN_GUEST_ABI guest_aeabi_memcpy(void *d, const void *s, size_t n) {
    volatile unsigned char *out = (volatile unsigned char *)d;
    const volatile unsigned char *in = (const volatile unsigned char *)s;
    while (n--) *out++ = *in++;
}
static void TITAN_GUEST_ABI guest_aeabi_memcpy4(void *d, const void *s, size_t n) {
    guest_aeabi_memcpy(d, s, n);
}
static void TITAN_GUEST_ABI guest_aeabi_memmove(void *d, const void *s, size_t n) {
    unsigned char *out = (unsigned char *)d;
    const unsigned char *in = (const unsigned char *)s;
    if ((uintptr_t)out < (uintptr_t)in) {
        for (size_t i = 0; i < n; ++i) out[i] = in[i];
    } else if ((uintptr_t)out > (uintptr_t)in) {
        while (n) { --n; out[n] = in[n]; }
    }
}
static void TITAN_GUEST_ABI guest_aeabi_memmove4(void *d, const void *s, size_t n) {
    guest_aeabi_memmove(d, s, n);
}
/* __aeabi_memset uses (destination, length, byte), unlike memset. */
static void TITAN_GUEST_ABI guest_aeabi_memset(void *d, size_t n, int value) {
    volatile unsigned char *p = (volatile unsigned char *)d;
    while (n--) *p++ = (unsigned char)value;
}

#define TITAN_CXA_MAX 256
typedef void (TITAN_GUEST_ABI *TitanCxaDestructor)(void *);
typedef struct TitanCxaEntry {
    TitanCxaDestructor destructor;
    void *argument;
    void *dso;
    int called;
} TitanCxaEntry;
static TitanCxaEntry g_cxa_entries[TITAN_CXA_MAX];
static size_t g_cxa_count;
static atomic_flag g_cxa_lock = ATOMIC_FLAG_INIT;
static void cxa_lock(void) {
    while (atomic_flag_test_and_set_explicit(&g_cxa_lock, memory_order_acquire)) {}
}
static void cxa_unlock(void) {
    atomic_flag_clear_explicit(&g_cxa_lock, memory_order_release);
}
static int TITAN_GUEST_ABI guest_cxa_atexit(TitanCxaDestructor fn,
                                            void *arg, void *dso) {
    if (!fn) return -1;
    cxa_lock();
    if (g_cxa_count == TITAN_CXA_MAX) { cxa_unlock(); return -1; }
    g_cxa_entries[g_cxa_count++] = (TitanCxaEntry){fn, arg, dso, 0};
    cxa_unlock();
    return 0;
}
static void TITAN_GUEST_ABI guest_cxa_finalize(void *dso) {
    for (;;) {
        TitanCxaDestructor fn = NULL;
        void *arg = NULL;
        cxa_lock();
        for (size_t i = g_cxa_count; i > 0; --i) {
            TitanCxaEntry *entry = &g_cxa_entries[i - 1];
            if (!entry->called && (!dso || entry->dso == dso)) {
                entry->called = 1;
                fn = entry->destructor;
                arg = entry->argument;
                break;
            }
        }
        cxa_unlock();
        if (!fn) break;
        fn(arg);
    }
}

/* Bionic fortify entrypoints: preserve the checked operation and abort on
 * an actual object-size violation instead of silently truncating. */
static void *TITAN_GUEST_ABI guest_memcpy_chk(void *d, const void *s,
                                              size_t n, size_t object_size) {
    if (n > object_size) abort();
    return memcpy(d, s, n);
}
static void *TITAN_GUEST_ABI guest_memmove_chk(void *d, const void *s,
                                               size_t n, size_t object_size) {
    if (n > object_size) abort();
    return memmove(d, s, n);
}
static void *TITAN_GUEST_ABI guest_memset_chk(void *d, int value,
                                              size_t n, size_t object_size) {
    if (n > object_size) abort();
    return memset(d, value, n);
}
static char *TITAN_GUEST_ABI guest_strcpy_chk(char *d, const char *s,
                                               size_t object_size) {
    size_t n = strlen(s) + 1;
    if (n > object_size) abort();
    return strcpy(d, s);
}
static char *TITAN_GUEST_ABI guest_strncpy_chk(char *d, const char *s,
                                                size_t n, size_t object_size) {
    if (n > object_size) abort();
    return strncpy(d, s, n);
}
static char *TITAN_GUEST_ABI guest_strcat_chk(char *d, const char *s,
                                               size_t object_size) {
    size_t used = strlen(d), added = strlen(s);
    if (used >= object_size || added >= object_size - used) abort();
    return strcat(d, s);
}
static size_t TITAN_GUEST_ABI guest_strlen_chk(const char *s,
                                                size_t object_size) {
    size_t n = strnlen(s, object_size);
    if (n == object_size) abort();
    return n;
}
static void TITAN_GUEST_ABI guest_stack_chk_fail(void) {
    abort();
}

static int TITAN_GUEST_ABI guest_android_log_write(int priority,
                                                    const char *tag,
                                                    const char *message) {
    const char *level = "?";
    switch (priority) {
        case 2: level = "V"; break;
        case 3: level = "D"; break;
        case 4: level = "I"; break;
        case 5: level = "W"; break;
        case 6: level = "E"; break;
        case 7: level = "F"; break;
        default: break;
    }
    return fprintf(stderr, "[Android/%s] %s: %s\n", level,
                   tag ? tag : "?", message ? message : "") < 0 ? -1 : 1;
}
static int TITAN_GUEST_ABI guest_android_log_print(int priority,
                                                    const char *tag,
                                                    const char *format, ...) {
    char buffer[1024];
    va_list ap;
    va_start(ap, format);
    int n = vsnprintf(buffer, sizeof(buffer), format ? format : "", ap);
    va_end(ap);
    if (n < 0) return -1;
    return guest_android_log_write(priority, tag, buffer);
}
static int *TITAN_GUEST_ABI guest_android_errno(void) {
    return __errno_location();
}

#define ENTRY(name) { (char *)#name, (uintptr_t)&guest_##name }
static DynLibFunction k_base_symbols[] = {
    ENTRY(memchr), ENTRY(memcmp), ENTRY(memcpy), ENTRY(memmove), ENTRY(memset),
    ENTRY(strcasecmp), ENTRY(strcat), ENTRY(strchr), ENTRY(strcmp), ENTRY(strcpy),
    ENTRY(strcspn), ENTRY(strerror), ENTRY(strlen), ENTRY(strncasecmp),
    ENTRY(strncat), ENTRY(strncmp), ENTRY(strncpy), ENTRY(strnlen), ENTRY(strrchr),
    ENTRY(strspn), ENTRY(strstr), ENTRY(wmemchr),
    ENTRY(malloc), ENTRY(calloc), ENTRY(realloc), ENTRY(free), ENTRY(posix_memalign),
    ENTRY(atoi), ENTRY(atof), ENTRY(atoll), ENTRY(strtod), ENTRY(strtof),
    ENTRY(strtol), ENTRY(strtoll), ENTRY(strtoul),
    ENTRY(time), ENTRY(difftime),
    ENTRY(rand), ENTRY(srand), ENTRY(getpid), ENTRY(getuid), ENTRY(getgid),
    ENTRY(geteuid), ENTRY(getegid), ENTRY(clock_gettime), ENTRY(gettimeofday),
    ENTRY(nanosleep), ENTRY(sched_yield),
    ENTRY(acos), ENTRY(asin), ENTRY(atan), ENTRY(atan2), ENTRY(ceil), ENTRY(cos),
    ENTRY(cosh), ENTRY(exp), ENTRY(fabs), ENTRY(floor), ENTRY(fmod), ENTRY(ldexp),
    ENTRY(log), ENTRY(log10), ENTRY(log2), ENTRY(pow), ENTRY(round), ENTRY(sin),
    ENTRY(sinh), ENTRY(sqrt), ENTRY(tan), ENTRY(tanh),
    ENTRY(asinf), ENTRY(atan2f), ENTRY(atanf), ENTRY(ceilf), ENTRY(cosf),
    ENTRY(exp2f), ENTRY(expf), ENTRY(floorf), ENTRY(fmaf), ENTRY(fmaxf),
    ENTRY(fminf), ENTRY(fmodf), ENTRY(hypotf), ENTRY(ldexpf), ENTRY(logf),
    ENTRY(lroundf), ENTRY(powf), ENTRY(roundf), ENTRY(sinf), ENTRY(sincosf),
    ENTRY(tanf), ENTRY(tanhf),
    { (char *)"dlopen", (uintptr_t)&guest_dlopen },
    { (char *)"dlsym", (uintptr_t)&guest_dlsym },
    { (char *)"dlclose", (uintptr_t)&guest_dlclose },
    { (char *)"dlerror", (uintptr_t)&guest_dlerror },
    { (char *)"dladdr", (uintptr_t)&guest_dladdr },
    { (char *)"dl_unwind_find_exidx", (uintptr_t)&guest_dl_unwind_find_exidx },
    { (char *)"__memcpy_chk", (uintptr_t)&guest_memcpy_chk },
    { (char *)"__memmove_chk", (uintptr_t)&guest_memmove_chk },
    { (char *)"__memset_chk", (uintptr_t)&guest_memset_chk },
    { (char *)"__strcpy_chk", (uintptr_t)&guest_strcpy_chk },
    { (char *)"__strncpy_chk", (uintptr_t)&guest_strncpy_chk },
    { (char *)"__strcat_chk", (uintptr_t)&guest_strcat_chk },
    { (char *)"__strlen_chk", (uintptr_t)&guest_strlen_chk },
    { (char *)"__stack_chk_fail", (uintptr_t)&guest_stack_chk_fail },
    { (char *)"__aeabi_memclr", (uintptr_t)&guest_aeabi_memclr },
    { (char *)"__aeabi_memclr4", (uintptr_t)&guest_aeabi_memclr4 },
    { (char *)"__aeabi_memclr8", (uintptr_t)&guest_aeabi_memclr8 },
    { (char *)"__aeabi_memcpy", (uintptr_t)&guest_aeabi_memcpy },
    { (char *)"__aeabi_memcpy4", (uintptr_t)&guest_aeabi_memcpy4 },
    { (char *)"__aeabi_memmove", (uintptr_t)&guest_aeabi_memmove },
    { (char *)"__aeabi_memmove4", (uintptr_t)&guest_aeabi_memmove4 },
    { (char *)"__aeabi_memset", (uintptr_t)&guest_aeabi_memset },
    { (char *)"__cxa_atexit", (uintptr_t)&guest_cxa_atexit },
    { (char *)"__cxa_finalize", (uintptr_t)&guest_cxa_finalize },
    { (char *)"__android_log_write", (uintptr_t)&guest_android_log_write },
    { (char *)"__android_log_print", (uintptr_t)&guest_android_log_print },
    { (char *)"__errno", (uintptr_t)&guest_android_errno }
};

#define TITAN_PLATFORM_MAX_SYMBOLS 256
static DynLibFunction k_all_symbols[TITAN_PLATFORM_MAX_SYMBOLS];
static size_t g_all_symbol_count;
static atomic_flag g_symbol_table_lock = ATOMIC_FLAG_INIT;
DynLibFunction *titan_platform_base_symbols(size_t *count) {
    while (atomic_flag_test_and_set_explicit(&g_symbol_table_lock, memory_order_acquire)) {}
    if (g_all_symbol_count == 0) {
        size_t base_count = sizeof(k_base_symbols) / sizeof(k_base_symbols[0]);
        memcpy(k_all_symbols, k_base_symbols, sizeof(k_base_symbols));
        g_all_symbol_count = base_count;
        size_t added = titan_guest_fs_append_symbols(k_all_symbols,
            TITAN_PLATFORM_MAX_SYMBOLS, g_all_symbol_count);
        g_all_symbol_count += added;
        size_t pthread_added = titan_guest_pthread_append_symbols(
            k_all_symbols, TITAN_PLATFORM_MAX_SYMBOLS, g_all_symbol_count);
        g_all_symbol_count += pthread_added;
    }
    if (count) *count = g_all_symbol_count;
    atomic_flag_clear_explicit(&g_symbol_table_lock, memory_order_release);
    return k_all_symbols;
}
size_t titan_platform_base_symbol_count(void) {
    size_t count = 0;
    (void)titan_platform_base_symbols(&count);
    return count;
}
int titan_platform_compose_symbols(const DynLibFunction *additional,
                                   size_t additional_count,
                                   DynLibFunction **out_symbols,
                                   size_t *out_count) {
    size_t base_count = titan_platform_base_symbol_count();
    DynLibFunction *base = titan_platform_base_symbols(NULL);
    if (!out_symbols || !out_count || (additional_count && !additional) ||
        base_count > SIZE_MAX - additional_count ||
        base_count + additional_count > SIZE_MAX / sizeof(DynLibFunction))
        return -1;
    *out_symbols = NULL;
    *out_count = 0;
    DynLibFunction *combined = (DynLibFunction *)malloc(
        sizeof(DynLibFunction) * (base_count + additional_count));
    if (!combined) return -1;
    memcpy(combined, base, sizeof(DynLibFunction) * base_count);
    for (size_t i = 0; i < additional_count; ++i) {
        if (!additional[i].symbol || !additional[i].symbol[0] ||
            additional[i].func == 0) {
            free(combined);
            return -2;
        }
        for (size_t j = 0; j < base_count + i; ++j) {
            if (strcmp(combined[j].symbol, additional[i].symbol) == 0) {
                free(combined);
                return -2;
            }
        }
        combined[base_count + i] = additional[i];
    }
    *out_symbols = combined;
    *out_count = base_count + additional_count;
    return 0;
}
void titan_platform_free_symbols(DynLibFunction *symbols) {
    free(symbols);
}
const char *titan_platform_imports_status(void) {
    return "Implemented guest-PCS libc memory/string, allocation, conversions, "
           "ARM EABI memory helpers, bounded C++ destructor registration, "
           "checked memory/string fortify, time/random, scalar libm, Android "
           "log write/print, errno, sandboxed virtual-FD filesystem subset, and "
           "Bionic pthread mutex/condition/thread/once/TLS subset. Remaining filesystem, "
           "advanced pthread features, full ARM EHABI unwinder, Android assets/windows, "
           "and EGL/GLES remain unresolved.";
}
