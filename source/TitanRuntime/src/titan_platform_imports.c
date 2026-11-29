#define _GNU_SOURCE
#define _FILE_OFFSET_BITS 64
#include "titan_platform_imports.h"
#include "titan_abi_bridge.h"

#include <errno.h>
#include <locale.h>
#include <math.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <time.h>
#include <unistd.h>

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
GUEST_RET(bsearch, void *, (const void *k, const void *b, size_t n, size_t z,
                            int (*cmp)(const void *, const void *)), (k,b,n,z,cmp))
GUEST_VOID(qsort, (void *b, size_t n, size_t z,
                   int (*cmp)(const void *, const void *)), (b,n,z,cmp))

GUEST_RET(read, ssize_t, (int fd, void *b, size_t n), (fd,b,n))
GUEST_RET(write, ssize_t, (int fd, const void *b, size_t n), (fd,b,n))
GUEST_RET(close, int, (int fd), (fd))
GUEST_RET(access, int, (const char *p, int m), (p,m))
GUEST_RET(unlink, int, (const char *p), (p))
GUEST_RET(rename, int, (const char *a, const char *b), (a,b))
GUEST_RET(rmdir, int, (const char *p), (p))
GUEST_RET(getcwd, char *, (char *b, size_t n), (b,n))
GUEST_RET(time, time_t, (time_t *t), (t))
GUEST_RET(difftime, double, (time_t a, time_t b), (a,b))
GUEST_RET(rand, int, (void), ())
GUEST_VOID(srand, (unsigned int s), (s))
GUEST_RET(getpid, pid_t, (void), ())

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

static int TITAN_GUEST_ABI guest_android_log_write(int priority,
                                                    const char *tag,
                                                    const char *message) {
    static const char *const levels[] = {"U","U","D","I","W","E","F"};
    const char *level = (priority >= 0 && priority < 7) ? levels[priority] : "?";
    return fprintf(stderr, "[Android/%s] %s: %s\n", level,
                   tag ? tag : "?", message ? message : "") < 0 ? -1 : 0;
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
    ENTRY(strtol), ENTRY(strtoll), ENTRY(strtoul), ENTRY(bsearch), ENTRY(qsort),
    ENTRY(read), ENTRY(write), ENTRY(close), ENTRY(access), ENTRY(unlink),
    ENTRY(rename), ENTRY(rmdir), ENTRY(getcwd), ENTRY(time), ENTRY(difftime),
    ENTRY(rand), ENTRY(srand), ENTRY(getpid),
    ENTRY(acos), ENTRY(asin), ENTRY(atan), ENTRY(atan2), ENTRY(ceil), ENTRY(cos),
    ENTRY(cosh), ENTRY(exp), ENTRY(fabs), ENTRY(floor), ENTRY(fmod), ENTRY(ldexp),
    ENTRY(log), ENTRY(log10), ENTRY(log2), ENTRY(pow), ENTRY(round), ENTRY(sin),
    ENTRY(sinh), ENTRY(sqrt), ENTRY(tan), ENTRY(tanh),
    ENTRY(asinf), ENTRY(atan2f), ENTRY(atanf), ENTRY(ceilf), ENTRY(cosf),
    ENTRY(exp2f), ENTRY(expf), ENTRY(floorf), ENTRY(fmaf), ENTRY(fmaxf),
    ENTRY(fminf), ENTRY(fmodf), ENTRY(hypotf), ENTRY(ldexpf), ENTRY(logf),
    ENTRY(lroundf), ENTRY(powf), ENTRY(roundf), ENTRY(sinf), ENTRY(sincosf),
    ENTRY(tanf), ENTRY(tanhf),
    { (char *)"__android_log_write", (uintptr_t)&guest_android_log_write },
    { (char *)"__android_log_print", (uintptr_t)&guest_android_log_print },
    { (char *)"__errno", (uintptr_t)&guest_android_errno }
};

DynLibFunction *titan_platform_base_symbols(size_t *count) {
    if (count) *count = sizeof(k_base_symbols) / sizeof(k_base_symbols[0]);
    return k_base_symbols;
}
size_t titan_platform_base_symbol_count(void) {
    return sizeof(k_base_symbols) / sizeof(k_base_symbols[0]);
}
const char *titan_platform_imports_status(void) {
    return "Implemented guest-PCS libc memory/string, allocation, basic file I/O, "
           "time/random, libm scalar functions and Android log write/print. "
           "pthread, dlopen/dlsym, Android assets/windows, Bionic-specific TLS/"
           "fortify, and EGL/GLES remain intentionally unresolved.";
}
