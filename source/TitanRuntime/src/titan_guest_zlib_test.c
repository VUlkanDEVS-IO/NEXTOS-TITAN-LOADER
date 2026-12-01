#include "titan_guest_zlib.h"
#include "titan_abi_bridge.h"

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <zlib.h>

typedef const char *(TITAN_GUEST_ABI *GuestZlibVersion)(void);
typedef int (TITAN_GUEST_ABI *GuestDeflateInit2)(z_streamp, int, int, int,
                                                  int, int, const char *, int);
typedef int (TITAN_GUEST_ABI *GuestDeflate)(z_streamp, int);
typedef int (TITAN_GUEST_ABI *GuestDeflateEnd)(z_streamp);
typedef int (TITAN_GUEST_ABI *GuestInflateInit2)(z_streamp, int,
                                                  const char *, int);
typedef int (TITAN_GUEST_ABI *GuestInflate)(z_streamp, int);
typedef int (TITAN_GUEST_ABI *GuestInflateEnd)(z_streamp);
typedef int (TITAN_GUEST_ABI *GuestCompress2)(Bytef *, uLongf *,
                                               const Bytef *, uLong, int);
typedef int (TITAN_GUEST_ABI *GuestUncompress)(Bytef *, uLongf *,
                                                const Bytef *, uLong);
typedef uLong (TITAN_GUEST_ABI *GuestCrc32)(uLong, const Bytef *, uInt);
typedef uLong (TITAN_GUEST_ABI *GuestAdler32)(uLong, const Bytef *, uInt);

static unsigned g_alloc_calls;
static unsigned g_free_calls;

static voidpf TITAN_GUEST_ABI guest_zalloc(voidpf opaque, uInt items, uInt size) {
    (void)opaque;
    ++g_alloc_calls;
    if (items != 0 && size > UINT32_MAX / items) return Z_NULL;
    return calloc(items, size);
}

static void TITAN_GUEST_ABI guest_zfree(voidpf opaque, voidpf address) {
    (void)opaque;
    ++g_free_calls;
    free(address);
}

static uintptr_t find_symbol(const DynLibFunction *symbols, size_t count,
                             const char *name) {
    for (size_t i = 0; i < count; ++i)
        if (symbols[i].symbol && strcmp(symbols[i].symbol, name) == 0)
            return symbols[i].func;
    return 0;
}

int main(void) {
    DynLibFunction symbols[64];
    memset(symbols, 0, sizeof(symbols));
    size_t count = titan_guest_zlib_append_symbols(symbols, 64, 0);
    if (count != 30u) return 1;

    GuestZlibVersion version = (GuestZlibVersion)find_symbol(symbols, count, "zlibVersion");
    GuestDeflateInit2 deflate_init = (GuestDeflateInit2)find_symbol(symbols, count, "deflateInit2_");
    GuestDeflate deflate_fn = (GuestDeflate)find_symbol(symbols, count, "deflate");
    GuestDeflateEnd deflate_end = (GuestDeflateEnd)find_symbol(symbols, count, "deflateEnd");
    GuestInflateInit2 inflate_init = (GuestInflateInit2)find_symbol(symbols, count, "inflateInit2_");
    GuestInflate inflate_fn = (GuestInflate)find_symbol(symbols, count, "inflate");
    GuestInflateEnd inflate_end = (GuestInflateEnd)find_symbol(symbols, count, "inflateEnd");
    GuestCompress2 compress2_fn = (GuestCompress2)find_symbol(symbols, count, "compress2");
    GuestUncompress uncompress_fn = (GuestUncompress)find_symbol(symbols, count, "uncompress");
    GuestCrc32 crc32_fn = (GuestCrc32)find_symbol(symbols, count, "crc32");
    GuestAdler32 adler32_fn = (GuestAdler32)find_symbol(symbols, count, "adler32");

    if (!version || !deflate_init || !deflate_fn || !deflate_end ||
        !inflate_init || !inflate_fn || !inflate_end || !compress2_fn ||
        !uncompress_fn || !crc32_fn || !adler32_fn) return 2;
    if (!version() || version()[0] != '1') return 3;

    static const Bytef known[] = "123456789";
    if (crc32_fn(0, known, 9) != 0xcbf43926UL) return 4;
    if (adler32_fn(1, (const Bytef *)"Wikipedia", 9) != 0x11e60398UL) return 5;

    {
        static const Bytef input[] =
            "NEXTOS Titan zlib guest-PCS stream test: Android ARM32 to ARMHF.";
        Bytef compressed[512];
        Bytef restored[512];
        uLongf compressed_size = sizeof(compressed);
        uLongf restored_size = sizeof(restored);
        if (compress2_fn(compressed, &compressed_size, input,
                         (uLong)(sizeof(input) - 1u), Z_BEST_COMPRESSION) != Z_OK)
            return 6;
        if (uncompress_fn(restored, &restored_size, compressed,
                          (uLong)compressed_size) != Z_OK)
            return 7;
        if (restored_size != sizeof(input) - 1u ||
            memcmp(restored, input, sizeof(input) - 1u) != 0) return 8;
    }

    {
        static const Bytef input[] =
            "Streaming APIs preserve z_stream state and return real zlib results.";
        Bytef compressed[512];
        Bytef restored[512];
        z_stream stream;
        z_stream decoder;
        int result;
        memset(&stream, 0, sizeof(stream));
        memset(&decoder, 0, sizeof(decoder));
        stream.zalloc = (alloc_func)guest_zalloc;
        stream.zfree = (free_func)guest_zfree;
        stream.next_in = (Bytef *)input;
        stream.avail_in = (uInt)(sizeof(input) - 1u);
        stream.next_out = compressed;
        stream.avail_out = (uInt)sizeof(compressed);
        if (deflate_init(&stream, Z_BEST_COMPRESSION, Z_DEFLATED, MAX_WBITS,
                         8, Z_DEFAULT_STRATEGY, ZLIB_VERSION,
                         (int)sizeof(z_stream)) != Z_OK) return 9;
        result = deflate_fn(&stream, Z_FINISH);
        if (result != Z_STREAM_END) return 10;
        uInt compressed_size = stream.avail_out <= sizeof(compressed)
            ? (uInt)(sizeof(compressed) - stream.avail_out) : 0;
        if (compressed_size == 0 || g_alloc_calls == 0) return 11;
        if (deflate_end(&stream) != Z_OK || g_free_calls == 0) return 12;

        decoder.next_in = compressed;
        decoder.avail_in = compressed_size;
        decoder.next_out = restored;
        decoder.avail_out = (uInt)sizeof(restored);
        if (inflate_init(&decoder, MAX_WBITS, ZLIB_VERSION,
                         (int)sizeof(z_stream)) != Z_OK) return 13;
        result = inflate_fn(&decoder, Z_FINISH);
        if (result != Z_STREAM_END) return 14;
        uInt restored_size = (uInt)sizeof(restored) - decoder.avail_out;
        if (restored_size != sizeof(input) - 1u ||
            memcmp(restored, input, restored_size) != 0) return 15;
        if (inflate_end(&decoder) != Z_OK) return 16;
    }

    {
        z_stream stream;
        memset(&stream, 0, sizeof(stream));
        if (deflate_init(&stream, Z_DEFAULT_COMPRESSION, Z_DEFLATED, MAX_WBITS,
                         8, Z_DEFAULT_STRATEGY, "9.9.9",
                         (int)sizeof(z_stream)) != Z_VERSION_ERROR) return 17;
        if (deflate_init(&stream, Z_DEFAULT_COMPRESSION, Z_DEFLATED, MAX_WBITS,
                         8, Z_DEFAULT_STRATEGY, ZLIB_VERSION,
                         (int)sizeof(z_stream) + 4) != Z_VERSION_ERROR) return 18;
    }

#if UINTPTR_MAX == UINT32_MAX
    if (sizeof(z_stream) != 56u) return 19;
    if (strcmp(version(), "1.2.11") != 0) return 20;
#endif
    puts("Titan zlib guest-PCS API, stream ABI, callbacks and compression tests: PASS");
    return 0;
}
