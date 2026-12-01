#define _GNU_SOURCE
#include "titan_guest_zlib.h"
#include "titan_abi_bridge.h"

#include <limits.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>
#include <zlib.h>

/* Android's minSdk is API 29. The 32-bit Android z_stream ABI used by the
 * API-29 zlib interface is 14 32-bit words. Never reinterpret a different
 * layout as this guest structure. On 64-bit host self-tests, the host zlib
 * layout is used only to test the forwarding wrappers themselves. */
#if UINTPTR_MAX == UINT32_MAX
_Static_assert(sizeof(z_stream) == 56, "unexpected 32-bit z_stream ABI");
_Static_assert(offsetof(z_stream, next_in) == 0, "z_stream.next_in offset");
_Static_assert(offsetof(z_stream, avail_in) == 4, "z_stream.avail_in offset");
_Static_assert(offsetof(z_stream, total_in) == 8, "z_stream.total_in offset");
_Static_assert(offsetof(z_stream, next_out) == 12, "z_stream.next_out offset");
_Static_assert(offsetof(z_stream, avail_out) == 16, "z_stream.avail_out offset");
_Static_assert(offsetof(z_stream, total_out) == 20, "z_stream.total_out offset");
_Static_assert(offsetof(z_stream, msg) == 24, "z_stream.msg offset");
_Static_assert(offsetof(z_stream, state) == 28, "z_stream.state offset");
_Static_assert(offsetof(z_stream, zalloc) == 32, "z_stream.zalloc offset");
_Static_assert(offsetof(z_stream, zfree) == 36, "z_stream.zfree offset");
_Static_assert(offsetof(z_stream, opaque) == 40, "z_stream.opaque offset");
_Static_assert(offsetof(z_stream, data_type) == 44, "z_stream.data_type offset");
_Static_assert(offsetof(z_stream, adler) == 48, "z_stream.adler offset");
_Static_assert(offsetof(z_stream, reserved) == 52, "z_stream.reserved offset");
#endif

#define ZLIB_GUEST_RET(name, ret, params, args) \
    static ret TITAN_GUEST_ABI guest_##name params { return name args; }

static const char *TITAN_GUEST_ABI guest_zlibVersion(void) {
    return zlibVersion();
}

static int guest_version_and_size_are_compatible(const char *version,
                                                  int stream_size) {
    return version != NULL &&
           version[0] == ZLIB_VERSION[0] &&
           stream_size == (int)sizeof(z_stream);
}

static int TITAN_GUEST_ABI guest_deflateInit_(z_streamp stream, int level,
                                               const char *version,
                                               int stream_size) {
    if (!guest_version_and_size_are_compatible(version, stream_size))
        return Z_VERSION_ERROR;
    return deflateInit_(stream, level, ZLIB_VERSION, (int)sizeof(z_stream));
}

static int TITAN_GUEST_ABI guest_deflateInit2_(z_streamp stream, int level,
                                                int method, int window_bits,
                                                int mem_level, int strategy,
                                                const char *version,
                                                int stream_size) {
    if (!guest_version_and_size_are_compatible(version, stream_size))
        return Z_VERSION_ERROR;
    return deflateInit2_(stream, level, method, window_bits, mem_level,
                         strategy, ZLIB_VERSION, (int)sizeof(z_stream));
}

static int TITAN_GUEST_ABI guest_inflateInit_(z_streamp stream,
                                               const char *version,
                                               int stream_size) {
    if (!guest_version_and_size_are_compatible(version, stream_size))
        return Z_VERSION_ERROR;
    return inflateInit_(stream, ZLIB_VERSION, (int)sizeof(z_stream));
}

static int TITAN_GUEST_ABI guest_inflateInit2_(z_streamp stream,
                                                int window_bits,
                                                const char *version,
                                                int stream_size) {
    if (!guest_version_and_size_are_compatible(version, stream_size))
        return Z_VERSION_ERROR;
    return inflateInit2_(stream, window_bits, ZLIB_VERSION,
                         (int)sizeof(z_stream));
}

ZLIB_GUEST_RET(deflate, int, (z_streamp stream, int flush), (stream, flush))
ZLIB_GUEST_RET(deflateEnd, int, (z_streamp stream), (stream))
ZLIB_GUEST_RET(deflateReset, int, (z_streamp stream), (stream))
ZLIB_GUEST_RET(deflateSetDictionary, int,
               (z_streamp stream, const Bytef *dictionary, uInt length),
               (stream, dictionary, length))
ZLIB_GUEST_RET(deflateCopy, int, (z_streamp dest, z_streamp source),
               (dest, source))
ZLIB_GUEST_RET(deflateParams, int, (z_streamp stream, int level, int strategy),
               (stream, level, strategy))
ZLIB_GUEST_RET(deflateBound, uLong, (z_streamp stream, uLong source_length),
               (stream, source_length))

ZLIB_GUEST_RET(inflate, int, (z_streamp stream, int flush), (stream, flush))
ZLIB_GUEST_RET(inflateEnd, int, (z_streamp stream), (stream))
ZLIB_GUEST_RET(inflateReset, int, (z_streamp stream), (stream))
ZLIB_GUEST_RET(inflateReset2, int, (z_streamp stream, int window_bits),
               (stream, window_bits))
ZLIB_GUEST_RET(inflateSetDictionary, int,
               (z_streamp stream, const Bytef *dictionary, uInt length),
               (stream, dictionary, length))
ZLIB_GUEST_RET(inflateSync, int, (z_streamp stream), (stream))
ZLIB_GUEST_RET(inflateCopy, int, (z_streamp dest, z_streamp source),
               (dest, source))
ZLIB_GUEST_RET(inflateGetHeader, int, (z_streamp stream, gz_headerp header),
               (stream, header))

ZLIB_GUEST_RET(compress, int,
               (Bytef *dest, uLongf *dest_length, const Bytef *source,
                uLong source_length),
               (dest, dest_length, source, source_length))
ZLIB_GUEST_RET(compress2, int,
               (Bytef *dest, uLongf *dest_length, const Bytef *source,
                uLong source_length, int level),
               (dest, dest_length, source, source_length, level))
ZLIB_GUEST_RET(compressBound, uLong, (uLong source_length), (source_length))
ZLIB_GUEST_RET(uncompress, int,
               (Bytef *dest, uLongf *dest_length, const Bytef *source,
                uLong source_length),
               (dest, dest_length, source, source_length))
ZLIB_GUEST_RET(uncompress2, int,
               (Bytef *dest, uLongf *dest_length, const Bytef *source,
                uLong *source_length),
               (dest, dest_length, source, source_length))
ZLIB_GUEST_RET(crc32, uLong,
               (uLong crc, const Bytef *buffer, uInt length),
               (crc, buffer, length))
ZLIB_GUEST_RET(crc32_combine, uLong,
               (uLong crc1, uLong crc2, z_off_t length2),
               (crc1, crc2, length2))
ZLIB_GUEST_RET(adler32, uLong,
               (uLong adler, const Bytef *buffer, uInt length),
               (adler, buffer, length))
ZLIB_GUEST_RET(adler32_combine, uLong,
               (uLong adler1, uLong adler2, z_off_t length2),
               (adler1, adler2, length2))
ZLIB_GUEST_RET(zError, const char *, (int error), (error))

#define ZENTRY(name) { (char *)#name, (uintptr_t)&guest_##name }

size_t titan_guest_zlib_append_symbols(DynLibFunction *out,
                                       size_t capacity,
                                       size_t offset) {
    static DynLibFunction entries[] = {
        ZENTRY(zlibVersion),
        ZENTRY(deflateInit_),
        ZENTRY(deflateInit2_),
        ZENTRY(deflate),
        ZENTRY(deflateEnd),
        ZENTRY(deflateReset),
        ZENTRY(deflateSetDictionary),
        ZENTRY(deflateCopy),
        ZENTRY(deflateParams),
        ZENTRY(deflateBound),
        ZENTRY(inflateInit_),
        ZENTRY(inflateInit2_),
        ZENTRY(inflate),
        ZENTRY(inflateEnd),
        ZENTRY(inflateReset),
        ZENTRY(inflateReset2),
        ZENTRY(inflateSetDictionary),
        ZENTRY(inflateSync),
        ZENTRY(inflateCopy),
        ZENTRY(inflateGetHeader),
        ZENTRY(compress),
        ZENTRY(compress2),
        ZENTRY(compressBound),
        ZENTRY(uncompress),
        ZENTRY(uncompress2),
        ZENTRY(crc32),
        ZENTRY(crc32_combine),
        ZENTRY(adler32),
        ZENTRY(adler32_combine),
        ZENTRY(zError)
    };
    const size_t count = sizeof(entries) / sizeof(entries[0]);
    if (!out || offset > capacity || count > capacity - offset ||
        !zlibVersion() || zlibVersion()[0] != ZLIB_VERSION[0])
        return 0;
#if UINTPTR_MAX == UINT32_MAX
    /* The target app declares minSdk 29 (Android 10), whose platform zlib
     * baseline is 1.2.11. A different host version may change z_stream
     * details; omit these exports rather than risk a false ABI match. */
    if (strcmp(zlibVersion(), "1.2.11") != 0) return 0;
#endif
    memcpy(out + offset, entries, sizeof(entries));
    return count;
}
