#define _GNU_SOURCE
#define _FILE_OFFSET_BITS 64
#include "titan_guest_assets.h"
#include "titan_abi_bridge.h"
#include "titan_guest_fs.h"

#include <fcntl.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/types.h>
#include <unistd.h>
#include <zlib.h>

typedef void *(TITAN_GUEST_ABI *GuestFromJava)(void *, void *);
typedef void *(TITAN_GUEST_ABI *GuestAssetOpen)(void *, const char *, int);
typedef void (TITAN_GUEST_ABI *GuestAssetClose)(void *);
typedef int32_t (TITAN_GUEST_ABI *GuestAssetGetLength)(void *);
typedef const void *(TITAN_GUEST_ABI *GuestAssetGetBuffer)(void *);
typedef int (TITAN_GUEST_ABI *GuestAssetIsAllocated)(void *);
typedef int (TITAN_GUEST_ABI *GuestAssetOpenFd64)(void *, int64_t *, int64_t *);
typedef int64_t (TITAN_GUEST_ABI *GuestAssetSeek64)(void *, int64_t, int);
typedef int64_t (TITAN_GUEST_ABI *GuestAssetGetLength64)(void *);
typedef int64_t (TITAN_GUEST_ABI *GuestAssetGetRemaining64)(void *);
typedef int (TITAN_GUEST_ABI *GuestAssetRead)(void *, void *, size_t);

static void put16(unsigned char *p, uint16_t v) {
    p[0] = (unsigned char)v; p[1] = (unsigned char)(v >> 8);
}
static void put32(unsigned char *p, uint32_t v) {
    p[0] = (unsigned char)v; p[1] = (unsigned char)(v >> 8);
    p[2] = (unsigned char)(v >> 16); p[3] = (unsigned char)(v >> 24);
}
static int write_all(int fd, const void *buffer, size_t length) {
    const unsigned char *p = (const unsigned char *)buffer;
    size_t done = 0;
    while (done < length) {
        ssize_t n = write(fd, p + done, length - done);
        if (n < 0) return -1;
        if (n == 0) return -1;
        done += (size_t)n;
    }
    return 0;
}
static int make_zip(const char *path, const char *entry, const unsigned char *data,
                    size_t data_size) {
    int fd = open(path, O_WRONLY | O_TRUNC);
    if (fd < 0) return -1;
    z_stream stream;
    memset(&stream, 0, sizeof(stream));
    if (deflateInit2(&stream, Z_BEST_COMPRESSION, Z_DEFLATED,
                     -MAX_WBITS, 8, Z_DEFAULT_STRATEGY) != Z_OK) {
        close(fd); return -1;
    }
    uLong bound = deflateBound(&stream, (uLong)data_size);
    unsigned char *compressed = (unsigned char *)malloc((size_t)bound);
    if (!compressed) { deflateEnd(&stream); close(fd); return -1; }
    stream.next_in = (Bytef *)data;
    stream.avail_in = (uInt)data_size;
    stream.next_out = compressed;
    stream.avail_out = (uInt)bound;
    int zr = deflate(&stream, Z_FINISH);
    if (zr != Z_STREAM_END) {
        free(compressed); deflateEnd(&stream); close(fd); return -1;
    }
    uint32_t compressed_size = (uint32_t)stream.total_out;
    deflateEnd(&stream);

    size_t name_length = strlen(entry);
    uint32_t crc = (uint32_t)crc32(0L, data, (uInt)data_size);
    unsigned char local[30] = {0};
    put32(local, 0x04034b50u); put16(local + 4, 20); put16(local + 8, 8);
    put32(local + 14, crc); put32(local + 18, compressed_size);
    put32(local + 22, (uint32_t)data_size); put16(local + 26, (uint16_t)name_length);
    if (write_all(fd, local, sizeof(local)) || write_all(fd, entry, name_length) ||
        write_all(fd, compressed, compressed_size)) {
        free(compressed); close(fd); return -1;
    }
    uint32_t central_offset = (uint32_t)(30u + name_length + compressed_size);
    unsigned char central[46] = {0};
    put32(central, 0x02014b50u); put16(central + 4, 20); put16(central + 6, 20);
    put16(central + 10, 8); put32(central + 16, crc);
    put32(central + 20, compressed_size); put32(central + 24, (uint32_t)data_size);
    put16(central + 28, (uint16_t)name_length);
    if (write_all(fd, central, sizeof(central)) || write_all(fd, entry, name_length)) {
        free(compressed); close(fd); return -1;
    }
    uint32_t central_size = (uint32_t)(46u + name_length);
    unsigned char eocd[22] = {0};
    put32(eocd, 0x06054b50u); put16(eocd + 8, 1); put16(eocd + 10, 1);
    put32(eocd + 12, central_size); put32(eocd + 16, central_offset);
    int result = write_all(fd, eocd, sizeof(eocd));
    free(compressed);
    close(fd);
    return result;
}

int main(void) {
    static const unsigned char payload[] = "Hello Titan asset manager";
    char path[] = "/tmp/titan-asset-test-XXXXXX";
    int temp = mkstemp(path);
    if (temp < 0) return 1;
    close(temp);
    if (make_zip(path, "assets/hello.txt", payload, sizeof(payload) - 1u) != 0) return 2;
    const char *paths[] = {path};
    if (titan_guest_fs_init("/tmp") != 0) return 3;
    if (titan_guest_assets_init(paths, 1u) != 0) return 4;

    DynLibFunction table[11] = {{0}};
    if (titan_guest_assets_append_symbols(table, 11u, 0u) != 11u) return 5;
    GuestFromJava from_java = (GuestFromJava)table[0].func;
    GuestAssetOpen open_asset = (GuestAssetOpen)table[1].func;
    GuestAssetClose close_asset = (GuestAssetClose)table[2].func;
    GuestAssetGetBuffer get_buffer = (GuestAssetGetBuffer)table[3].func;
    GuestAssetGetLength get_length = (GuestAssetGetLength)table[4].func;
    GuestAssetIsAllocated is_allocated = (GuestAssetIsAllocated)table[5].func;
    GuestAssetOpenFd64 open_fd = (GuestAssetOpenFd64)table[6].func;
    GuestAssetSeek64 seek64 = (GuestAssetSeek64)table[7].func;
    GuestAssetGetLength64 get_length64 = (GuestAssetGetLength64)table[8].func;
    GuestAssetGetRemaining64 remaining64 = (GuestAssetGetRemaining64)table[9].func;
    GuestAssetRead read_asset = (GuestAssetRead)table[10].func;
    int token = 7;
    if (titan_guest_assets_bind_java_manager(&token) != 0) return 6;
    void *manager = from_java(NULL, &token);
    if (!manager || from_java(NULL, (void *)0x1234) != NULL) return 7;

    void *asset = open_asset(manager, "hello.txt", 2);
    if (!asset) return 10;
    size_t payload_size = sizeof(payload) - 1u;
    if (get_length(asset) != (int32_t)payload_size ||
        get_length64(asset) != (int64_t)payload_size ||
        remaining64(asset) != (int64_t)payload_size) return 8;

    char first[6] = {0};
    if (read_asset(asset, first, 5u) != 5 || memcmp(first, "Hello", 5u) != 0) return 9;
    if (remaining64(asset) != (int64_t)payload_size - 5) return 10;
    if (seek64(asset, 6, SEEK_SET) != 6) return 11;
    char middle[6] = {0};
    if (read_asset(asset, middle, 5u) != 5 || memcmp(middle, "Titan", 5u) != 0) return 12;
    if (seek64(asset, 0, SEEK_SET) != 0) return 13;

    const void *buffer = get_buffer(asset);
    if (!buffer || !is_allocated(asset) || memcmp(buffer, payload, payload_size) != 0) return 14;
    if (remaining64(asset) != (int64_t)payload_size) return 15;

    int64_t start = -1, length = -1;
    int asset_fd = open_fd(asset, &start, &length);
    if (asset_fd < 0 || start != 0 || length != (int64_t)payload_size) return 16;
    unsigned char fd_data[sizeof(payload)] = {0};
    int host_asset_fd = titan_guest_fs_duplicate_host_fd(asset_fd);
    if (host_asset_fd < 0) return 17;
    if (pread(host_asset_fd, fd_data, payload_size, start) != (ssize_t)payload_size ||
        memcmp(fd_data, payload, payload_size) != 0) return 18;
    close(host_asset_fd);

    close_asset(asset);
    if (open_asset(manager, "missing.bin", 0) != NULL) return 19;
    if (open_asset(manager, "../outside", 0) != NULL) return 20;
    titan_guest_assets_reset();
    titan_guest_fs_shutdown();
    unlink(path);
    puts("Titan APK-backed Android NDK asset provider test: PASS");
    return 0;
}
