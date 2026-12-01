#define _GNU_SOURCE
#include "titan_guest_stdio.h"
#include "titan_guest_fs.h"
#include "titan_abi_bridge.h"

#include <fcntl.h>
#include <stdint.h>
#include <stdio.h>
#include <stdarg.h>
#include <stdlib.h>
#include <string.h>
#include <sys/types.h>
#include <unistd.h>
#include <wchar.h>

typedef struct TestBionicSbuf { unsigned char *base; int32_t size; } TestBionicSbuf;
typedef struct TestBionicFile {
    unsigned char *p;
    int32_t r, w;
    int16_t flags, file;
    TestBionicSbuf bf;
    int32_t lbfsize;
    void *cookie;
    void *close_fn, *read_fn, *seek_fn, *write_fn;
    TestBionicSbuf ext;
    unsigned char *up;
    int32_t ur;
    unsigned char ubuf[3], nbuf[1];
    TestBionicSbuf lb;
    int32_t blksize, offset;
} TestBionicFile;

#if UINTPTR_MAX == UINT32_MAX
_Static_assert(sizeof(TestBionicFile) == 84, "test Bionic FILE ABI size");
#endif

typedef TestBionicFile *(TITAN_GUEST_ABI *GuestFopen)(const char *, const char *);
typedef TestBionicFile *(TITAN_GUEST_ABI *GuestFdopen)(int, const char *);
typedef int (TITAN_GUEST_ABI *GuestFclose)(TestBionicFile *);
typedef int (TITAN_GUEST_ABI *GuestFflush)(TestBionicFile *);
typedef size_t (TITAN_GUEST_ABI *GuestFread)(void *, size_t, size_t, TestBionicFile *);
typedef size_t (TITAN_GUEST_ABI *GuestFwrite)(const void *, size_t, size_t, TestBionicFile *);
typedef int (TITAN_GUEST_ABI *GuestFseek)(TestBionicFile *, long, int);
typedef long (TITAN_GUEST_ABI *GuestFtell)(TestBionicFile *);
typedef char *(TITAN_GUEST_ABI *GuestFgets)(char *, int, TestBionicFile *);
typedef int (TITAN_GUEST_ABI *GuestFputs)(const char *, TestBionicFile *);
typedef int (TITAN_GUEST_ABI *GuestFputc)(int, TestBionicFile *);
typedef wint_t (TITAN_GUEST_ABI *GuestFgetwc)(TestBionicFile *);
typedef wint_t (TITAN_GUEST_ABI *GuestFputwc)(wchar_t, TestBionicFile *);
typedef wint_t (TITAN_GUEST_ABI *GuestGetwc)(TestBionicFile *);
typedef wint_t (TITAN_GUEST_ABI *GuestUngetwc)(wint_t, TestBionicFile *);
typedef int (TITAN_GUEST_ABI *GuestGetc)(TestBionicFile *);
typedef int (TITAN_GUEST_ABI *GuestUngetc)(int, TestBionicFile *);
typedef int (TITAN_GUEST_ABI *GuestFileFlag)(TestBionicFile *);
typedef int (TITAN_GUEST_ABI *GuestFileno)(TestBionicFile *);
typedef int (TITAN_GUEST_ABI *GuestVfprintf)(TestBionicFile *, const char *, va_list);
typedef int (TITAN_GUEST_ABI *GuestVsnprintf)(char *, size_t, const char *, va_list);
typedef int (TITAN_GUEST_ABI *GuestVasprintf)(char **, const char *, va_list);
typedef int (TITAN_GUEST_ABI *GuestVsscanf)(const char *, const char *, va_list);
typedef char *(TITAN_GUEST_ABI *GuestFgetsChk)(char *, int, TestBionicFile *, size_t);
typedef size_t (TITAN_GUEST_ABI *GuestFwriteChk)(const void *, size_t, size_t,
                                                  TestBionicFile *, size_t);

static DynLibFunction *find_symbol(DynLibFunction *table, size_t count, const char *name) {
    for (size_t i = 0; i < count; ++i)
        if (table[i].symbol && strcmp(table[i].symbol, name) == 0) return &table[i];
    return NULL;
}
static int call_vfprintf(GuestVfprintf fn, TestBionicFile *stream,
                         const char *format, ...) {
    va_list arguments; va_start(arguments, format);
    int result = fn(stream, format, arguments);
    va_end(arguments); return result;
}
static int call_vsnprintf(GuestVsnprintf fn, char *buffer, size_t size,
                          const char *format, ...) {
    va_list arguments; va_start(arguments, format);
    int result = fn(buffer, size, format, arguments);
    va_end(arguments); return result;
}
static int call_vasprintf(GuestVasprintf fn, char **buffer,
                          const char *format, ...) {
    va_list arguments; va_start(arguments, format);
    int result = fn(buffer, format, arguments);
    va_end(arguments); return result;
}
static int call_vsscanf(GuestVsscanf fn, const char *input,
                        const char *format, ...) {
    va_list arguments; va_start(arguments, format);
    int result = fn(input, format, arguments);
    va_end(arguments); return result;
}

int main(void) {
    DynLibFunction table[41] = {{0}};
    if (titan_guest_stdio_append_symbols(table, 41u, 0u) != 41u) return 1;
    DynLibFunction *sF_symbol = find_symbol(table, 41u, "__sF");
    DynLibFunction *stdin_symbol = find_symbol(table, 41u, "stdin");
    DynLibFunction *stdout_symbol = find_symbol(table, 41u, "stdout");
    DynLibFunction *stderr_symbol = find_symbol(table, 41u, "stderr");
    if (!sF_symbol || !stdin_symbol || !stdout_symbol || !stderr_symbol) return 2;
    TestBionicFile *standard = (TestBionicFile *)sF_symbol->func;
    if (*(TestBionicFile **)stdin_symbol->func != &standard[0] ||
        *(TestBionicFile **)stdout_symbol->func != &standard[1] ||
        *(TestBionicFile **)stderr_symbol->func != &standard[2] ||
        standard[0].file != 0 || standard[1].file != 1 || standard[2].file != 2) return 3;

#define FN(name, type) ((type)find_symbol(table, 41u, name)->func)
    GuestFopen fopen_guest = FN("fopen", GuestFopen);
    GuestFdopen fdopen_guest = FN("fdopen", GuestFdopen);
    GuestFclose fclose_guest = FN("fclose", GuestFclose);
    GuestFflush fflush_guest = FN("fflush", GuestFflush);
    GuestFread fread_guest = FN("fread", GuestFread);
    GuestFwrite fwrite_guest = FN("fwrite", GuestFwrite);
    GuestFseek fseek_guest = FN("fseek", GuestFseek);
    GuestFtell ftell_guest = FN("ftell", GuestFtell);
    GuestFgets fgets_guest = FN("fgets", GuestFgets);
    GuestFputs fputs_guest = FN("fputs", GuestFputs);
    GuestFputc fputc_guest = FN("fputc", GuestFputc);
    GuestFgetwc fgetwc_guest = FN("fgetwc", GuestFgetwc);
    GuestFputwc fputwc_guest = FN("fputwc", GuestFputwc);
    GuestGetwc getwc_guest = FN("getwc", GuestGetwc);
    GuestUngetwc ungetwc_guest = FN("ungetwc", GuestUngetwc);
    GuestGetc getc_guest = FN("getc", GuestGetc);
    GuestUngetc ungetc_guest = FN("ungetc", GuestUngetc);
    GuestFileFlag feof_guest = FN("feof", GuestFileFlag);
    GuestFileFlag ferror_guest = FN("ferror", GuestFileFlag);
    GuestFileno fileno_guest = FN("fileno", GuestFileno);
    GuestVfprintf vfprintf_guest = FN("vfprintf", GuestVfprintf);
    GuestVsnprintf vsnprintf_guest = FN("vsnprintf", GuestVsnprintf);
    GuestVasprintf vasprintf_guest = FN("vasprintf", GuestVasprintf);
    GuestVsscanf vsscanf_guest = FN("vsscanf", GuestVsscanf);
    GuestFgetsChk fgets_chk = FN("__fgets_chk", GuestFgetsChk);
    GuestFwriteChk fwrite_chk = FN("__fwrite_chk", GuestFwriteChk);
#undef FN

    if (titan_guest_fs_init("/tmp") != 0) return 4;
    const char *path = "titan-stdio-test.tmp";
    TestBionicFile *stream = fopen_guest(path, "w+");
    if (!stream) return 5;
    static const char payload[] = "hello\nworld";
    if (fwrite_guest(payload, 1u, sizeof(payload) - 1u, stream) !=
        sizeof(payload) - 1u) return 6;
    if (fflush_guest(stream) != 0 || fseek_guest(stream, 0, SEEK_SET) != 0 ||
        ftell_guest(stream) != 0) return 7;

    char line[32] = {0};
    if (fgets_guest(line, sizeof(line), stream) != line || strcmp(line, "hello\n") != 0)
        return 8;
    if (ungetc_guest('X', stream) != 'X' || getc_guest(stream) != 'X' ||
        getc_guest(stream) != 'w') return 9;
    if (fseek_guest(stream, 0, SEEK_SET) != 0) return 10;
    char readback[sizeof(payload)] = {0};
    if (fread_guest(readback, 1u, sizeof(payload) - 1u, stream) !=
        sizeof(payload) - 1u || memcmp(readback, payload, sizeof(payload) - 1u) != 0)
        return 11;
    if (fread_guest(readback, 1u, 1u, stream) != 0 || !feof_guest(stream) ||
        ferror_guest(stream)) return 12;
    if (fseek_guest(stream, 0, SEEK_END) != 0 ||
        call_vfprintf(vfprintf_guest, stream, "-%d", 42) != 3 ||
        ftell_guest(stream) != 14) return 13;
    if (fputwc_guest((wchar_t)0x20acu, stream) != (wint_t)0x20acu ||
        fseek_guest(stream, 14, SEEK_SET) != 0 ||
        fgetwc_guest(stream) != (wint_t)0x20acu ||
        ungetwc_guest((wint_t)0x03a9u, stream) != (wint_t)0x03a9u ||
        getwc_guest(stream) != (wint_t)0x03a9u) return 14;
    if (fclose_guest(stream) != 0) return 19;

    int fd = titan_guest_fs_openat_guest(AT_FDCWD, path, O_RDONLY, 0u);
    if (fd < 0) return 20;
    stream = fdopen_guest(fd, "r");
    if (!stream || fileno_guest(stream) != fd) return 21;
    memset(line, 0, sizeof(line));
    if (fgets_chk(line, 8, stream, sizeof(line)) != line ||
        strcmp(line, "hello\n") != 0) return 22;
    if (fclose_guest(stream) != 0) return 23;

    stream = fopen_guest(path, "a");
    if (!stream) return 24;
    if (fwrite_chk("++", 1u, 2u, stream, 2u) != 2u ||
        fputs_guest("!", stream) != 0 || fputc_guest('\n', stream) != '\n')
        return 25;
    if (fclose_guest(stream) != 0) return 26;

    char formatted[32] = {0};
    if (call_vsnprintf(vsnprintf_guest, formatted, sizeof(formatted),
                       "%s-%d", "stdio", 7) != 7 ||
        strcmp(formatted, "stdio-7") != 0) return 27;
    char *allocated = NULL;
    if (call_vasprintf(vasprintf_guest, &allocated, "alloc-%d", 9) != 7 ||
        strcmp(allocated, "alloc-9") != 0) return 28;
    free(allocated);
    int parsed = 0;
    if (call_vsscanf(vsscanf_guest, "value=31", "value=%d", &parsed) != 1 ||
        parsed != 31) return 29;

    char host_path[128];
    snprintf(host_path, sizeof(host_path), "/tmp/%s", path);
    unlink(host_path);
    titan_guest_fs_shutdown();
    puts("Titan Bionic FILE/stdio virtual-FD provider test: PASS");
    return 0;
}
