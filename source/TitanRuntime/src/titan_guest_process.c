#define _GNU_SOURCE
#include "titan_guest_process.h"
#include "titan_abi_bridge.h"

#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <math.h>
#include <pthread.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/auxv.h>
#include <sys/random.h>
#include <sys/resource.h>
#include <sys/socket.h>
#include <syslog.h>
#include <sched.h>
#include <time.h>
#include <unistd.h>
#include <wchar.h>

#if defined(__arm__) && UINTPTR_MAX == UINT32_MAX
_Static_assert(sizeof(time_t) == 4, "Bionic ARM32 time_t is 32-bit");
_Static_assert(sizeof(struct tm) == 44, "Bionic ARM32 struct tm layout");
_Static_assert(offsetof(struct tm, tm_gmtoff) == 36, "Bionic tm_gmtoff offset");
_Static_assert(offsetof(struct tm, tm_zone) == 40, "Bionic tm_zone offset");
_Static_assert(sizeof(struct rusage) == 72, "Bionic ARM32 struct rusage layout");
_Static_assert(sizeof(struct msghdr) == 28, "Bionic ARM32 msghdr layout");
_Static_assert(sizeof(struct cmsghdr) == 12, "Bionic ARM32 cmsghdr layout");
#endif

static pthread_mutex_t g_syslog_lock = PTHREAD_MUTEX_INITIALIZER;
static char g_syslog_ident[64] = "Titan";
static int g_syslog_options;
static int g_syslog_facility = LOG_USER;

static const char *syslog_priority_name(int priority) {
    switch (LOG_PRI(priority)) {
        case LOG_EMERG: return "emerg";
        case LOG_ALERT: return "alert";
        case LOG_CRIT: return "crit";
        case LOG_ERR: return "error";
        case LOG_WARNING: return "warning";
        case LOG_NOTICE: return "notice";
        case LOG_INFO: return "info";
        case LOG_DEBUG: return "debug";
        default: return "unknown";
    }
}

static void TITAN_GUEST_ABI guest_openlog(const char *ident, int option, int facility) {
    pthread_mutex_lock(&g_syslog_lock);
    if (ident && ident[0]) {
        size_t n = strnlen(ident, sizeof(g_syslog_ident) - 1u);
        memcpy(g_syslog_ident, ident, n);
        g_syslog_ident[n] = '\0';
    } else if (!g_syslog_ident[0]) {
        memcpy(g_syslog_ident, "Titan", 6u);
    }
    g_syslog_options = option;
    g_syslog_facility = facility;
    pthread_mutex_unlock(&g_syslog_lock);
}

static void TITAN_GUEST_ABI guest_closelog(void) {
    pthread_mutex_lock(&g_syslog_lock);
    g_syslog_ident[0] = '\0';
    g_syslog_options = 0;
    g_syslog_facility = LOG_USER;
    pthread_mutex_unlock(&g_syslog_lock);
}

static void TITAN_GUEST_ABI guest_vsyslog(int priority, const char *format, va_list arguments) {
    char message[2048];
    char ident[sizeof(g_syslog_ident)];
    int options;
    int facility;
    pthread_mutex_lock(&g_syslog_lock);
    memcpy(ident, g_syslog_ident, sizeof(ident));
    options = g_syslog_options;
    facility = g_syslog_facility;
    pthread_mutex_unlock(&g_syslog_lock);

    va_list copy;
    va_copy(copy, arguments);
    int length = vsnprintf(message, sizeof(message), format ? format : "", copy);
    va_end(copy);
    if (length < 0) return;
    message[sizeof(message) - 1u] = '\0';

    if (options & LOG_PID) {
        fprintf(stderr, "[syslog/%s/%d] %s[%ld]: %s\n",
                syslog_priority_name(priority), facility, ident[0] ? ident : "Titan",
                (long)getpid(), message);
    } else {
        fprintf(stderr, "[syslog/%s/%d] %s: %s\n",
                syslog_priority_name(priority), facility, ident[0] ? ident : "Titan", message);
    }
}

static void TITAN_GUEST_ABI guest_syslog(int priority, const char *format, ...) {
    va_list arguments;
    va_start(arguments, format);
    guest_vsyslog(priority, format, arguments);
    va_end(arguments);
}

static void TITAN_GUEST_ABI guest_perror(const char *prefix) {
    int saved_errno = errno;
    const char *message = strerror(saved_errno);
    if (prefix && prefix[0])
        fprintf(stderr, "%s: %s\n", prefix, message ? message : "Unknown error");
    else
        fprintf(stderr, "%s\n", message ? message : "Unknown error");
    errno = saved_errno;
}

static int TITAN_GUEST_ABI guest_strerror_r(int error_number, char *buffer, size_t buffer_size) {
    if (!buffer || buffer_size == 0) return ERANGE;
    const char *message = strerror(error_number);
    if (!message) message = "Unknown error";
    size_t length = strlen(message);
    if (length >= buffer_size) {
        memcpy(buffer, message, buffer_size - 1u);
        buffer[buffer_size - 1u] = '\0';
        return ERANGE;
    }
    memcpy(buffer, message, length + 1u);
    return 0;
}

static char *TITAN_GUEST_ABI guest_gnu_strerror_r(int error_number, char *buffer,
                                                  size_t buffer_size) {
    int result = guest_strerror_r(error_number, buffer, buffer_size);
    if (result == 0) return buffer;
    return (char *)strerror(error_number);
}

static unsigned long TITAN_GUEST_ABI guest_getauxval(unsigned long type) {
    switch (type) {
        case AT_HWCAP:
        case AT_PAGESZ:
        case AT_CLKTCK:
        case AT_SECURE:
#ifdef AT_HWCAP2
        case AT_HWCAP2:
#endif
            return getauxval(type);
        default:
            errno = ENOENT;
            return 0;
    }
}

static void TITAN_GUEST_ABI guest_arc4random_buf(void *buffer, size_t length) {
    if (!buffer && length != 0) { errno = EFAULT; abort(); }
    unsigned char *out = (unsigned char *)buffer;
    size_t done = 0;
    while (done < length) {
        ssize_t n = getrandom(out + done, length - done, 0);
        if (n > 0) { done += (size_t)n; continue; }
        if (n < 0 && errno == EINTR) continue;
        if (n < 0 && (errno == ENOSYS || errno == EPERM)) {
            int fd = open("/dev/urandom", O_RDONLY | O_CLOEXEC);
            if (fd < 0) abort();
            while (done < length) {
                n = read(fd, out + done, length - done);
                if (n > 0) { done += (size_t)n; continue; }
                if (n < 0 && errno == EINTR) continue;
                close(fd);
                abort();
            }
            close(fd);
            return;
        }
        abort();
    }
}

static uint32_t TITAN_GUEST_ABI guest_arc4random_uniform(uint32_t upper_bound) {
    if (upper_bound == 0) return 0;
    uint32_t threshold = (uint32_t)(-upper_bound) % upper_bound;
    uint32_t value;
    do {
        guest_arc4random_buf(&value, sizeof(value));
    } while (value < threshold);
    return value % upper_bound;
}

static int TITAN_GUEST_ABI guest_cacheflush(long start, long end, long flags) {
    uintptr_t begin = (uintptr_t)(unsigned long)start;
    uintptr_t finish = (uintptr_t)(unsigned long)end;
    if (finish < begin || flags != 0) { errno = EINVAL; return -1; }
    __builtin___clear_cache((char *)begin, (char *)finish);
    return 0;
}

static struct cmsghdr *TITAN_GUEST_ABI guest_cmsg_nxthdr(struct msghdr *message,
                                                         struct cmsghdr *current) {
    if (!message || !current || !message->msg_control) return NULL;
    uintptr_t start = (uintptr_t)message->msg_control;
    if (message->msg_controllen > UINTPTR_MAX - start) return NULL;
    uintptr_t end = start + message->msg_controllen;
    uintptr_t cursor = (uintptr_t)current;
    if (cursor < start || cursor > end || end - cursor < sizeof(*current)) return NULL;
    if (current->cmsg_len < sizeof(*current)) return NULL;
    size_t alignment = sizeof(size_t);
    if (current->cmsg_len > SIZE_MAX - (alignment - 1u)) return NULL;
    size_t aligned = (current->cmsg_len + alignment - 1u) & ~(alignment - 1u);
    if (aligned > end - cursor) return NULL;
    uintptr_t next = cursor + aligned;
    if (next > end || end - next < sizeof(struct cmsghdr)) return NULL;
    return (struct cmsghdr *)next;
}

static clock_t TITAN_GUEST_ABI guest_clock(void) { return clock(); }
static struct tm *TITAN_GUEST_ABI guest_gmtime(const time_t *value) { return gmtime(value); }
static struct tm *TITAN_GUEST_ABI guest_gmtime_r(const time_t *value, struct tm *out) {
    return gmtime_r(value, out);
}
static struct tm *TITAN_GUEST_ABI guest_localtime(const time_t *value) {
    return localtime(value);
}
static struct tm *TITAN_GUEST_ABI guest_localtime_r(const time_t *value, struct tm *out) {
    return localtime_r(value, out);
}
static time_t TITAN_GUEST_ABI guest_mktime(struct tm *value) { return mktime(value); }
static time_t TITAN_GUEST_ABI guest_timegm(struct tm *value) { return timegm(value); }
static size_t TITAN_GUEST_ABI guest_strftime(char *out, size_t size,
                                              const char *format, const struct tm *value) {
    return strftime(out, size, format, value);
}
static void TITAN_GUEST_ABI guest_tzset(void) { tzset(); }
static unsigned int TITAN_GUEST_ABI guest_sleep(unsigned int seconds) { return sleep(seconds); }
static int TITAN_GUEST_ABI guest_getrusage(int who, struct rusage *usage) {
    return getrusage(who, usage);
}
static int TITAN_GUEST_ABI guest_sched_get_priority_min(int policy) {
    return sched_get_priority_min(policy);
}

static char *TITAN_GUEST_ABI guest_strpbrk(const char *string, const char *accept) {
    return (char *)strpbrk(string, accept);
}
static long double TITAN_GUEST_ABI guest_strtold(const char *string, char **end) {
    return strtold(string, end);
}
static unsigned long long TITAN_GUEST_ABI guest_strtoull(const char *string,
                                                          char **end, int base) {
    return strtoull(string, end, base);
}
static int TITAN_GUEST_ABI guest_swprintf(wchar_t *out, size_t size,
                                           const wchar_t *format, ...) {
    va_list arguments;
    va_start(arguments, format);
    int result = vswprintf(out, size, format, arguments);
    va_end(arguments);
    return result;
}
static float TITAN_GUEST_ABI guest_log10f(float value) { return log10f(value); }

size_t titan_guest_process_append_symbols(DynLibFunction *symbols,
                                          size_t capacity,
                                          size_t current_count) {
    static const size_t required = 29u;
    if (!symbols || current_count > capacity || capacity - current_count < required)
        return 0;
    DynLibFunction entries[29] = {
        {(char *)"openlog", (uintptr_t)&guest_openlog},
        {(char *)"closelog", (uintptr_t)&guest_closelog},
        {(char *)"syslog", (uintptr_t)&guest_syslog},
        {(char *)"vsyslog", (uintptr_t)&guest_vsyslog},
        {(char *)"perror", (uintptr_t)&guest_perror},
        {(char *)"strerror_r", (uintptr_t)&guest_strerror_r},
        {(char *)"__gnu_strerror_r", (uintptr_t)&guest_gnu_strerror_r},
        {(char *)"getauxval", (uintptr_t)&guest_getauxval},
        {(char *)"arc4random_buf", (uintptr_t)&guest_arc4random_buf},
        {(char *)"arc4random_uniform", (uintptr_t)&guest_arc4random_uniform},
        {(char *)"cacheflush", (uintptr_t)&guest_cacheflush},
        {(char *)"__cmsg_nxthdr", (uintptr_t)&guest_cmsg_nxthdr},
        {(char *)"clock", (uintptr_t)&guest_clock},
        {(char *)"gmtime", (uintptr_t)&guest_gmtime},
        {(char *)"gmtime_r", (uintptr_t)&guest_gmtime_r},
        {(char *)"localtime", (uintptr_t)&guest_localtime},
        {(char *)"localtime_r", (uintptr_t)&guest_localtime_r},
        {(char *)"mktime", (uintptr_t)&guest_mktime},
        {(char *)"timegm", (uintptr_t)&guest_timegm},
        {(char *)"strftime", (uintptr_t)&guest_strftime},
        {(char *)"tzset", (uintptr_t)&guest_tzset},
        {(char *)"sleep", (uintptr_t)&guest_sleep},
        {(char *)"getrusage", (uintptr_t)&guest_getrusage},
        {(char *)"sched_get_priority_min", (uintptr_t)&guest_sched_get_priority_min},
        {(char *)"strpbrk", (uintptr_t)&guest_strpbrk},
        {(char *)"strtold", (uintptr_t)&guest_strtold},
        {(char *)"strtoull", (uintptr_t)&guest_strtoull},
        {(char *)"swprintf", (uintptr_t)&guest_swprintf},
        {(char *)"log10f", (uintptr_t)&guest_log10f}
    };
    memcpy(symbols + current_count, entries, sizeof(entries));
    return required;
}
