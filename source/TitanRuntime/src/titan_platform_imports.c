#define _GNU_SOURCE
#define _FILE_OFFSET_BITS 64
#include "titan_platform_imports.h"
#include "titan_abi_bridge.h"
#include "titan_guest_fs.h"
#include "titan_guest_pthread.h"
#include "titan_guest_zlib.h"
#include "titan_guest_properties.h"
#include "titan_guest_assets.h"
#include "titan_guest_looper.h"
#include "titan_guest_fortify.h"
#include "titan_guest_stdio.h"
#include "titan_guest_locale.h"
#include "titan_guest_process.h"
#include "titan_guest_environment.h"
#include "titan_guest_signals.h"
#include "titan_guest_tls.h"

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
#include <sys/random.h>
#include <sys/syscall.h>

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
GUEST_RET(strdup, char *, (const char *s), (s))
GUEST_RET(strndup, char *, (const char *s, size_t n), (s,n))
GUEST_RET(memmem, void *, (const void *h, size_t hn, const void *n, size_t nn), (h,hn,n,nn))
GUEST_RET(strcasestr, char *, (const char *h, const char *n), (h,n))
GUEST_RET(strsep, char *, (char **s, const char *d), (s,d))
GUEST_RET(strtok_r, char *, (char *s, const char *d, char **save), (s,d,save))
GUEST_RET(wmemchr, wchar_t *, (const wchar_t *s, wchar_t c, size_t n), (s,c,n))
static pid_t TITAN_GUEST_ABI guest_gettid(void) {
#ifdef SYS_gettid
    return (pid_t)syscall(SYS_gettid);
#else
    errno = ENOSYS;
    return (pid_t)-1;
#endif
}
typedef int (TITAN_GUEST_ABI *TitanGuestCompareFn)(const void *, const void *);
static _Thread_local TitanGuestCompareFn g_guest_compare_callback;
static size_t TITAN_GUEST_ABI guest___ctype_get_mb_cur_max(void) {
    return titan_guest_locale_mb_cur_max();
}
static int titan_host_compare_trampoline(const void *a, const void *b) {
    TitanGuestCompareFn callback = g_guest_compare_callback;
    return callback ? callback(a, b) : 0;
}
static void TITAN_GUEST_ABI guest_qsort(void *base, size_t n, size_t width,
                                        TitanGuestCompareFn compare) {
    TitanGuestCompareFn previous;
    if (!compare) { errno = EINVAL; return; }
    previous = g_guest_compare_callback;
    g_guest_compare_callback = compare;
    qsort(base, n, width, titan_host_compare_trampoline);
    g_guest_compare_callback = previous;
}
static void *TITAN_GUEST_ABI guest_bsearch(const void *key, const void *base,
                                           size_t n, size_t width,
                                           TitanGuestCompareFn compare) {
    TitanGuestCompareFn previous;
    void *result;
    if (!compare) { errno = EINVAL; return NULL; }
    previous = g_guest_compare_callback;
    g_guest_compare_callback = compare;
    result = bsearch(key, base, n, width, titan_host_compare_trampoline);
    g_guest_compare_callback = previous;
    return result;
}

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
/* sched_yield is supplied by the guest pthread provider. */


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
GUEST_RET(acosf, float, (float x), (x))
GUEST_RET(acosh, double, (double x), (x))
GUEST_RET(asinh, double, (double x), (x))
GUEST_RET(atanh, double, (double x), (x))
GUEST_RET(cbrt, double, (double x), (x))
GUEST_RET(cbrtf, float, (float x), (x))
GUEST_RET(erff, float, (float x), (x))
GUEST_RET(exp2, double, (double x), (x))
GUEST_RET(fabsf, float, (float x), (x))
GUEST_RET(fma, double, (double x, double y, double z), (x,y,z))
GUEST_RET(fmax, double, (double x, double y), (x,y))
GUEST_RET(hypot, double, (double x, double y), (x,y))
GUEST_RET(ilogbf, int, (float x), (x))
GUEST_RET(llround, long long, (double x), (x))
GUEST_RET(modf, double, (double x, double *iptr), (x,iptr))
GUEST_RET(modff, float, (float x, float *iptr), (x,iptr))
GUEST_RET(nextafterf, float, (float x, float y), (x,y))
GUEST_RET(remainder, double, (double x, double y), (x,y))
GUEST_RET(rintf, float, (float x), (x))
GUEST_RET(scalbnf, float, (float x, int n), (x,n))
GUEST_RET(sqrtf, float, (float x), (x))
GUEST_RET(trunc, double, (double x), (x))
GUEST_RET(truncf, float, (float x), (x))
GUEST_VOID(sincos, (double x, double *s, double *c), (x,s,c))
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
static void TITAN_GUEST_ABI guest_aeabi_memcpy8(void *d, const void *s, size_t n) {
    guest_aeabi_memcpy(d, s, n);
}
static void TITAN_GUEST_ABI guest_aeabi_memmove8(void *d, const void *s, size_t n) {
    guest_aeabi_memmove(d, s, n);
}
/* __aeabi_memset uses (destination, length, byte), unlike memset. */
static void TITAN_GUEST_ABI guest_aeabi_memset(void *d, size_t n, int value) {
    volatile unsigned char *p = (volatile unsigned char *)d;
    while (n--) *p++ = (unsigned char)value;
}
static void TITAN_GUEST_ABI guest_aeabi_memset4(void *d, size_t n, int value) {
    guest_aeabi_memset(d, n, value);
}
static void TITAN_GUEST_ABI guest_aeabi_memset8(void *d, size_t n, int value) {
    guest_aeabi_memset(d, n, value);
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
static int TITAN_GUEST_ABI guest_android_log_vprint(int priority,
                                                        const char *tag,
                                                        const char *format,
                                                        va_list arguments) {
    char buffer[4096];
    va_list copy;
    va_copy(copy, arguments);
    int length = vsnprintf(buffer, sizeof(buffer), format ? format : "", copy);
    va_end(copy);
    if (length < 0) return -1;
    return guest_android_log_write(priority, tag, buffer);
}

static int *TITAN_GUEST_ABI guest_android_errno(void) {
    return titan_guest_tls_errno_location();
}
typedef struct TitanGuestTlsIndex {
    uint32_t module;
    uint32_t offset;
} TitanGuestTlsIndex;
static void *TITAN_GUEST_ABI guest_tls_get_addr(const TitanGuestTlsIndex *index) {
    if (!index || !index->module) { errno = EINVAL; return NULL; }
    return titan_guest_tls_get_dynamic_addr(index->module, index->offset);
}

#define ENTRY(name) { (char *)#name, (uintptr_t)&guest_##name }
static uint32_t g_guest_stack_chk_guard;

static void initialize_guest_stack_chk_guard(void) {
    uint32_t guard = 0;
    if (getrandom(&guard, sizeof(guard), GRND_NONBLOCK) != (ssize_t)sizeof(guard)) {
        struct timespec ts = {0, 0};
        (void)clock_gettime(CLOCK_MONOTONIC, &ts);
        guard = (uint32_t)(uintptr_t)&g_guest_stack_chk_guard ^
                (uint32_t)ts.tv_nsec ^ (uint32_t)ts.tv_sec ^ 0xa5c39e71u;
    }
    guard &= 0xffffff00u;
    if (guard == 0) guard = 0x6d4a2b00u;
    g_guest_stack_chk_guard = guard;
}

static DynLibFunction k_base_symbols[] = {
    ENTRY(memchr), ENTRY(memcmp), ENTRY(memcpy), ENTRY(memmove), ENTRY(memset),
    ENTRY(strcasecmp), ENTRY(strcat), ENTRY(strchr), ENTRY(strcmp), ENTRY(strcpy),
    ENTRY(strcspn), ENTRY(strerror), ENTRY(strlen), ENTRY(strncasecmp),
    ENTRY(strncat), ENTRY(strncmp), ENTRY(strncpy), ENTRY(strnlen), ENTRY(strrchr),
    ENTRY(strspn), ENTRY(strstr), ENTRY(wmemchr),
    ENTRY(strdup), ENTRY(strndup), ENTRY(memmem), ENTRY(strcasestr),
    ENTRY(strsep), ENTRY(strtok_r), ENTRY(gettid), ENTRY(__ctype_get_mb_cur_max),
    ENTRY(qsort), ENTRY(bsearch),
    ENTRY(malloc), ENTRY(calloc), ENTRY(realloc), ENTRY(free), ENTRY(posix_memalign),
    ENTRY(atoi), ENTRY(atof), ENTRY(atoll), ENTRY(strtod), ENTRY(strtof),
    ENTRY(strtol), ENTRY(strtoll), ENTRY(strtoul),
    ENTRY(time), ENTRY(difftime),
    ENTRY(rand), ENTRY(srand), ENTRY(getpid), ENTRY(getuid), ENTRY(getgid),
    ENTRY(geteuid), ENTRY(getegid), ENTRY(clock_gettime), ENTRY(gettimeofday),
    ENTRY(nanosleep),
    ENTRY(acos), ENTRY(asin), ENTRY(atan), ENTRY(atan2), ENTRY(ceil), ENTRY(cos),
    ENTRY(cosh), ENTRY(exp), ENTRY(fabs), ENTRY(floor), ENTRY(fmod), ENTRY(ldexp),
    ENTRY(log), ENTRY(log10), ENTRY(log2), ENTRY(pow), ENTRY(round), ENTRY(sin),
    ENTRY(sinh), ENTRY(sqrt), ENTRY(tan), ENTRY(tanh),
    ENTRY(asinf), ENTRY(atan2f), ENTRY(atanf), ENTRY(ceilf), ENTRY(cosf),
    ENTRY(exp2f), ENTRY(expf), ENTRY(floorf), ENTRY(fmaf), ENTRY(fmaxf),
    ENTRY(fminf), ENTRY(fmodf), ENTRY(hypotf), ENTRY(ldexpf), ENTRY(logf),
    ENTRY(lroundf), ENTRY(powf), ENTRY(roundf), ENTRY(sinf), ENTRY(sincosf),
    ENTRY(tanf), ENTRY(tanhf),
    ENTRY(acosf), ENTRY(acosh), ENTRY(asinh), ENTRY(atanh),
    ENTRY(cbrt), ENTRY(cbrtf), ENTRY(erff), ENTRY(exp2), ENTRY(fabsf),
    ENTRY(fma), ENTRY(fmax), ENTRY(hypot), ENTRY(ilogbf), ENTRY(llround),
    ENTRY(modf), ENTRY(modff), ENTRY(nextafterf), ENTRY(remainder),
    ENTRY(rintf), ENTRY(scalbnf), ENTRY(sincos), ENTRY(sqrtf),
    ENTRY(trunc), ENTRY(truncf),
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
    { (char *)"__stack_chk_guard", (uintptr_t)&g_guest_stack_chk_guard },
    { (char *)"__aeabi_memclr", (uintptr_t)&guest_aeabi_memclr },
    { (char *)"__aeabi_memclr4", (uintptr_t)&guest_aeabi_memclr4 },
    { (char *)"__aeabi_memclr8", (uintptr_t)&guest_aeabi_memclr8 },
    { (char *)"__aeabi_memcpy", (uintptr_t)&guest_aeabi_memcpy },
    { (char *)"__aeabi_memcpy4", (uintptr_t)&guest_aeabi_memcpy4 },
    { (char *)"__aeabi_memmove", (uintptr_t)&guest_aeabi_memmove },
    { (char *)"__aeabi_memmove4", (uintptr_t)&guest_aeabi_memmove4 },
    { (char *)"__aeabi_memset", (uintptr_t)&guest_aeabi_memset },
    { (char *)"__aeabi_memcpy8", (uintptr_t)&guest_aeabi_memcpy8 },
    { (char *)"__aeabi_memmove8", (uintptr_t)&guest_aeabi_memmove8 },
    { (char *)"__aeabi_memset4", (uintptr_t)&guest_aeabi_memset4 },
    { (char *)"__aeabi_memset8", (uintptr_t)&guest_aeabi_memset8 },
    { (char *)"__android_log_write", (uintptr_t)&guest_android_log_write },
    { (char *)"__android_log_print", (uintptr_t)&guest_android_log_print },
    { (char *)"__android_log_vprint", (uintptr_t)&guest_android_log_vprint },
    { (char *)"__errno", (uintptr_t)&guest_android_errno },
    { (char *)"__tls_get_addr", (uintptr_t)&guest_tls_get_addr }
};

#define TITAN_PLATFORM_MAX_SYMBOLS 640
static DynLibFunction k_all_symbols[TITAN_PLATFORM_MAX_SYMBOLS];
static size_t g_all_symbol_count;
static int g_symbol_table_failed;
static atomic_flag g_symbol_table_lock = ATOMIC_FLAG_INIT;

static int platform_symbols_are_unique(const DynLibFunction *symbols,
                                       size_t count) {
    if (!symbols || count == 0 || count > TITAN_PLATFORM_MAX_SYMBOLS) return 0;
    for (size_t i = 0; i < count; ++i) {
        if (!symbols[i].symbol || !symbols[i].symbol[0] || symbols[i].func == 0)
            return 0;
        for (size_t j = 0; j < i; ++j) {
            if (strcmp(symbols[i].symbol, symbols[j].symbol) == 0)
                return 0;
        }
    }
    return 1;
}

DynLibFunction *titan_platform_base_symbols(size_t *count) {
    while (atomic_flag_test_and_set_explicit(&g_symbol_table_lock, memory_order_acquire)) {}
    if (count) *count = 0;
    if (g_all_symbol_count == 0 && !g_symbol_table_failed) {
        initialize_guest_stack_chk_guard();
        size_t base_count = sizeof(k_base_symbols) / sizeof(k_base_symbols[0]);
        if (base_count == 0 || base_count > TITAN_PLATFORM_MAX_SYMBOLS) {
            g_symbol_table_failed = 1;
        } else {
            memcpy(k_all_symbols, k_base_symbols, sizeof(k_base_symbols));
            g_all_symbol_count = base_count;
            size_t fs_added = titan_guest_fs_append_symbols(k_all_symbols,
                TITAN_PLATFORM_MAX_SYMBOLS, g_all_symbol_count);
            if (fs_added == 0 || fs_added > TITAN_PLATFORM_MAX_SYMBOLS - g_all_symbol_count) {
                g_symbol_table_failed = 1;
            } else {
                g_all_symbol_count += fs_added;
                size_t pthread_added = titan_guest_pthread_append_symbols(
                    k_all_symbols, TITAN_PLATFORM_MAX_SYMBOLS, g_all_symbol_count);
                if (pthread_added == 0 ||
                    pthread_added > TITAN_PLATFORM_MAX_SYMBOLS - g_all_symbol_count) {
                    g_symbol_table_failed = 1;
                } else {
                    g_all_symbol_count += pthread_added;
                    size_t zlib_added = titan_guest_zlib_append_symbols(
                        k_all_symbols, TITAN_PLATFORM_MAX_SYMBOLS, g_all_symbol_count);
                    if (zlib_added > TITAN_PLATFORM_MAX_SYMBOLS - g_all_symbol_count) {
                        g_symbol_table_failed = 1;
                    } else {
                        /* A mismatched host zlib is omitted, leaving its imports
                         * unresolved so the native loader fails closed. */
                        g_all_symbol_count += zlib_added;
                        size_t property_added = titan_guest_properties_append_symbols(
                            k_all_symbols, TITAN_PLATFORM_MAX_SYMBOLS, g_all_symbol_count);
                        if (property_added != 2u ||
                            property_added > TITAN_PLATFORM_MAX_SYMBOLS - g_all_symbol_count) {
                            g_symbol_table_failed = 1;
                        } else {
                            g_all_symbol_count += property_added;
                            size_t assets_added = titan_guest_assets_append_symbols(
                                k_all_symbols, TITAN_PLATFORM_MAX_SYMBOLS, g_all_symbol_count);
                            if (assets_added != 11u ||
                                assets_added > TITAN_PLATFORM_MAX_SYMBOLS - g_all_symbol_count) {
                                g_symbol_table_failed = 1;
                            } else {
                                g_all_symbol_count += assets_added;
                                size_t looper_added = titan_guest_looper_append_symbols(
                                    k_all_symbols, TITAN_PLATFORM_MAX_SYMBOLS, g_all_symbol_count);
                                if (looper_added != 8u ||
                                    looper_added > TITAN_PLATFORM_MAX_SYMBOLS - g_all_symbol_count) {
                                    g_symbol_table_failed = 1;
                                } else {
                                    g_all_symbol_count += looper_added;
                                    size_t fortify_added = titan_guest_fortify_append_symbols(
                                        k_all_symbols, TITAN_PLATFORM_MAX_SYMBOLS, g_all_symbol_count);
                                    if (fortify_added != 8u ||
                                        fortify_added > TITAN_PLATFORM_MAX_SYMBOLS - g_all_symbol_count) {
                                        g_symbol_table_failed = 1;
                                    } else {
                                        g_all_symbol_count += fortify_added;
                                        size_t stdio_added = titan_guest_stdio_append_symbols(
                                            k_all_symbols, TITAN_PLATFORM_MAX_SYMBOLS, g_all_symbol_count);
                                        if (stdio_added != 41u ||
                                            stdio_added > TITAN_PLATFORM_MAX_SYMBOLS - g_all_symbol_count) {
                                            g_symbol_table_failed = 1;
                                        } else {
                                            g_all_symbol_count += stdio_added;
                                            size_t locale_added = titan_guest_locale_append_symbols(
                                                k_all_symbols, TITAN_PLATFORM_MAX_SYMBOLS, g_all_symbol_count);
                                            if (locale_added != 44u ||
                                                locale_added > TITAN_PLATFORM_MAX_SYMBOLS - g_all_symbol_count) {
                                                g_symbol_table_failed = 1;
                                            } else {
                                                g_all_symbol_count += locale_added;
                                                size_t process_added = titan_guest_process_append_symbols(
                                                    k_all_symbols, TITAN_PLATFORM_MAX_SYMBOLS, g_all_symbol_count);
                                                if (process_added != 29u ||
                                                    process_added > TITAN_PLATFORM_MAX_SYMBOLS - g_all_symbol_count) {
                                                    g_symbol_table_failed = 1;
                                                } else {
                                                    g_all_symbol_count += process_added;
                                                    size_t environment_added = titan_guest_environment_append_symbols(
                                                        k_all_symbols, TITAN_PLATFORM_MAX_SYMBOLS, g_all_symbol_count);
                                                    if (environment_added != 6u ||
                                                        environment_added > TITAN_PLATFORM_MAX_SYMBOLS - g_all_symbol_count) {
                                                        g_symbol_table_failed = 1;
                                                    } else {
                                                        g_all_symbol_count += environment_added;
                                                        size_t signals_added = titan_guest_signals_append_symbols(
                                                            k_all_symbols, TITAN_PLATFORM_MAX_SYMBOLS, g_all_symbol_count);
                                                        if (signals_added != 30u ||
                                                            signals_added > TITAN_PLATFORM_MAX_SYMBOLS - g_all_symbol_count) {
                                                            g_symbol_table_failed = 1;
                                                        } else {
                                                            g_all_symbol_count += signals_added;
                                                            if (!platform_symbols_are_unique(k_all_symbols, g_all_symbol_count))
                                                                g_symbol_table_failed = 1;
                                                        }
                                                    }
                                                }
                                            }
                                        }
                                    }
                                }
                            }
                        }
                    }
                }
            }
        }
        if (g_symbol_table_failed) g_all_symbol_count = 0;
    }
    DynLibFunction *result = NULL;
    if (!g_symbol_table_failed && g_all_symbol_count != 0) {
        if (count) *count = g_all_symbol_count;
        result = k_all_symbols;
    }
    atomic_flag_clear_explicit(&g_symbol_table_lock, memory_order_release);
    return result;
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
    if (!out_symbols || !out_count) return -1;
    *out_symbols = NULL;
    *out_count = 0;
    if (additional_count && !additional) return -1;
    size_t base_count = titan_platform_base_symbol_count();
    DynLibFunction *base = titan_platform_base_symbols(NULL);
    if (!base || base_count == 0 ||
        base_count > SIZE_MAX - additional_count ||
        base_count + additional_count > SIZE_MAX / sizeof(DynLibFunction))
        return -1;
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
    return "Implemented guest-PCS libc memory/string/byte search, allocation, "
           "qsort/bsearch, conversions, additional scalar libm, ARM EABI memory "
           "helpers, randomized stack guard, checked memory/string fortify, "
           "time/random, Android log write/print/vprint, bounded Bionic system-property "
           "get/find, errno, sandboxed virtual-FD filesystem subset, Bionic pthread "
           "mutex/condition/thread/once/TLS subset, zlib streaming/compression, and "
           "APK ZIP-backed NDK AAssetManager/AAsset read/seek/buffer/file-descriptor APIs, "
           "per-thread ALooper epoll/eventfd poll, wake, callback and guest-FD APIs, "
           "and Bionic fortified formatting/string/read/write/openat checks. "
           "The AssetManager jobject must be explicitly bound by the future JNI bridge. "
           "Remaining stdio/Bionic FILE ABI, locale state, process/signal APIs, "
           "ANativeWindow, Android bitmap, and EGL/GLES remain unresolved.";
}