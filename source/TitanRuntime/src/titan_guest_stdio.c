#define _GNU_SOURCE
#include "titan_guest_stdio.h"
#include "titan_abi_bridge.h"
#include "titan_guest_fs.h"
#include "titan_guest_locale.h"

#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <pthread.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/types.h>
#include <unistd.h>
#include <wchar.h>

#define TITAN_FILE_SRD 0x0004
#define TITAN_FILE_SWR 0x0008
#define TITAN_FILE_SRW 0x0010
#define TITAN_FILE_EOF 0x0020
#define TITAN_FILE_ERR 0x0040
#define TITAN_FILE_UNBUF 0x0002

typedef struct TitanBionicSbuf {
    unsigned char *base;
    int32_t size;
} TitanBionicSbuf;

typedef struct TitanBionicFile TitanBionicFile;
typedef struct TitanBionicFileExt {
    pthread_mutex_t lock;
    int owned;
    unsigned char mbstate[4];
    unsigned char wide_pushback[4];
    unsigned char wide_pushback_len;
    unsigned char wide_pushback_pos;
} TitanBionicFileExt;

struct TitanBionicFile {
    unsigned char *p;
    int32_t r;
    int32_t w;
    int16_t flags;
    int16_t file;
    TitanBionicSbuf bf;
    int32_t lbfsize;
    void *cookie;
    int (TITAN_GUEST_ABI *close_fn)(void *);
    int (TITAN_GUEST_ABI *read_fn)(void *, char *, int);
    int32_t (TITAN_GUEST_ABI *seek_fn)(void *, int32_t, int);
    int (TITAN_GUEST_ABI *write_fn)(void *, const char *, int);
    TitanBionicSbuf ext;
    unsigned char *up;
    int32_t ur;
    unsigned char ubuf[3];
    unsigned char nbuf[1];
    TitanBionicSbuf lb;
    int32_t blksize;
    int32_t offset;
};

#if UINTPTR_MAX == UINT32_MAX
_Static_assert(sizeof(TitanBionicFile) == 84, "Bionic ARM32 FILE must be 84 bytes");
_Static_assert(offsetof(TitanBionicFile, flags) == 12, "Bionic FILE flags offset");
_Static_assert(offsetof(TitanBionicFile, file) == 14, "Bionic FILE fd offset");
_Static_assert(offsetof(TitanBionicFile, cookie) == 28, "Bionic FILE cookie offset");
_Static_assert(offsetof(TitanBionicFile, ext) == 48, "Bionic FILE extension offset");
_Static_assert(offsetof(TitanBionicFile, offset) == 80, "Bionic FILE offset field");
#endif

static TitanBionicFile g_standard_files[3];
static TitanBionicFileExt g_standard_extensions[3];
static TitanBionicFile *g_stdin_pointer;
static TitanBionicFile *g_stdout_pointer;
static TitanBionicFile *g_stderr_pointer;
static pthread_once_t g_stdio_once = PTHREAD_ONCE_INIT;

static TitanBionicFileExt *file_extension(TitanBionicFile *stream) {
    return stream ? (TitanBionicFileExt *)stream->ext.base : NULL;
}
static int stream_valid(TitanBionicFile *stream) {
    return stream && file_extension(stream) && stream->file >= 0 && stream->flags != 0;
}
static void stream_lock(TitanBionicFile *stream) {
    TitanBionicFileExt *extension = file_extension(stream);
    if (extension) (void)pthread_mutex_lock(&extension->lock);
}
static void stream_unlock(TitanBionicFile *stream) {
    TitanBionicFileExt *extension = file_extension(stream);
    if (extension) (void)pthread_mutex_unlock(&extension->lock);
}

static int TITAN_GUEST_ABI stream_close_callback(void *cookie) {
    TitanBionicFile *stream = (TitanBionicFile *)cookie;
    return stream_valid(stream) ? titan_guest_fs_close_guest(stream->file) : -1;
}
static int TITAN_GUEST_ABI stream_read_callback(void *cookie, char *buffer, int count) {
    TitanBionicFile *stream = (TitanBionicFile *)cookie;
    if (!stream_valid(stream) || count < 0) return -1;
    return (int)titan_guest_fs_read_guest(stream->file, buffer, (size_t)count);
}
static int32_t TITAN_GUEST_ABI stream_seek_callback(void *cookie, int32_t offset, int whence) {
    TitanBionicFile *stream = (TitanBionicFile *)cookie;
    if (!stream_valid(stream)) return -1;
    return (int32_t)titan_guest_fs_lseek_guest(stream->file, offset, whence);
}
static int TITAN_GUEST_ABI stream_write_callback(void *cookie, const char *buffer, int count) {
    TitanBionicFile *stream = (TitanBionicFile *)cookie;
    if (!stream_valid(stream) || count < 0) return -1;
    return (int)titan_guest_fs_write_guest(stream->file, buffer, (size_t)count);
}

static void initialize_stream(TitanBionicFile *stream, TitanBionicFileExt *extension,
                              int fd, int flags, int owned) {
    memset(stream, 0, sizeof(*stream));
    memset(extension, 0, sizeof(*extension));
    (void)pthread_mutex_init(&extension->lock, NULL);
    extension->owned = owned;
    stream->p = stream->nbuf;
    stream->flags = (int16_t)(flags | TITAN_FILE_UNBUF);
    stream->file = (int16_t)fd;
    stream->bf.base = stream->nbuf;
    stream->bf.size = 1;
    stream->cookie = stream;
    stream->close_fn = stream_close_callback;
    stream->read_fn = stream_read_callback;
    stream->seek_fn = stream_seek_callback;
    stream->write_fn = stream_write_callback;
    stream->ext.base = (unsigned char *)extension;
    stream->ext.size = (int32_t)sizeof(*extension);
    stream->blksize = 1;
}

static void initialize_standard_streams(void) {
    initialize_stream(&g_standard_files[0], &g_standard_extensions[0], 0, TITAN_FILE_SRD, 0);
    initialize_stream(&g_standard_files[1], &g_standard_extensions[1], 1, TITAN_FILE_SWR, 0);
    initialize_stream(&g_standard_files[2], &g_standard_extensions[2], 2, TITAN_FILE_SWR, 0);
    g_stdin_pointer = &g_standard_files[0];
    g_stdout_pointer = &g_standard_files[1];
    g_stderr_pointer = &g_standard_files[2];
}

static TitanBionicFile *allocate_stream(int fd, int flags) {
    if (fd < 0 || fd > SHRT_MAX) { errno = EMFILE; return NULL; }
    TitanBionicFile *stream = (TitanBionicFile *)calloc(1, sizeof(*stream));
    TitanBionicFileExt *extension = (TitanBionicFileExt *)calloc(1, sizeof(*extension));
    if (!stream || !extension) {
        free(stream);
        free(extension);
        errno = ENOMEM;
        return NULL;
    }
    initialize_stream(stream, extension, fd, flags, 1);
    return stream;
}

static void mark_stream_error(TitanBionicFile *stream) {
    if (stream) stream->flags = (int16_t)(stream->flags | TITAN_FILE_ERR);
}

static ssize_t read_stream_unlocked(TitanBionicFile *stream, void *buffer, size_t count) {
    if (!stream_valid(stream) || !(stream->flags & (TITAN_FILE_SRD | TITAN_FILE_SRW))) {
        errno = EBADF;
        mark_stream_error(stream);
        return -1;
    }
    size_t copied = 0;
    if (count && stream->ur > 0) {
        ((unsigned char *)buffer)[copied++] = stream->ubuf[0];
        stream->ur = 0;
        stream->up = NULL;
    }
    TitanBionicFileExt *extension = file_extension(stream);
    while (copied < count && extension &&
           extension->wide_pushback_pos < extension->wide_pushback_len) {
        ((unsigned char *)buffer)[copied++] =
            extension->wide_pushback[extension->wide_pushback_pos++];
    }
    if (extension && extension->wide_pushback_pos >= extension->wide_pushback_len) {
        extension->wide_pushback_pos = 0;
        extension->wide_pushback_len = 0;
    }
    if (copied == count) return (ssize_t)copied;
    long n = titan_guest_fs_read_guest(stream->file, (unsigned char *)buffer + copied,
                                       count - copied);
    if (n < 0) {
        mark_stream_error(stream);
        return copied ? (ssize_t)copied : (ssize_t)n;
    }
    if (n == 0) stream->flags = (int16_t)(stream->flags | TITAN_FILE_EOF);
    return (ssize_t)copied + (ssize_t)n;
}

static ssize_t write_stream_unlocked(TitanBionicFile *stream, const void *buffer,
                                     size_t count) {
    if (!stream_valid(stream) || !(stream->flags & (TITAN_FILE_SWR | TITAN_FILE_SRW))) {
        errno = EBADF;
        mark_stream_error(stream);
        return -1;
    }
    stream->ur = 0;
    stream->up = NULL;
    TitanBionicFileExt *extension = file_extension(stream);
    if (extension) {
        extension->wide_pushback_len = 0;
        extension->wide_pushback_pos = 0;
        memset(extension->mbstate, 0, sizeof(extension->mbstate));
    }
    long n = titan_guest_fs_write_guest(stream->file, buffer, count);
    if (n < 0 || (size_t)n != count) mark_stream_error(stream);
    return (ssize_t)n;
}

static int parse_open_mode(const char *mode, int *open_flags, int *stream_flags) {
    if (!mode || !mode[0] || !open_flags || !stream_flags) return -1;
    int flags;
    int sflags;
    switch (mode[0]) {
        case 'r': flags = O_RDONLY; sflags = TITAN_FILE_SRD; break;
        case 'w': flags = O_WRONLY | O_CREAT | O_TRUNC; sflags = TITAN_FILE_SWR; break;
        case 'a': flags = O_WRONLY | O_CREAT | O_APPEND; sflags = TITAN_FILE_SWR; break;
        default: return -1;
    }
    int plus = 0, exclusive = 0;
    for (size_t i = 1; mode[i]; ++i) {
        if (mode[i] == '+') {
            if (plus) return -1;
            plus = 1;
        } else if (mode[i] == 'x') {
            if (exclusive) return -1;
            exclusive = 1;
        } else if (mode[i] != 'b' && mode[i] != 'e' && mode[i] != 'c') {
            return -1;
        }
    }
    if (plus) {
        flags = (flags & ~(O_RDONLY | O_WRONLY)) | O_RDWR;
        sflags = TITAN_FILE_SRW;
    }
    if (exclusive) flags |= O_EXCL;
    *open_flags = flags;
    *stream_flags = sflags;
    return 0;
}

static TitanBionicFile *TITAN_GUEST_ABI guest_fopen(const char *path, const char *mode) {
    (void)pthread_once(&g_stdio_once, initialize_standard_streams);
    int open_flags, stream_flags;
    if (!path || parse_open_mode(mode, &open_flags, &stream_flags) != 0) {
        errno = EINVAL;
        return NULL;
    }
    int fd = titan_guest_fs_openat_guest(AT_FDCWD, path, open_flags, 0666u);
    if (fd < 0) return NULL;
    TitanBionicFile *stream = allocate_stream(fd, stream_flags);
    if (!stream) (void)titan_guest_fs_close_guest(fd);
    return stream;
}

static TitanBionicFile *TITAN_GUEST_ABI guest_fdopen(int fd, const char *mode) {
    (void)pthread_once(&g_stdio_once, initialize_standard_streams);
    int open_flags, stream_flags;
    if (parse_open_mode(mode, &open_flags, &stream_flags) != 0) {
        errno = EINVAL;
        return NULL;
    }
    int host_fd = titan_guest_fs_duplicate_host_fd(fd);
    if (host_fd < 0) return NULL;
    int actual_flags = fcntl(host_fd, F_GETFL);
    close(host_fd);
    if (actual_flags < 0) return NULL;
    int access = actual_flags & O_ACCMODE;
    if ((stream_flags & TITAN_FILE_SRD) && access == O_WRONLY) { errno = EINVAL; return NULL; }
    if ((stream_flags & TITAN_FILE_SWR) && access == O_RDONLY) { errno = EINVAL; return NULL; }
    if ((stream_flags & TITAN_FILE_SRW) && access != O_RDWR) { errno = EINVAL; return NULL; }
    return allocate_stream(fd, stream_flags);
}

static int TITAN_GUEST_ABI guest_fclose(TitanBionicFile *stream) {
    if (!stream_valid(stream)) { errno = EBADF; return EOF; }
    stream_lock(stream);
    TitanBionicFileExt *extension = file_extension(stream);
    int fd = stream->file;
    int owned = extension ? extension->owned : 0;
    stream->flags = 0;
    stream->file = -1;
    stream->ur = 0;
    stream_unlock(stream);
    int result = 0;
    if (owned) result = titan_guest_fs_close_guest(fd);
    if (owned && extension) {
        pthread_mutex_destroy(&extension->lock);
        free(extension);
        free(stream);
    }
    return result == 0 ? 0 : EOF;
}

static int TITAN_GUEST_ABI guest_fflush(TitanBionicFile *stream) {
    if (!stream) return 0;
    if (!stream_valid(stream)) { errno = EBADF; return EOF; }
    return 0;
}

static size_t TITAN_GUEST_ABI guest_fread(void *buffer, size_t size, size_t count,
                                          TitanBionicFile *stream) {
    if (!stream_valid(stream)) { errno = EBADF; return 0; }
    if (size == 0 || count == 0) return 0;
    if (count > SIZE_MAX / size) { errno = EOVERFLOW; mark_stream_error(stream); return 0; }
    size_t total = size * count;
    stream_lock(stream);
    ssize_t n = read_stream_unlocked(stream, buffer, total);
    if (n >= 0 && (size_t)n < total) stream->flags = (int16_t)(stream->flags | TITAN_FILE_EOF);
    stream_unlock(stream);
    return n > 0 ? (size_t)n / size : 0;
}

static size_t TITAN_GUEST_ABI guest_fwrite(const void *buffer, size_t size, size_t count,
                                           TitanBionicFile *stream) {
    if (!stream_valid(stream)) { errno = EBADF; return 0; }
    if (size == 0 || count == 0) return 0;
    if (count > SIZE_MAX / size) { errno = EOVERFLOW; mark_stream_error(stream); return 0; }
    size_t total = size * count;
    stream_lock(stream);
    ssize_t n = write_stream_unlocked(stream, buffer, total);
    stream_unlock(stream);
    return n > 0 ? (size_t)n / size : 0;
}

static int TITAN_GUEST_ABI guest_fseek(TitanBionicFile *stream, long offset, int whence) {
    if (!stream_valid(stream)) { errno = EBADF; return -1; }
    stream_lock(stream);
    TitanBionicFileExt *extension = file_extension(stream);
    if (whence == SEEK_CUR) {
        if (stream->ur > 0) --offset;
        if (extension && extension->wide_pushback_len > extension->wide_pushback_pos)
            offset -= (long)(extension->wide_pushback_len - extension->wide_pushback_pos);
    }
    long long position = titan_guest_fs_lseek_guest(stream->file, offset, whence);
    if (position < 0) {
        mark_stream_error(stream);
        stream_unlock(stream);
        return -1;
    }
    stream->ur = 0;
    stream->up = NULL;
    if (extension) {
        extension->wide_pushback_len = 0;
        extension->wide_pushback_pos = 0;
        memset(extension->mbstate, 0, sizeof(extension->mbstate));
    }
    stream->flags = (int16_t)(stream->flags & ~TITAN_FILE_EOF);
    stream->offset = (int32_t)position;
    stream->p = stream->nbuf;
    stream->r = 0;
    stream->w = 0;
    stream_unlock(stream);
    return 0;
}

static long TITAN_GUEST_ABI guest_ftell(TitanBionicFile *stream) {
    if (!stream_valid(stream)) { errno = EBADF; return -1L; }
    stream_lock(stream);
    long long position = titan_guest_fs_lseek_guest(stream->file, 0, SEEK_CUR);
    if (stream->ur > 0) --position;
    TitanBionicFileExt *extension = file_extension(stream);
    if (extension && extension->wide_pushback_len > extension->wide_pushback_pos)
        position -= (long long)(extension->wide_pushback_len - extension->wide_pushback_pos);
    stream_unlock(stream);
    if (position < 0 || position > LONG_MAX) { errno = EOVERFLOW; return -1L; }
    return (long)position;
}

static char *TITAN_GUEST_ABI guest_fgets(char *buffer, int size, TitanBionicFile *stream) {
    if (!buffer || size <= 0 || !stream_valid(stream)) {
        if (size < 0) errno = EINVAL;
        return NULL;
    }
    if (size == 1) { buffer[0] = '\0'; return buffer; }
    stream_lock(stream);
    int used = 0;
    while (used < size - 1) {
        unsigned char ch;
        ssize_t n = read_stream_unlocked(stream, &ch, 1u);
        if (n <= 0) break;
        buffer[used++] = (char)ch;
        if (ch == '\n') break;
    }
    stream_unlock(stream);
    if (used == 0) return NULL;
    buffer[used] = '\0';
    return buffer;
}

static int TITAN_GUEST_ABI guest_fputs(const char *text, TitanBionicFile *stream) {
    if (!text || !stream_valid(stream)) { errno = EINVAL; return EOF; }
    size_t length = strlen(text);
    stream_lock(stream);
    ssize_t n = write_stream_unlocked(stream, text, length);
    stream_unlock(stream);
    return n == (ssize_t)length ? 0 : EOF;
}

static int TITAN_GUEST_ABI guest_fputc(int character, TitanBionicFile *stream) {
    if (!stream_valid(stream)) { errno = EBADF; return EOF; }
    unsigned char ch = (unsigned char)character;
    stream_lock(stream);
    ssize_t n = write_stream_unlocked(stream, &ch, 1u);
    stream_unlock(stream);
    return n == 1 ? (int)ch : EOF;
}

static int TITAN_GUEST_ABI guest_fgetc(TitanBionicFile *stream) {
    if (!stream_valid(stream)) { errno = EBADF; return EOF; }
    unsigned char ch;
    stream_lock(stream);
    ssize_t n = read_stream_unlocked(stream, &ch, 1u);
    stream_unlock(stream);
    return n == 1 ? (int)ch : EOF;
}

static int TITAN_GUEST_ABI guest_getc(TitanBionicFile *stream) {
    return guest_fgetc(stream);
}

static int TITAN_GUEST_ABI guest_ungetc(int character, TitanBionicFile *stream) {
    if (character == EOF || !stream_valid(stream)) return EOF;
    stream_lock(stream);
    TitanBionicFileExt *extension = file_extension(stream);
    if (stream->ur > 0 || (extension &&
        extension->wide_pushback_pos < extension->wide_pushback_len)) {
        stream_unlock(stream);
        return EOF;
    }
    stream->ubuf[0] = (unsigned char)character;
    stream->up = stream->ubuf;
    stream->ur = 1;
    stream->r = 0;
    stream->p = stream->nbuf;
    stream->flags = (int16_t)(stream->flags & ~TITAN_FILE_EOF);
    stream_unlock(stream);
    return (unsigned char)character;
}

static wint_t TITAN_GUEST_ABI guest_fgetwc(TitanBionicFile *stream) {
    if (!stream_valid(stream)) { errno = EBADF; return WEOF; }
    TitanBionicFileExt *extension = file_extension(stream);
    if (!extension) return WEOF;
    stream_lock(stream);
    wchar_t value = 0;
    for (size_t i = 0; i < 4u; ++i) {
        unsigned char byte = 0;
        ssize_t n = read_stream_unlocked(stream, &byte, 1u);
        if (n != 1) {
            memset(extension->mbstate, 0, sizeof(extension->mbstate));
            if (i != 0) { errno = EILSEQ; mark_stream_error(stream); }
            stream_unlock(stream);
            return WEOF;
        }
        size_t converted = titan_guest_locale_mbrtowc(&value, (const char *)&byte,
                                                       1u, extension->mbstate);
        if (converted == (size_t)-2) continue;
        if (converted == (size_t)-1) {
            memset(extension->mbstate, 0, sizeof(extension->mbstate));
            mark_stream_error(stream);
            stream_unlock(stream);
            return WEOF;
        }
        memset(extension->mbstate, 0, sizeof(extension->mbstate));
        stream_unlock(stream);
        return (wint_t)value;
    }
    memset(extension->mbstate, 0, sizeof(extension->mbstate));
    mark_stream_error(stream);
    stream_unlock(stream);
    errno = EILSEQ;
    return WEOF;
}
static wint_t TITAN_GUEST_ABI guest_getwc(TitanBionicFile *stream) {
    return guest_fgetwc(stream);
}
static wint_t TITAN_GUEST_ABI guest_fputwc(wchar_t value, TitanBionicFile *stream) {
    if (!stream_valid(stream)) { errno = EBADF; return WEOF; }
    TitanBionicFileExt *extension = file_extension(stream);
    if (!extension) return WEOF;
    char bytes[4];
    stream_lock(stream);
    size_t count = titan_guest_locale_wcrtomb(bytes, value, extension->mbstate);
    if (count == (size_t)-1 || count > sizeof(bytes)) {
        mark_stream_error(stream);
        stream_unlock(stream);
        return WEOF;
    }
    ssize_t written = write_stream_unlocked(stream, bytes, count);
    stream_unlock(stream);
    return written == (ssize_t)count ? (wint_t)value : WEOF;
}
static wint_t TITAN_GUEST_ABI guest_ungetwc(wint_t value, TitanBionicFile *stream) {
    if (value == WEOF || !stream_valid(stream) ||
        !(stream->flags & (TITAN_FILE_SRD | TITAN_FILE_SRW))) return WEOF;
    TitanBionicFileExt *extension = file_extension(stream);
    if (!extension) return WEOF;
    char bytes[4];
    unsigned char state[4] = {0};
    size_t count = titan_guest_locale_wcrtomb(bytes, (wchar_t)value, state);
    if (count == (size_t)-1 || count > sizeof(extension->wide_pushback)) return WEOF;
    stream_lock(stream);
    if (stream->ur > 0 ||
        extension->wide_pushback_pos < extension->wide_pushback_len) {
        stream_unlock(stream);
        return WEOF;
    }
    memcpy(extension->wide_pushback, bytes, count);
    extension->wide_pushback_len = (unsigned char)count;
    extension->wide_pushback_pos = 0;
    memset(extension->mbstate, 0, sizeof(extension->mbstate));
    stream->flags = (int16_t)(stream->flags & ~TITAN_FILE_EOF);
    stream_unlock(stream);
    return value;
}

static int TITAN_GUEST_ABI guest_feof(TitanBionicFile *stream) {
    return stream && (stream->flags & TITAN_FILE_EOF) != 0;
}
static int TITAN_GUEST_ABI guest_ferror(TitanBionicFile *stream) {
    return stream && (stream->flags & TITAN_FILE_ERR) != 0;
}
static int TITAN_GUEST_ABI guest_fileno(TitanBionicFile *stream) {
    if (!stream_valid(stream)) { errno = EBADF; return -1; }
    return stream->file;
}

static int TITAN_GUEST_ABI guest_fseeko(TitanBionicFile *stream, long offset, int whence) {
    return guest_fseek(stream, offset, whence);
}
static long TITAN_GUEST_ABI guest_ftello(TitanBionicFile *stream) {
    return guest_ftell(stream);
}

static int TITAN_GUEST_ABI guest_vsnprintf(char *destination, size_t size,
                                            const char *format, va_list arguments) {
    return vsnprintf(destination, size, format, arguments);
}
static int TITAN_GUEST_ABI guest_snprintf(char *destination, size_t size,
                                           const char *format, ...) {
    va_list arguments;
    va_start(arguments, format);
    int result = vsnprintf(destination, size, format, arguments);
    va_end(arguments);
    return result;
}

static int TITAN_GUEST_ABI guest_vfprintf(TitanBionicFile *stream,
                                           const char *format, va_list arguments) {
    if (!stream_valid(stream) || !format) { errno = EINVAL; return -1; }
    va_list copy;
    va_copy(copy, arguments);
    int needed = vsnprintf(NULL, 0, format, copy);
    va_end(copy);
    if (needed < 0) return -1;
    char *buffer = (char *)malloc((size_t)needed + 1u);
    if (!buffer) return -1;
    va_copy(copy, arguments);
    int rendered = vsnprintf(buffer, (size_t)needed + 1u, format, copy);
    va_end(copy);
    if (rendered < 0) { free(buffer); return -1; }
    stream_lock(stream);
    ssize_t written = write_stream_unlocked(stream, buffer, (size_t)rendered);
    stream_unlock(stream);
    free(buffer);
    return written == rendered ? rendered : -1;
}

static int TITAN_GUEST_ABI guest_fprintf(TitanBionicFile *stream,
                                          const char *format, ...) {
    va_list arguments;
    va_start(arguments, format);
    int result = guest_vfprintf(stream, format, arguments);
    va_end(arguments);
    return result;
}
static int TITAN_GUEST_ABI guest_printf(const char *format, ...) {
    (void)pthread_once(&g_stdio_once, initialize_standard_streams);
    va_list arguments;
    va_start(arguments, format);
    int result = guest_vfprintf(g_stdout_pointer, format, arguments);
    va_end(arguments);
    return result;
}
static int TITAN_GUEST_ABI guest_puts(const char *text) {
    (void)pthread_once(&g_stdio_once, initialize_standard_streams);
    if (guest_fputs(text, g_stdout_pointer) == EOF ||
        guest_fputc('\n', g_stdout_pointer) == EOF) return EOF;
    return 0;
}
static int TITAN_GUEST_ABI guest_putchar(int character) {
    (void)pthread_once(&g_stdio_once, initialize_standard_streams);
    return guest_fputc(character, g_stdout_pointer);
}

static int TITAN_GUEST_ABI guest_vasprintf(char **result, const char *format,
                                            va_list arguments) {
    if (!result || !format) { errno = EINVAL; return -1; }
    *result = NULL;
    va_list copy;
    va_copy(copy, arguments);
    int needed = vsnprintf(NULL, 0, format, copy);
    va_end(copy);
    if (needed < 0) return -1;
    char *buffer = (char *)malloc((size_t)needed + 1u);
    if (!buffer) return -1;
    va_copy(copy, arguments);
    int rendered = vsnprintf(buffer, (size_t)needed + 1u, format, copy);
    va_end(copy);
    if (rendered < 0) { free(buffer); return -1; }
    *result = buffer;
    return rendered;
}
static int TITAN_GUEST_ABI guest_asprintf(char **result, const char *format, ...) {
    va_list arguments;
    va_start(arguments, format);
    int rendered = guest_vasprintf(result, format, arguments);
    va_end(arguments);
    return rendered;
}
static int TITAN_GUEST_ABI guest_sscanf(const char *input, const char *format, ...) {
    va_list arguments;
    va_start(arguments, format);
    int result = vsscanf(input, format, arguments);
    va_end(arguments);
    return result;
}
static int TITAN_GUEST_ABI guest_vsscanf(const char *input, const char *format,
                                          va_list arguments) {
    return vsscanf(input, format, arguments);
}

static void TITAN_GUEST_ABI guest_setbuf(TitanBionicFile *stream, char *buffer) {
    (void)stream;
    (void)buffer;
}

static char *TITAN_GUEST_ABI guest_fgets_chk(char *buffer, int size,
                                              TitanBionicFile *stream,
                                              size_t buffer_size) {
    if (size < 0 || (size_t)size > buffer_size) abort();
    return guest_fgets(buffer, size, stream);
}
static size_t TITAN_GUEST_ABI guest_fwrite_chk(const void *buffer, size_t size,
                                                size_t count, TitanBionicFile *stream,
                                                size_t buffer_size) {
    if (size != 0 && count > SIZE_MAX / size) abort();
    if (size * count > buffer_size) abort();
    return guest_fwrite(buffer, size, count, stream);
}

size_t titan_guest_stdio_append_symbols(DynLibFunction *symbols,
                                        size_t capacity,
                                        size_t current_count) {
    static const size_t required = 41u;
    if (!symbols || current_count > capacity || capacity - current_count < required)
        return 0;
    (void)pthread_once(&g_stdio_once, initialize_standard_streams);
    DynLibFunction entries[41] = {
        {(char *)"__sF", (uintptr_t)&g_standard_files[0]},
        {(char *)"stdin", (uintptr_t)&g_stdin_pointer},
        {(char *)"stdout", (uintptr_t)&g_stdout_pointer},
        {(char *)"stderr", (uintptr_t)&g_stderr_pointer},
        {(char *)"fopen", (uintptr_t)&guest_fopen},
        {(char *)"fdopen", (uintptr_t)&guest_fdopen},
        {(char *)"fclose", (uintptr_t)&guest_fclose},
        {(char *)"fflush", (uintptr_t)&guest_fflush},
        {(char *)"fread", (uintptr_t)&guest_fread},
        {(char *)"fwrite", (uintptr_t)&guest_fwrite},
        {(char *)"fseek", (uintptr_t)&guest_fseek},
        {(char *)"fseeko", (uintptr_t)&guest_fseeko},
        {(char *)"ftell", (uintptr_t)&guest_ftell},
        {(char *)"ftello", (uintptr_t)&guest_ftello},
        {(char *)"fgets", (uintptr_t)&guest_fgets},
        {(char *)"fputs", (uintptr_t)&guest_fputs},
        {(char *)"fputc", (uintptr_t)&guest_fputc},
        {(char *)"getc", (uintptr_t)&guest_getc},
        {(char *)"fgetc", (uintptr_t)&guest_fgetc},
        {(char *)"ungetc", (uintptr_t)&guest_ungetc},
        {(char *)"feof", (uintptr_t)&guest_feof},
        {(char *)"ferror", (uintptr_t)&guest_ferror},
        {(char *)"fileno", (uintptr_t)&guest_fileno},
        {(char *)"fprintf", (uintptr_t)&guest_fprintf},
        {(char *)"vfprintf", (uintptr_t)&guest_vfprintf},
        {(char *)"printf", (uintptr_t)&guest_printf},
        {(char *)"puts", (uintptr_t)&guest_puts},
        {(char *)"putchar", (uintptr_t)&guest_putchar},
        {(char *)"snprintf", (uintptr_t)&guest_snprintf},
        {(char *)"vsnprintf", (uintptr_t)&guest_vsnprintf},
        {(char *)"asprintf", (uintptr_t)&guest_asprintf},
        {(char *)"vasprintf", (uintptr_t)&guest_vasprintf},
        {(char *)"sscanf", (uintptr_t)&guest_sscanf},
        {(char *)"vsscanf", (uintptr_t)&guest_vsscanf},
        {(char *)"__fgets_chk", (uintptr_t)&guest_fgets_chk},
        {(char *)"__fwrite_chk", (uintptr_t)&guest_fwrite_chk},
        {(char *)"setbuf", (uintptr_t)&guest_setbuf},
        {(char *)"fgetwc", (uintptr_t)&guest_fgetwc},
        {(char *)"fputwc", (uintptr_t)&guest_fputwc},
        {(char *)"getwc", (uintptr_t)&guest_getwc},
        {(char *)"ungetwc", (uintptr_t)&guest_ungetwc}
    };
    memcpy(symbols + current_count, entries, sizeof(entries));
    return required;
}
