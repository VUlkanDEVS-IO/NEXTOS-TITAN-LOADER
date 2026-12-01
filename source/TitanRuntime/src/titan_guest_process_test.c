#define _GNU_SOURCE
#include "titan_guest_process.h"
#include "titan_abi_bridge.h"

#include <errno.h>
#include <math.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/auxv.h>
#include <sys/resource.h>
#include <sys/socket.h>
#include <syslog.h>
#include <sched.h>
#include <time.h>
#include <unistd.h>
#include <wchar.h>

typedef void (TITAN_GUEST_ABI *GuestOpenlog)(const char *, int, int);
typedef void (TITAN_GUEST_ABI *GuestCloselog)(void);
typedef void (TITAN_GUEST_ABI *GuestSyslog)(int, const char *, ...);
typedef void (TITAN_GUEST_ABI *GuestVsyslog)(int, const char *, va_list);
typedef void (TITAN_GUEST_ABI *GuestPerror)(const char *);
typedef int (TITAN_GUEST_ABI *GuestStrerrorR)(int, char *, size_t);
typedef char *(TITAN_GUEST_ABI *GuestGnuStrerrorR)(int, char *, size_t);
typedef unsigned long (TITAN_GUEST_ABI *GuestGetauxval)(unsigned long);
typedef void (TITAN_GUEST_ABI *GuestArc4randomBuf)(void *, size_t);
typedef uint32_t (TITAN_GUEST_ABI *GuestArc4randomUniform)(uint32_t);
typedef int (TITAN_GUEST_ABI *GuestCacheflush)(long, long, long);
typedef struct cmsghdr *(TITAN_GUEST_ABI *GuestCmsgNxthdr)(struct msghdr *, struct cmsghdr *);
typedef clock_t (TITAN_GUEST_ABI *GuestClock)(void);
typedef struct tm *(TITAN_GUEST_ABI *GuestGmtime)(const time_t *);
typedef struct tm *(TITAN_GUEST_ABI *GuestGmtimeR)(const time_t *, struct tm *);
typedef struct tm *(TITAN_GUEST_ABI *GuestLocaltime)(const time_t *);
typedef struct tm *(TITAN_GUEST_ABI *GuestLocaltimeR)(const time_t *, struct tm *);
typedef time_t (TITAN_GUEST_ABI *GuestMktime)(struct tm *);
typedef size_t (TITAN_GUEST_ABI *GuestStrftime)(char *, size_t, const char *, const struct tm *);
typedef void (TITAN_GUEST_ABI *GuestTzset)(void);
typedef unsigned int (TITAN_GUEST_ABI *GuestSleep)(unsigned int);
typedef int (TITAN_GUEST_ABI *GuestGetrusage)(int, struct rusage *);
typedef int (TITAN_GUEST_ABI *GuestSchedMin)(int);
typedef char *(TITAN_GUEST_ABI *GuestStrpbrk)(const char *, const char *);
typedef long double (TITAN_GUEST_ABI *GuestStrtold)(const char *, char **);
typedef unsigned long long (TITAN_GUEST_ABI *GuestStrtoull)(const char *, char **, int);
typedef int (TITAN_GUEST_ABI *GuestSwprintf)(wchar_t *, size_t, const wchar_t *, ...);
typedef float (TITAN_GUEST_ABI *GuestLog10f)(float);

static DynLibFunction *find_symbol(DynLibFunction *table, size_t count, const char *name) {
    for (size_t i = 0; i < count; ++i)
        if (table[i].symbol && strcmp(table[i].symbol, name) == 0) return &table[i];
    return NULL;
}
static void call_vsyslog(GuestVsyslog function, int priority, const char *format, ...) {
    va_list arguments;
    va_start(arguments, format);
    function(priority, format, arguments);
    va_end(arguments);
}

int main(void) {
    DynLibFunction table[29] = {{0}};
    if (titan_guest_process_append_symbols(table, 29u, 0u) != 29u) return 1;
#define FN(name, type) ((type)find_symbol(table, 29u, name)->func)
    GuestOpenlog openlog_guest = FN("openlog", GuestOpenlog);
    GuestCloselog closelog_guest = FN("closelog", GuestCloselog);
    GuestSyslog syslog_guest = FN("syslog", GuestSyslog);
    GuestVsyslog vsyslog_guest = FN("vsyslog", GuestVsyslog);
    GuestPerror perror_guest = FN("perror", GuestPerror);
    GuestStrerrorR strerror_r_guest = FN("strerror_r", GuestStrerrorR);
    GuestGnuStrerrorR gnu_strerror_r_guest = FN("__gnu_strerror_r", GuestGnuStrerrorR);
    GuestGetauxval getauxval_guest = FN("getauxval", GuestGetauxval);
    GuestArc4randomBuf arc4random_buf_guest = FN("arc4random_buf", GuestArc4randomBuf);
    GuestArc4randomUniform arc4random_uniform_guest = FN("arc4random_uniform", GuestArc4randomUniform);
    GuestCacheflush cacheflush_guest = FN("cacheflush", GuestCacheflush);
    GuestCmsgNxthdr cmsg_nxthdr_guest = FN("__cmsg_nxthdr", GuestCmsgNxthdr);
    GuestClock clock_guest = FN("clock", GuestClock);
    GuestGmtime gmtime_guest = FN("gmtime", GuestGmtime);
    GuestGmtimeR gmtime_r_guest = FN("gmtime_r", GuestGmtimeR);
    GuestLocaltime localtime_guest = FN("localtime", GuestLocaltime);
    GuestLocaltimeR localtime_r_guest = FN("localtime_r", GuestLocaltimeR);
    GuestMktime mktime_guest = FN("mktime", GuestMktime);
    GuestMktime timegm_guest = FN("timegm", GuestMktime);
    GuestStrftime strftime_guest = FN("strftime", GuestStrftime);
    GuestTzset tzset_guest = FN("tzset", GuestTzset);
    GuestSleep sleep_guest = FN("sleep", GuestSleep);
    GuestGetrusage getrusage_guest = FN("getrusage", GuestGetrusage);
    GuestSchedMin sched_min_guest = FN("sched_get_priority_min", GuestSchedMin);
    GuestStrpbrk strpbrk_guest = FN("strpbrk", GuestStrpbrk);
    GuestStrtold strtold_guest = FN("strtold", GuestStrtold);
    GuestStrtoull strtoull_guest = FN("strtoull", GuestStrtoull);
    GuestSwprintf swprintf_guest = FN("swprintf", GuestSwprintf);
    GuestLog10f log10f_guest = FN("log10f", GuestLog10f);
#undef FN

    char error_buffer[128] = {0};
    if (strerror_r_guest(EINVAL, error_buffer, sizeof(error_buffer)) != 0 ||
        !error_buffer[0] || gnu_strerror_r_guest(EINVAL, error_buffer, sizeof(error_buffer)) == NULL)
        return 2;

    char random_a[32], random_b[32];
    arc4random_buf_guest(random_a, sizeof(random_a));
    arc4random_buf_guest(random_b, sizeof(random_b));
    if (memcmp(random_a, random_b, sizeof(random_a)) == 0 ||
        arc4random_uniform_guest(1u) != 0u ||
        arc4random_uniform_guest(100u) >= 100u) return 3;

    if (getauxval_guest(AT_PAGESZ) != (unsigned long)sysconf(_SC_PAGESIZE)) return 4;
    errno = 0;
    if (getauxval_guest(AT_RANDOM) != 0 || errno != ENOENT) return 5;

    unsigned char cache_line[32] = {0};
    if (cacheflush_guest((long)(uintptr_t)cache_line,
                         (long)(uintptr_t)(cache_line + sizeof(cache_line)), 0) != 0)
        return 6;
    errno = 0;
    if (cacheflush_guest((long)(uintptr_t)(cache_line + 1),
                         (long)(uintptr_t)cache_line, 0) != -1 || errno != EINVAL)
        return 7;

    union { long alignment; unsigned char bytes[64]; } control;
    memset(&control, 0, sizeof(control));
    struct msghdr message = {0};
    message.msg_control = control.bytes;
    message.msg_controllen = sizeof(control.bytes);
    struct cmsghdr *first = (struct cmsghdr *)control.bytes;
    first->cmsg_len = CMSG_LEN(4u);
    size_t aligned = (first->cmsg_len + sizeof(size_t) - 1u) & ~(sizeof(size_t) - 1u);
    struct cmsghdr *second = (struct cmsghdr *)(control.bytes + aligned);
    second->cmsg_len = sizeof(*second);
    if (cmsg_nxthdr_guest(&message, first) != second) return 8;

    time_t epoch = 0;
    struct tm broken = {0};
    if (!gmtime_r_guest(&epoch, &broken) || broken.tm_year != 70 ||
        broken.tm_mon != 0 || broken.tm_mday != 1) return 9;
    if (!gmtime_guest(&epoch) || !localtime_guest(&epoch) ||
        !localtime_r_guest(&epoch, &broken)) return 10;
    struct tm date = {0};
    date.tm_year = 124; date.tm_mon = 0; date.tm_mday = 2;
    date.tm_hour = 3; date.tm_min = 4; date.tm_sec = 5;
    time_t utc = timegm_guest(&date);
    struct tm roundtrip = {0};
    if (!gmtime_r_guest(&utc, &roundtrip) || roundtrip.tm_year != 124 ||
        roundtrip.tm_mon != 0 || roundtrip.tm_mday != 2 || roundtrip.tm_hour != 3)
        return 11;
    if (mktime_guest(&roundtrip) == (time_t)-1) return 12;
    char year[8] = {0};
    if (strftime_guest(year, sizeof(year), "%Y", &broken) != 4u ||
        strcmp(year, "1970") != 0) return 13;
    tzset_guest();
    if (clock_guest() == (clock_t)-1 || sleep_guest(0u) != 0u) return 14;

    struct rusage usage = {0};
    if (getrusage_guest(RUSAGE_SELF, &usage) != 0 ||
        sched_min_guest(SCHED_OTHER) != 0) return 15;

    if (!strpbrk_guest("abcdef", "xzde") || *strpbrk_guest("abcdef", "xzde") != 'd') return 16;
    char *end = NULL;
    if (strtold_guest("12.5", &end) != 12.5L || !end || *end != '\0' ||
        strtoull_guest("42", &end, 10) != 42u) return 17;
    wchar_t wide[64] = {0};
    if (swprintf_guest(wide, 64u, L"item %d %ls %.2f", 7, L"wide", 1.25) < 0 ||
        wcscmp(wide, L"item 7 wide 1.25") != 0) return 18;
    if (fabsf(log10f_guest(100.0f) - 2.0f) > 0.0001f) return 19;

    openlog_guest("TitanTest", LOG_PID, LOG_USER);
    syslog_guest(LOG_INFO, "integer=%d string=%s float=%.2f", 7, "ok", 1.25);
    call_vsyslog(vsyslog_guest, LOG_DEBUG, "vsyslog=%d", 9);
    perror_guest("Titan process provider test");
    closelog_guest();

    puts("Titan Bionic process/time/syslog provider test: PASS");
    return 0;
}
