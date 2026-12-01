#define _GNU_SOURCE
#include "titan_guest_fortify.h"
#include "titan_guest_fs.h"
#include "titan_abi_bridge.h"

#include <fcntl.h>
#include <signal.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/resource.h>
#include <sys/wait.h>
#include <unistd.h>

typedef int (TITAN_GUEST_ABI *GuestVsnprintfChk)(char *, size_t, int, size_t,
                                                const char *, va_list);
typedef int (TITAN_GUEST_ABI *GuestVsprintfChk)(char *, int, size_t,
                                                const char *, va_list);
typedef char *(TITAN_GUEST_ABI *GuestStrncpyChk2)(char *, const char *, size_t,
                                                  size_t, size_t);
typedef char *(TITAN_GUEST_ABI *GuestStrchrChk)(const char *, int, size_t);
typedef char *(TITAN_GUEST_ABI *GuestStrrchrChk)(const char *, int, size_t);
typedef ssize_t (TITAN_GUEST_ABI *GuestReadChk)(int, void *, size_t, size_t);
typedef ssize_t (TITAN_GUEST_ABI *GuestWriteChk)(int, const void *, size_t, size_t);
typedef int (TITAN_GUEST_ABI *GuestOpenat2)(int, const char *, int);

static int call_vsnprintf(GuestVsnprintfChk fn, char *dst, size_t size,
                          size_t object_size, const char *format, ...) {
    va_list arguments;
    va_start(arguments, format);
    int result = fn(dst, size, 0, object_size, format, arguments);
    va_end(arguments);
    return result;
}
static int call_vsprintf(GuestVsprintfChk fn, char *dst, size_t object_size,
                         const char *format, ...) {
    va_list arguments;
    va_start(arguments, format);
    int result = fn(dst, 0, object_size, format, arguments);
    va_end(arguments);
    return result;
}

#if !defined(__arm__)
static GuestStrchrChk g_strchr_chk;
static void overflow_child(void) {
    (void)g_strchr_chk("abc", 'z', 3u);
}
static int expect_abort(void) {
    struct rlimit limit = {0, 0};
    (void)setrlimit(RLIMIT_CORE, &limit);
    pid_t child = fork();
    if (child < 0) return 0;
    if (child == 0) {
        overflow_child();
        _exit(0);
    }
    int status = 0;
    if (waitpid(child, &status, 0) != child) return 0;
    return WIFSIGNALED(status) && WTERMSIG(status) == SIGABRT;
}
#endif

int main(void) {
    DynLibFunction table[8] = {{0}};
    if (titan_guest_fortify_append_symbols(table, 8u, 0u) != 8u) return 1;
    GuestVsnprintfChk vsnprintf_chk = (GuestVsnprintfChk)table[0].func;
    GuestVsprintfChk vsprintf_chk = (GuestVsprintfChk)table[1].func;
    GuestStrncpyChk2 strncpy_chk2 = (GuestStrncpyChk2)table[2].func;
    GuestStrchrChk strchr_chk = (GuestStrchrChk)table[3].func;
    GuestStrrchrChk strrchr_chk = (GuestStrrchrChk)table[4].func;
    GuestReadChk read_chk = (GuestReadChk)table[5].func;
    GuestWriteChk write_chk = (GuestWriteChk)table[6].func;
    GuestOpenat2 openat_2 = (GuestOpenat2)table[7].func;
    if (!vsnprintf_chk || !vsprintf_chk || !strncpy_chk2 || !strchr_chk ||
        !strrchr_chk || !read_chk || !write_chk || !openat_2) return 2;

    char formatted[32] = {0};
    if (call_vsnprintf(vsnprintf_chk, formatted, sizeof(formatted), sizeof(formatted),
                       "fortify-%d", 42) != 10 || strcmp(formatted, "fortify-42") != 0) return 3;
    memset(formatted, 0, sizeof(formatted));
    if (call_vsprintf(vsprintf_chk, formatted, sizeof(formatted), "value=%d", 7) != 7 ||
        strcmp(formatted, "value=7") != 0) return 4;

    char copied[8];
    memset(copied, 0xaa, sizeof(copied));
    if (strncpy_chk2(copied, "abc", 6u, sizeof(copied), 4u) != copied ||
        memcmp(copied, "abc\0\0\0", 6u) != 0) return 5;
    const char sample[] = "abca";
    if (strchr_chk(sample, 'b', sizeof(sample)) != sample + 1 ||
        strrchr_chk(sample, 'a', sizeof(sample)) != sample + 3) return 6;

    if (titan_guest_fs_init("/tmp") != 0) return 7;
    const char *path = "titan-fortify-test.tmp";
    int fd = titan_guest_fs_openat_guest(AT_FDCWD, path,
                                         O_CREAT | O_TRUNC | O_RDWR, 0600u);
    if (fd < 0) return 8;
    static const char payload[] = "guest-fd-fortify";
    if (write_chk(fd, payload, sizeof(payload) - 1u, sizeof(payload)) !=
        (ssize_t)(sizeof(payload) - 1u)) return 9;
    if (titan_guest_fs_lseek_guest(fd, 0, SEEK_SET) != 0) return 10;
    char readback[sizeof(payload)] = {0};
    if (read_chk(fd, readback, sizeof(payload) - 1u, sizeof(readback)) !=
        (ssize_t)(sizeof(payload) - 1u) || strcmp(readback, payload) != 0) return 11;
    if (titan_guest_fs_close_guest(fd) != 0) return 12;

    int reopened = openat_2(AT_FDCWD, path, O_RDONLY);
    if (reopened < 0) return 13;
    memset(readback, 0, sizeof(readback));
    if (read_chk(reopened, readback, sizeof(payload) - 1u, sizeof(readback)) !=
        (ssize_t)(sizeof(payload) - 1u) || strcmp(readback, payload) != 0) return 14;
    if (titan_guest_fs_close_guest(reopened) != 0) return 15;
    char host_path[128];
    snprintf(host_path, sizeof(host_path), "/tmp/%s", path);
    unlink(host_path);
    titan_guest_fs_shutdown();

#if !defined(__arm__)
    g_strchr_chk = strchr_chk;
    if (!expect_abort()) return 16;
#endif
    puts("Titan Bionic fortify/formatting provider test: PASS");
    return 0;
}
