#define _GNU_SOURCE
#define _FILE_OFFSET_BITS 64
#include "titan_guest_assets.h"
#include "titan_abi_bridge.h"
#include "titan_guest_fs.h"

#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <unistd.h>
#include <zlib.h>

#define TITAN_ASSET_MAX_APKS 128u
#define TITAN_ZIP_EOCD_MAX 65557u
#define TITAN_ZIP_NAME_MAX 4096u
#define TITAN_ASSET_BUFFER_LIMIT (128u * 1024u * 1024u)
#define TITAN_ASSET_IO_BUFFER 16384u

typedef struct TitanZipArchive {
    int fd;
    uint64_t central_directory_offset;
    uint16_t entry_count;
} TitanZipArchive;

typedef struct TitanGuestAssetManager {
    TitanZipArchive *archives;
    size_t archive_count;
    void *java_asset_manager_ref;
    int initialized;
} TitanGuestAssetManager;

typedef struct TitanAssetMetadata {
    TitanZipArchive *archive;
    uint64_t data_offset;
    uint64_t compressed_size;
    uint64_t uncompressed_size;
    uint32_t expected_crc;
    uint16_t method;
} TitanAssetMetadata;

typedef struct TitanGuestAsset {
    TitanAssetMetadata metadata;
    uint64_t position;
    uint64_t compressed_loaded;
    z_stream inflater;
    int inflater_initialized;
    int stream_finished;
    unsigned char input[TITAN_ASSET_IO_BUFFER];
    unsigned char *buffer;
} TitanGuestAsset;

static TitanGuestAssetManager g_asset_manager;

static uint16_t read_u16(const unsigned char *p) {
    return (uint16_t)((uint16_t)p[0] | ((uint16_t)p[1] << 8));
}
static uint32_t read_u32(const unsigned char *p) {
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) |
           ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}
static int pread_exact(int fd, void *buffer, size_t length, uint64_t offset) {
    unsigned char *out = (unsigned char *)buffer;
    size_t done = 0;
    while (done < length) {
        ssize_t n = pread(fd, out + done, length - done, (off_t)(offset + done));
        if (n < 0 && errno == EINTR) continue;
        if (n <= 0) return -1;
        done += (size_t)n;
    }
    return 0;
}
static int write_exact(int fd, const void *buffer, size_t length) {
    const unsigned char *in = (const unsigned char *)buffer;
    size_t done = 0;
    while (done < length) {
        ssize_t n = write(fd, in + done, length - done);
        if (n < 0 && errno == EINTR) continue;
        if (n <= 0) return -1;
        done += (size_t)n;
    }
    return 0;
}

static int zip_find_eocd(int fd, uint64_t *central_offset, uint16_t *entry_count) {
    struct stat st;
    if (fstat(fd, &st) != 0 || st.st_size < 22) return -1;
    uint64_t file_size = (uint64_t)st.st_size;
    size_t tail_size = file_size < TITAN_ZIP_EOCD_MAX
        ? (size_t)file_size : TITAN_ZIP_EOCD_MAX;
    unsigned char *tail = (unsigned char *)malloc(tail_size);
    if (!tail) return -1;
    if (pread_exact(fd, tail, tail_size, file_size - tail_size) != 0) {
        free(tail);
        return -1;
    }

    int found = 0;
    for (size_t pos = tail_size - 22u + 1u; pos-- > 0;) {
        if (read_u32(tail + pos) != 0x06054b50u) continue;
        if (pos + 22u > tail_size) continue;
        uint16_t comment_length = read_u16(tail + pos + 20u);
        if (pos + 22u + comment_length > tail_size) continue;
        uint16_t disk = read_u16(tail + pos + 4u);
        uint16_t central_disk = read_u16(tail + pos + 6u);
        uint16_t disk_entries = read_u16(tail + pos + 8u);
        uint16_t total_entries = read_u16(tail + pos + 10u);
        uint32_t central_size = read_u32(tail + pos + 12u);
        uint32_t central_pos = read_u32(tail + pos + 16u);
        if (disk != 0 || central_disk != 0 || disk_entries != total_entries ||
            total_entries == 0xffffu || central_size == 0xffffffffu ||
            central_pos == 0xffffffffu) continue;
        if ((uint64_t)central_pos + central_size > file_size) continue;
        *central_offset = central_pos;
        *entry_count = total_entries;
        found = 1;
        break;
    }
    free(tail);
    return found ? 0 : -1;
}

static void close_archives(TitanGuestAssetManager *manager) {
    if (!manager || !manager->archives) return;
    for (size_t i = 0; i < manager->archive_count; ++i) {
        if (manager->archives[i].fd >= 0) close(manager->archives[i].fd);
    }
    free(manager->archives);
    manager->archives = NULL;
    manager->archive_count = 0;
    manager->java_asset_manager_ref = NULL;
    manager->initialized = 0;
}

int titan_guest_assets_init(const char *const *apk_paths, size_t apk_count) {
    if (!apk_paths || apk_count == 0 || apk_count > TITAN_ASSET_MAX_APKS) {
        errno = EINVAL;
        return -1;
    }
    TitanZipArchive *archives = (TitanZipArchive *)calloc(apk_count, sizeof(*archives));
    if (!archives) return -1;
    for (size_t i = 0; i < apk_count; ++i) archives[i].fd = -1;

    for (size_t i = 0; i < apk_count; ++i) {
        if (!apk_paths[i] || !apk_paths[i][0]) {
            for (size_t j = 0; j < apk_count; ++j) if (archives[j].fd >= 0) close(archives[j].fd);
            free(archives);
            errno = EINVAL;
            return -1;
        }
        archives[i].fd = open(apk_paths[i], O_RDONLY | O_CLOEXEC);
        if (archives[i].fd < 0 ||
            zip_find_eocd(archives[i].fd, &archives[i].central_directory_offset,
                          &archives[i].entry_count) != 0) {
            for (size_t j = 0; j < apk_count; ++j) if (archives[j].fd >= 0) close(archives[j].fd);
            free(archives);
            errno = ENOEXEC;
            return -1;
        }
    }

    close_archives(&g_asset_manager);
    g_asset_manager.archives = archives;
    g_asset_manager.archive_count = apk_count;
    g_asset_manager.initialized = 1;
    return 0;
}

int titan_guest_assets_bind_java_manager(void *java_asset_manager_ref) {
    if (!g_asset_manager.initialized || !java_asset_manager_ref) {
        errno = EINVAL;
        return -1;
    }
    g_asset_manager.java_asset_manager_ref = java_asset_manager_ref;
    return 0;
}

void titan_guest_assets_reset(void) {
    close_archives(&g_asset_manager);
}

static int safe_asset_name(const char *name) {
    if (!name || !name[0] || name[0] == '/' || name[0] == '\\') return 0;
    size_t length = 0;
    while (name[length]) {
        if (length >= TITAN_ZIP_NAME_MAX - 8u) return 0;
        if (name[length] == '\\') return 0;
        if (name[length] == '.' && name[length + 1u] == '.' &&
            (length == 0 || name[length - 1u] == '/') &&
            (name[length + 2u] == '/' || name[length + 2u] == '\0')) return 0;
        ++length;
    }
    return length != 0;
}

static int zip_find_asset(TitanZipArchive *archive, const char *entry_name,
                          TitanAssetMetadata *metadata) {
    uint64_t offset = archive->central_directory_offset;
    unsigned char header[46];
    for (uint32_t i = 0; i < archive->entry_count; ++i) {
        if (pread_exact(archive->fd, header, sizeof(header), offset) != 0 ||
            read_u32(header) != 0x02014b50u) return -1;
        uint16_t flags = read_u16(header + 8u);
        uint16_t method = read_u16(header + 10u);
        uint32_t compressed_size = read_u32(header + 20u);
        uint32_t uncompressed_size = read_u32(header + 24u);
        uint16_t name_length = read_u16(header + 28u);
        uint16_t extra_length = read_u16(header + 30u);
        uint16_t comment_length = read_u16(header + 32u);
        uint32_t local_offset = read_u32(header + 42u);
        if (name_length == 0 || name_length > TITAN_ZIP_NAME_MAX ||
            compressed_size == 0xffffffffu || uncompressed_size == 0xffffffffu ||
            local_offset == 0xffffffffu) return -1;
        char *name = (char *)malloc((size_t)name_length + 1u);
        if (!name) return -1;
        int read_name = pread_exact(archive->fd, name, name_length, offset + 46u);
        name[name_length] = '\0';
        int matches = read_name == 0 && name_length == strlen(entry_name) &&
                      memcmp(name, entry_name, name_length) == 0;
        if (read_name != 0) { free(name); return -1; }
        free(name);
        if (matches) {
            if ((flags & 1u) != 0 || (method != 0u && method != 8u)) return -1;
            unsigned char local[30];
            if (pread_exact(archive->fd, local, sizeof(local), local_offset) != 0 ||
                read_u32(local) != 0x04034b50u) return -1;
            uint16_t local_name_length = read_u16(local + 26u);
            uint16_t local_extra_length = read_u16(local + 28u);
            metadata->archive = archive;
            metadata->data_offset = (uint64_t)local_offset + 30u +
                                    local_name_length + local_extra_length;
            metadata->compressed_size = compressed_size;
            metadata->uncompressed_size = uncompressed_size;
            metadata->expected_crc = read_u32(header + 16u);
            metadata->method = method;
            return 0;
        }
        offset += 46u + name_length + extra_length + comment_length;
    }
    return 1;
}

static void *TITAN_GUEST_ABI guest_asset_manager_from_java(void *env,
                                                           void *java_asset_manager) {
    (void)env;
    if (!g_asset_manager.initialized || !java_asset_manager ||
        java_asset_manager != g_asset_manager.java_asset_manager_ref) return NULL;
    return &g_asset_manager;
}

static int asset_reset_inflater(TitanGuestAsset *asset) {
    if (asset->inflater_initialized) {
        inflateEnd(&asset->inflater);
        asset->inflater_initialized = 0;
    }
    memset(&asset->inflater, 0, sizeof(asset->inflater));
    int result = inflateInit2(&asset->inflater, -MAX_WBITS);
    if (result != Z_OK) return -1;
    asset->inflater_initialized = 1;
    asset->compressed_loaded = 0;
    asset->stream_finished = 0;
    asset->position = 0;
    return 0;
}

static int asset_read_stream(TitanGuestAsset *asset, void *buffer, size_t count) {
    if (!asset->inflater_initialized && asset_reset_inflater(asset) != 0) return -1;
    unsigned char *output = (unsigned char *)buffer;
    size_t produced = 0;
    while (produced < count && !asset->stream_finished) {
        if (asset->inflater.avail_in == 0 &&
            asset->compressed_loaded < asset->metadata.compressed_size) {
            uint64_t remaining = asset->metadata.compressed_size - asset->compressed_loaded;
            size_t amount = remaining < sizeof(asset->input)
                ? (size_t)remaining : sizeof(asset->input);
            if (pread_exact(asset->metadata.archive->fd, asset->input, amount,
                            asset->metadata.data_offset + asset->compressed_loaded) != 0)
                return -1;
            asset->compressed_loaded += amount;
            asset->inflater.next_in = asset->input;
            asset->inflater.avail_in = (uInt)amount;
        }
        asset->inflater.next_out = output + produced;
        size_t chunk = count - produced;
        if (chunk > UINT_MAX) chunk = UINT_MAX;
        asset->inflater.avail_out = (uInt)chunk;
        uInt before_in = asset->inflater.avail_in;
        uInt before_out = asset->inflater.avail_out;
        int result = inflate(&asset->inflater, Z_NO_FLUSH);
        produced += (size_t)(before_out - asset->inflater.avail_out);
        if (result == Z_STREAM_END) {
            asset->stream_finished = 1;
        } else if (result != Z_OK) {
            return -1;
        } else if (before_in == asset->inflater.avail_in &&
                   before_out == asset->inflater.avail_out &&
                   asset->compressed_loaded >= asset->metadata.compressed_size) {
            return -1;
        }
    }
    asset->position += produced;
    return (int)produced;
}

static int asset_read_internal(TitanGuestAsset *asset, void *buffer, size_t count) {
    if (!asset || (!buffer && count != 0)) { errno = EINVAL; return -1; }
    if (count == 0 || asset->position >= asset->metadata.uncompressed_size) return 0;
    if (count > INT_MAX) count = INT_MAX;
    uint64_t remaining = asset->metadata.uncompressed_size - asset->position;
    if ((uint64_t)count > remaining) count = (size_t)remaining;
    if (asset->buffer) {
        memcpy(buffer, asset->buffer + asset->position, count);
        asset->position += count;
        return (int)count;
    }
    if (asset->metadata.method == 0u) {
        ssize_t n;
        do {
            n = pread(asset->metadata.archive->fd, buffer, count,
                      (off_t)(asset->metadata.data_offset + asset->position));
        } while (n < 0 && errno == EINTR);
        if (n < 0) return -1;
        asset->position += (uint64_t)n;
        return (int)n;
    }
    return asset_read_stream(asset, buffer, count);
}

static int asset_seek_internal(TitanGuestAsset *asset, int64_t offset, int whence) {
    if (!asset) { errno = EINVAL; return -1; }
    int64_t base = 0;
    if (whence == SEEK_SET) base = 0;
    else if (whence == SEEK_CUR) {
        if (asset->position > INT64_MAX) return -1;
        base = (int64_t)asset->position;
    } else if (whence == SEEK_END) {
        if (asset->metadata.uncompressed_size > INT64_MAX) return -1;
        base = (int64_t)asset->metadata.uncompressed_size;
    } else {
        errno = EINVAL;
        return -1;
    }
    if ((offset > 0 && base > INT64_MAX - offset) ||
        (offset < 0 && base < INT64_MIN - offset)) return -1;
    int64_t target = base + offset;
    if (target < 0 || (uint64_t)target > asset->metadata.uncompressed_size) {
        errno = EINVAL;
        return -1;
    }
    if (asset->buffer || asset->metadata.method == 0u) {
        asset->position = (uint64_t)target;
        return target;
    }
    if (asset_reset_inflater(asset) != 0) return -1;
    unsigned char discard[4096];
    uint64_t left = (uint64_t)target;
    while (left) {
        size_t chunk = left < sizeof(discard) ? (size_t)left : sizeof(discard);
        int n = asset_read_stream(asset, discard, chunk);
        if (n <= 0) return -1;
        left -= (uint64_t)n;
    }
    return target;
}

static int asset_load_buffer(TitanGuestAsset *asset) {
    if (!asset) return -1;
    if (asset->buffer) return 0;
    if (asset->metadata.uncompressed_size > TITAN_ASSET_BUFFER_LIMIT ||
        asset->metadata.uncompressed_size > SIZE_MAX) {
        errno = EFBIG;
        return -1;
    }
    size_t size = (size_t)asset->metadata.uncompressed_size;
    unsigned char *buffer = (unsigned char *)malloc(size ? size : 1u);
    if (!buffer) return -1;
    uint64_t old_position = asset->position;
    if (asset->metadata.method == 0u) {
        if (size && pread_exact(asset->metadata.archive->fd, buffer, size,
                                asset->metadata.data_offset) != 0) {
            free(buffer);
            return -1;
        }
    } else {
        if (asset_reset_inflater(asset) != 0) { free(buffer); return -1; }
        size_t done = 0;
        while (done < size) {
            int n = asset_read_stream(asset, buffer + done, size - done);
            if (n <= 0) {
                if (asset->inflater_initialized) inflateEnd(&asset->inflater);
                asset->inflater_initialized = 0;
                free(buffer);
                return -1;
            }
            done += (size_t)n;
        }
        if (!asset->stream_finished) {
            unsigned char extra;
            int n = asset_read_stream(asset, &extra, 1u);
            if (n != 0) {
                if (asset->inflater_initialized) inflateEnd(&asset->inflater);
                asset->inflater_initialized = 0;
                free(buffer);
                return -1;
            }
        }
        if (asset->inflater_initialized) inflateEnd(&asset->inflater);
        asset->inflater_initialized = 0;
    }
    uLong actual_crc = crc32(0L, Z_NULL, 0);
    if (size) actual_crc = crc32(actual_crc, buffer, (uInt)size);
    if ((uint32_t)actual_crc != asset->metadata.expected_crc) {
        free(buffer);
        errno = EBADMSG;
        return -1;
    }
    asset->buffer = buffer;
    asset->position = old_position;
    return 0;
}

static void *TITAN_GUEST_ABI guest_asset_manager_open(void *manager,
                                                       const char *filename,
                                                       int mode) {
    if (manager != &g_asset_manager || mode < 0 || mode > 3 ||
        !safe_asset_name(filename)) return NULL;
    size_t length = strlen(filename);
    if (length > TITAN_ZIP_NAME_MAX - 8u) return NULL;
    char *entry = (char *)malloc(length + 8u);
    if (!entry) return NULL;
    memcpy(entry, "assets/", 7u);
    memcpy(entry + 7u, filename, length + 1u);

    TitanAssetMetadata metadata;
    int found = 1;
    for (size_t i = 0; i < g_asset_manager.archive_count; ++i) {
        found = zip_find_asset(&g_asset_manager.archives[i], entry, &metadata);
        if (found == 0) break;
        if (found < 0) { free(entry); return NULL; }
    }
    free(entry);
    if (found != 0) return NULL;
    TitanGuestAsset *asset = (TitanGuestAsset *)calloc(1, sizeof(*asset));
    if (!asset) return NULL;
    asset->metadata = metadata;
    return asset;
}

static void TITAN_GUEST_ABI guest_asset_close(void *asset_ptr) {
    TitanGuestAsset *asset = (TitanGuestAsset *)asset_ptr;
    if (!asset) return;
    if (asset->inflater_initialized) inflateEnd(&asset->inflater);
    free(asset->buffer);
    free(asset);
}
static int32_t TITAN_GUEST_ABI guest_asset_get_length(void *asset_ptr) {
    TitanGuestAsset *asset = (TitanGuestAsset *)asset_ptr;
    if (!asset || asset->metadata.uncompressed_size > INT32_MAX) return -1;
    return (int32_t)asset->metadata.uncompressed_size;
}
static const void *TITAN_GUEST_ABI guest_asset_get_buffer(void *asset_ptr) {
    TitanGuestAsset *asset = (TitanGuestAsset *)asset_ptr;
    if (asset_load_buffer(asset) != 0) return NULL;
    return asset->buffer;
}
static int TITAN_GUEST_ABI guest_asset_is_allocated(void *asset_ptr) {
    TitanGuestAsset *asset = (TitanGuestAsset *)asset_ptr;
    return asset && asset->buffer != NULL;
}
static int TITAN_GUEST_ABI guest_asset_open_file_descriptor64(void *asset_ptr,
                                                                   int64_t *start,
                                                                   int64_t *length) {
    TitanGuestAsset *asset = (TitanGuestAsset *)asset_ptr;
    if (!asset) { errno = EINVAL; return -1; }
    if (asset->metadata.method == 0u) {
        int fd = dup(asset->metadata.archive->fd);
        if (fd < 0) return -1;
        int guest_fd = titan_guest_fs_adopt_host_fd(fd);
        if (guest_fd < 0) return -1;
        if (start) *start = (int64_t)asset->metadata.data_offset;
        if (length) *length = (int64_t)asset->metadata.uncompressed_size;
        return guest_fd;
    }
    if (asset_load_buffer(asset) != 0) return -1;
    char temporary[] = "/tmp/titan-asset-XXXXXX";
    int fd = mkstemp(temporary);
    if (fd < 0) return -1;
    (void)unlink(temporary);
    size_t size = (size_t)asset->metadata.uncompressed_size;
    if ((size && write_exact(fd, asset->buffer, size) != 0) || lseek(fd, 0, SEEK_SET) < 0) {
        close(fd);
        return -1;
    }
    int guest_fd = titan_guest_fs_adopt_host_fd(fd);
    if (guest_fd < 0) return -1;
    if (start) *start = 0;
    if (length) *length = (int64_t)size;
    return guest_fd;
}
static int64_t TITAN_GUEST_ABI guest_asset_seek64(void *asset_ptr,
                                                   int64_t offset,
                                                   int whence) {
    return asset_seek_internal((TitanGuestAsset *)asset_ptr, offset, whence);
}
static int64_t TITAN_GUEST_ABI guest_asset_get_length64(void *asset_ptr) {
    TitanGuestAsset *asset = (TitanGuestAsset *)asset_ptr;
    if (!asset || asset->metadata.uncompressed_size > INT64_MAX) return -1;
    return (int64_t)asset->metadata.uncompressed_size;
}
static int64_t TITAN_GUEST_ABI guest_asset_get_remaining_length64(void *asset_ptr) {
    TitanGuestAsset *asset = (TitanGuestAsset *)asset_ptr;
    if (!asset || asset->position > asset->metadata.uncompressed_size ||
        asset->metadata.uncompressed_size - asset->position > INT64_MAX) return -1;
    return (int64_t)(asset->metadata.uncompressed_size - asset->position);
}
static int TITAN_GUEST_ABI guest_asset_read(void *asset_ptr, void *buffer, size_t count) {
    return asset_read_internal((TitanGuestAsset *)asset_ptr, buffer, count);
}

size_t titan_guest_assets_append_symbols(DynLibFunction *symbols,
                                         size_t capacity,
                                         size_t current_count) {
    static const size_t required = 11u;
    if (!symbols || current_count > capacity || capacity - current_count < required)
        return 0;
    DynLibFunction entries[11] = {
        {(char *)"AAssetManager_fromJava", (uintptr_t)&guest_asset_manager_from_java},
        {(char *)"AAssetManager_open", (uintptr_t)&guest_asset_manager_open},
        {(char *)"AAsset_close", (uintptr_t)&guest_asset_close},
        {(char *)"AAsset_getBuffer", (uintptr_t)&guest_asset_get_buffer},
        {(char *)"AAsset_getLength", (uintptr_t)&guest_asset_get_length},
        {(char *)"AAsset_isAllocated", (uintptr_t)&guest_asset_is_allocated},
        {(char *)"AAsset_openFileDescriptor64", (uintptr_t)&guest_asset_open_file_descriptor64},
        {(char *)"AAsset_seek64", (uintptr_t)&guest_asset_seek64},
        {(char *)"AAsset_getLength64", (uintptr_t)&guest_asset_get_length64},
        {(char *)"AAsset_getRemainingLength64", (uintptr_t)&guest_asset_get_remaining_length64},
        {(char *)"AAsset_read", (uintptr_t)&guest_asset_read}
    };
    memcpy(symbols + current_count, entries, sizeof(entries));
    return required;
}
