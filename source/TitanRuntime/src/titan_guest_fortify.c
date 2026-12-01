#define _GNU_SOURCE
#include "titan_guest_fortify.h"
#include "titan_abi_bridge.h"
#include "titan_guest_fs.h"

#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <sys/types.h>
#include <unistd.h>

static void TITAN_GUEST_ABI fortify_fail(void) {
    abort();
}

static int TITAN_GUEST_ABI guest_vsnprintf_chk(char *destination,
                                                size_t supplied_size,
                                                int flags,
                                                size_t destination_size,
                                                const char *format,
                                                va_list arguments) {
    (void)flags;
    if (supplied_size > destination_size) fortify_fail();
    return vsnprintf(destination, supplied_size, format, arguments);
}

static int TITAN_GUEST_ABI guest_vsprintf_chk(char *destination,
                                               int flags,
                                               size_t destination_size,
                                               const char *format,
                                               va_list arguments) {
    (void)flags;
    int result = vsnprintf(destination, destination_size, format, arguments);
    if (result >= 0 && (size_t)result + 1u > destination_size) fortify_fail();
    return result;
}

static char *TITAN_GUEST_ABI guest_strncpy_chk2(char *destination,
                                                 const char *source,
                                                 size_t count,
                                                 size_t destination_size,
                                                 size_t source_size) {
    if (count > destination_size) fortify_fail();
    if (count == 0) return destination;
    size_t copied = 0;
    while (copied < count) {
        if (copied >= source_size) fortify_fail();
        char value = source[copied];
        destination[copied++] = value;
        if (value == '\0') {
            if (copied < count) memset(destination + copied, 0, count - copied);
            return destination;
        }
    }
    return destination;
}

static char *TITAN_GUEST_ABI guest_strchr_chk(const char *string,
                                               int character,
                                               size_t string_size) {
    for (size_t i = 0; i < string_size; ++i) {
        if (string[i] == (char)character) return (char *)(uintptr_t)(string + i);
        if (string[i] == '\0') return NULL;
    }
    fortify_fail();
    return NULL;
}

static char *TITAN_GUEST_ABI guest_strrchr_chk(const char *string,
                                                int character,
                                                size_t string_size) {
    const char *saved = NULL;
    for (size_t i = 0; i < string_size; ++i) {
        if (string[i] == (char)character) saved = string + i;
        if (string[i] == '\0') return (char *)(uintptr_t)saved;
    }
    fortify_fail();
    return NULL;
}

static ssize_t TITAN_GUEST_ABI guest_read_chk(int fd, void *buffer,
                                               size_t count, size_t buffer_size) {
    if (count > (size_t)SSIZE_MAX || count > buffer_size) fortify_fail();
    return (ssize_t)titan_guest_fs_read_guest(fd, buffer, count);
}

static ssize_t TITAN_GUEST_ABI guest_write_chk(int fd, const void *buffer,
                                                size_t count, size_t buffer_size) {
    if (count > (size_t)SSIZE_MAX || count > buffer_size) fortify_fail();
    return (ssize_t)titan_guest_fs_write_guest(fd, buffer, count);
}

static int TITAN_GUEST_ABI guest_openat_2(int dirfd, const char *path, int flags) {
    if ((flags & O_CREAT) != 0) fortify_fail();
#ifdef O_TMPFILE
    if ((flags & O_TMPFILE) == O_TMPFILE) fortify_fail();
#endif
    return titan_guest_fs_openat_guest(dirfd, path, flags, 0u);
}

size_t titan_guest_fortify_append_symbols(DynLibFunction *symbols,
                                          size_t capacity,
                                          size_t current_count) {
    static const size_t required = 8u;
    if (!symbols || current_count > capacity || capacity - current_count < required)
        return 0;
    DynLibFunction entries[8] = {
        {(char *)"__vsnprintf_chk", (uintptr_t)&guest_vsnprintf_chk},
        {(char *)"__vsprintf_chk", (uintptr_t)&guest_vsprintf_chk},
        {(char *)"__strncpy_chk2", (uintptr_t)&guest_strncpy_chk2},
        {(char *)"__strchr_chk", (uintptr_t)&guest_strchr_chk},
        {(char *)"__strrchr_chk", (uintptr_t)&guest_strrchr_chk},
        {(char *)"__read_chk", (uintptr_t)&guest_read_chk},
        {(char *)"__write_chk", (uintptr_t)&guest_write_chk},
        {(char *)"__openat_2", (uintptr_t)&guest_openat_2}
    };
    memcpy(symbols + current_count, entries, sizeof(entries));
    return required;
}
