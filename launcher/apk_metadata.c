#define _POSIX_C_SOURCE 200809L
#include "apk_metadata.h"
#include <errno.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>
#include <zlib.h>

typedef struct {
    char **items;
    uint32_t count;
} StringPool;

typedef struct {
    uint32_t label_string;
    uint32_t label_reference;
    uint32_t icon_reference;
} ManifestInfo;

static uint16_t le16(const uint8_t *p) {
    return (uint16_t)(p[0] | ((uint16_t)p[1] << 8));
}
static uint32_t le32(const uint8_t *p) {
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) |
           ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}
static uint32_t be32(const uint8_t *p) {
    return ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) |
           ((uint32_t)p[2] << 8) | (uint32_t)p[3];
}
static int range_ok(size_t total, size_t offset, size_t length) {
    return offset <= total && length <= total - offset;
}

static void pool_free(StringPool *pool) {
    if (pool == NULL) return;
    for (uint32_t i = 0; i < pool->count; ++i) free(pool->items[i]);
    free(pool->items);
    memset(pool, 0, sizeof(*pool));
}

static int read_len8(const uint8_t *data, size_t size, size_t *offset,
                     uint32_t *value) {
    if (*offset >= size) return 0;
    uint8_t first = data[(*offset)++];
    if ((first & 0x80u) == 0) {
        *value = first;
        return 1;
    }
    if (*offset >= size) return 0;
    *value = ((uint32_t)(first & 0x7fu) << 8) | data[(*offset)++];
    return 1;
}

static int read_len16(const uint8_t *data, size_t size, size_t *offset,
                      uint32_t *value) {
    if (!range_ok(size, *offset, 2)) return 0;
    uint16_t first = le16(data + *offset);
    *offset += 2;
    if ((first & 0x8000u) == 0) {
        *value = first;
        return 1;
    }
    if (!range_ok(size, *offset, 2)) return 0;
    *value = ((uint32_t)(first & 0x7fffu) << 16) |
             le16(data + *offset);
    *offset += 2;
    return 1;
}

static size_t append_utf8(char *out, size_t cap, size_t used, uint32_t codepoint) {
    if (codepoint <= 0x7fu) {
        if (used + 1 >= cap) return used;
        out[used++] = (char)codepoint;
    } else if (codepoint <= 0x7ffu) {
        if (used + 2 >= cap) return used;
        out[used++] = (char)(0xc0u | (codepoint >> 6));
        out[used++] = (char)(0x80u | (codepoint & 0x3fu));
    } else if (codepoint <= 0xffffu) {
        if (used + 3 >= cap) return used;
        out[used++] = (char)(0xe0u | (codepoint >> 12));
        out[used++] = (char)(0x80u | ((codepoint >> 6) & 0x3fu));
        out[used++] = (char)(0x80u | (codepoint & 0x3fu));
    } else {
        if (used + 4 >= cap) return used;
        out[used++] = (char)(0xf0u | (codepoint >> 18));
        out[used++] = (char)(0x80u | ((codepoint >> 12) & 0x3fu));
        out[used++] = (char)(0x80u | ((codepoint >> 6) & 0x3fu));
        out[used++] = (char)(0x80u | (codepoint & 0x3fu));
    }
    return used;
}

static char *decode_pool_string(const uint8_t *data, size_t size,
                                size_t offset, int utf8) {
    char *result = (char *)calloc(1, 4096);
    if (result == NULL) return NULL;
    size_t used = 0;
    if (utf8) {
        uint32_t utf16_len = 0, byte_len = 0;
        if (!read_len8(data, size, &offset, &utf16_len) ||
            !read_len8(data, size, &offset, &byte_len) ||
            !range_ok(size, offset, byte_len)) {
            free(result);
            return NULL;
        }
        (void)utf16_len;
        size_t copy = byte_len < 4095 ? byte_len : 4095;
        memcpy(result, data + offset, copy);
        result[copy] = '\0';
    } else {
        uint32_t units = 0;
        if (!read_len16(data, size, &offset, &units) ||
            units > 2048 || !range_ok(size, offset, (size_t)units * 2)) {
            free(result);
            return NULL;
        }
        for (uint32_t i = 0; i < units; ++i) {
            uint32_t cp = le16(data + offset + (size_t)i * 2);
            if (cp >= 0xd800u && cp <= 0xdbffu && i + 1 < units) {
                uint32_t low = le16(data + offset + (size_t)(i + 1) * 2);
                if (low >= 0xdc00u && low <= 0xdfffu) {
                    cp = 0x10000u + ((cp - 0xd800u) << 10) + (low - 0xdc00u);
                    ++i;
                }
            }
            used = append_utf8(result, 4096, used, cp);
        }
        result[used] = '\0';
    }
    return result;
}

static int pool_parse(const uint8_t *data, size_t size, size_t offset,
                      StringPool *pool) {
    if (!range_ok(size, offset, 28) || le16(data + offset) != 0x0001u) return 0;
    uint16_t header_size = le16(data + offset + 2);
    uint32_t chunk_size = le32(data + offset + 4);
    uint32_t string_count = le32(data + offset + 8);
    uint32_t flags = le32(data + offset + 16);
    uint32_t strings_start = le32(data + offset + 20);
    if (header_size < 28 || chunk_size < header_size ||
        !range_ok(size, offset, chunk_size) || string_count > 65536 ||
        strings_start >= chunk_size ||
        !range_ok(chunk_size, header_size, (size_t)string_count * 4)) return 0;

    StringPool parsed = {0};
    parsed.count = string_count;
    parsed.items = (char **)calloc(string_count ? string_count : 1, sizeof(char *));
    if (parsed.items == NULL) return 0;
    int utf8 = (flags & 0x100u) != 0;
    for (uint32_t i = 0; i < string_count; ++i) {
        uint32_t relative = le32(data + offset + header_size + (size_t)i * 4);
        size_t string_offset = offset + strings_start + relative;
        if (relative >= chunk_size - strings_start) continue;
        parsed.items[i] = decode_pool_string(data, offset + chunk_size,
                                            string_offset, utf8);
    }
    pool_free(pool);
    *pool = parsed;
    return 1;
}

static const char *pool_get(const StringPool *pool, uint32_t index) {
    if (pool == NULL || index >= pool->count || pool->items[index] == NULL) return NULL;
    return pool->items[index];
}

static uint8_t *read_zip_entry(const char *archive, const char *entry,
                               size_t max_size, size_t *out_size) {
    int fds[2];
    if (out_size != NULL) *out_size = 0;
    if (pipe(fds) != 0) return NULL;
    pid_t pid = fork();
    if (pid < 0) {
        close(fds[0]);
        close(fds[1]);
        return NULL;
    }
    if (pid == 0) {
        close(fds[0]);
        if (dup2(fds[1], STDOUT_FILENO) < 0) _exit(126);
        close(fds[1]);
        execlp("unzip", "unzip", "-p", archive, entry, (char *)NULL);
        _exit(127);
    }

    close(fds[1]);
    size_t used = 0, capacity = 32768;
    uint8_t *buffer = (uint8_t *)malloc(capacity);
    if (buffer == NULL) {
        close(fds[0]);
        (void)waitpid(pid, NULL, 0);
        return NULL;
    }
    for (;;) {
        if (used == capacity) {
            if (capacity >= max_size) {
                free(buffer);
                buffer = NULL;
                break;
            }
            size_t next = capacity * 2;
            if (next > max_size) next = max_size;
            uint8_t *grown = (uint8_t *)realloc(buffer, next);
            if (grown == NULL) {
                free(buffer);
                buffer = NULL;
                break;
            }
            buffer = grown;
            capacity = next;
        }
        ssize_t got = read(fds[0], buffer + used, capacity - used);
        if (got < 0 && errno == EINTR) continue;
        if (got <= 0) break;
        used += (size_t)got;
        if (used > max_size) {
            free(buffer);
            buffer = NULL;
            break;
        }
    }
    close(fds[0]);
    int status = 0;
    while (waitpid(pid, &status, 0) < 0 && errno == EINTR) {}
    if (buffer == NULL || !WIFEXITED(status) || WEXITSTATUS(status) != 0) {
        free(buffer);
        return NULL;
    }
    if (out_size != NULL) *out_size = used;
    return buffer;
}

static int parse_manifest(const uint8_t *data, size_t size, ManifestInfo *info) {
    if (size < 8 || le16(data) != 0x0003u) return 0;
    uint16_t root_header = le16(data + 2);
    uint32_t root_size = le32(data + 4);
    if (root_header < 8 || root_size > size || root_size < root_header) return 0;
    StringPool pool = {0};
    int found = 0;
    for (size_t offset = root_header; range_ok(root_size, offset, 8); ) {
        uint16_t type = le16(data + offset);
        uint16_t header_size = le16(data + offset + 2);
        uint32_t chunk_size = le32(data + offset + 4);
        if (chunk_size < header_size || chunk_size < 8 ||
            !range_ok(root_size, offset, chunk_size)) break;
        if (type == 0x0001u) {
            (void)pool_parse(data, root_size, offset, &pool);
        } else if (type == 0x0102u && header_size >= 16 &&
                   range_ok(root_size, offset, 36) && pool.count != 0) {
            size_t ext = offset + 16;
            uint32_t tag_index = le32(data + ext + 4);
            const char *tag = pool_get(&pool, tag_index);
            if (tag != NULL && strcmp(tag, "application") == 0) {
                uint16_t attr_start = le16(data + ext + 8);
                uint16_t attr_size = le16(data + ext + 10);
                uint16_t attr_count = le16(data + ext + 12);
                if (attr_size >= 20 && attr_count <= 256) {
                    size_t attrs = ext + attr_start;
                    for (uint16_t i = 0; i < attr_count; ++i) {
                        size_t at = attrs + (size_t)i * attr_size;
                        if (!range_ok(offset + chunk_size, at, 20)) break;
                        uint32_t name_index = le32(data + at + 4);
                        const char *name = pool_get(&pool, name_index);
                        if (name == NULL) continue;
                        uint32_t raw = le32(data + at + 8);
                        uint8_t value_type = data[at + 15];
                        uint32_t value_data = le32(data + at + 16);
                        if (strcmp(name, "label") == 0) {
                            if (value_type == 0x03u) info->label_string = value_data;
                            else if (value_type == 0x01u) info->label_reference = value_data;
                            else if (raw != 0xffffffffu) info->label_string = raw;
                        } else if (strcmp(name, "icon") == 0 &&
                                   value_type == 0x01u) {
                            info->icon_reference = value_data;
                        }
                    }
                    found = 1;
                }
            }
        }
        offset += chunk_size;
    }
    pool_free(&pool);
    return found;
}

static int icon_png_score(const char *path) {
    size_t n = strlen(path);
    if (n < 4 || strcasecmp(path + n - 4, ".png") != 0) return -1;
    if (strstr(path, "xxxhdpi")) return 6;
    if (strstr(path, "xxhdpi")) return 5;
    if (strstr(path, "xhdpi")) return 4;
    if (strstr(path, "hdpi")) return 3;
    if (strstr(path, "mdpi")) return 2;
    if (strstr(path, "ldpi")) return 1;
    if (strstr(path, "anydpi") || strstr(path, "nodpi")) return 0;
    return 2;
}

static int resource_value(const uint8_t *data, size_t size, uint32_t wanted,
                          StringPool *global, uint8_t *value_type,
                          uint32_t *value_data, char *string, size_t string_cap,
                          int prefer_png) {
    if (size < 12 || le16(data) != 0x0002u) return 0;
    uint32_t root_size = le32(data + 4);
    if (root_size > size || root_size < 12) return 0;

    int best_score = -1;
    uint32_t best_string_index = 0;
    int have_reference = 0;
    uint32_t reference_value = 0;

    for (size_t offset = le16(data + 2); range_ok(root_size, offset, 8); ) {
        uint16_t type = le16(data + offset);
        uint16_t header_size = le16(data + offset + 2);
        uint32_t chunk_size = le32(data + offset + 4);
        if (chunk_size < header_size || chunk_size < 8 ||
            !range_ok(root_size, offset, chunk_size)) break;

        if (type == 0x0001u && offset == le16(data + 2)) {
            (void)pool_parse(data, root_size, offset, global);
        } else if (type == 0x0200u && header_size >= 284) {
            uint32_t package_id = le32(data + offset + 8);
            uint32_t type_id_offset = header_size >= 288 ?
                                      le32(data + offset + 284) : 0;

            for (size_t sub = offset + header_size;
                 range_ok(offset + chunk_size, sub, 8); ) {
                uint16_t sub_type = le16(data + sub);
                uint16_t sub_header = le16(data + sub + 2);
                uint32_t sub_size = le32(data + sub + 4);
                if (sub_size < sub_header || sub_size < 8 ||
                    !range_ok(offset + chunk_size, sub, sub_size)) break;

                if (sub_type == 0x0201u && sub_header >= 24) {
                    uint8_t type_id = data[sub + 8];
                    uint32_t entry_count = le32(data + sub + 12);
                    uint32_t entries_start = le32(data + sub + 16);
                    uint32_t full_type = (uint32_t)type_id + type_id_offset;
                    if (full_type <= 255 &&
                        ((package_id << 24) | (full_type << 16)) ==
                        (wanted & 0xffff0000u) &&
                        entry_count <= 100000 &&
                        range_ok(sub_size, sub_header, (size_t)entry_count * 4)) {
                        uint32_t index = wanted & 0xffffu;
                        if (index < entry_count) {
                            uint32_t rel = le32(data + sub + sub_header + (size_t)index * 4);
                            if (rel != 0xffffffffu && entries_start < sub_size &&
                                rel < sub_size - entries_start) {
                                size_t ent = sub + entries_start + rel;
                                if (range_ok(sub + sub_size, ent, 8)) {
                                    uint16_t ent_size = le16(data + ent);
                                    uint16_t ent_flags = le16(data + ent + 2);
                                    if ((ent_flags & 1u) == 0 && ent_size >= 8 &&
                                        range_ok(sub + sub_size, ent, (size_t)ent_size + 8)) {
                                        size_t val = ent + ent_size;
                                        if (le16(data + val) >= 8) {
                                            uint8_t candidate_type = data[val + 3];
                                            uint32_t candidate_data = le32(data + val + 4);
                                            if (candidate_type == 0x03u) {
                                                const char *candidate = pool_get(global, candidate_data);
                                                if (candidate != NULL) {
                                                    if (!prefer_png) {
                                                        *value_type = candidate_type;
                                                        *value_data = candidate_data;
                                                        if (string != NULL && string_cap > 0)
                                                            snprintf(string, string_cap, "%s", candidate);
                                                        return 1;
                                                    }
                                                    int score = icon_png_score(candidate);
                                                    if (score > best_score) {
                                                        best_score = score;
                                                        best_string_index = candidate_data;
                                                    }
                                                }
                                            } else if (candidate_type == 0x01u &&
                                                       !have_reference) {
                                                have_reference = 1;
                                                reference_value = candidate_data;
                                            }
                                        }
                                    }
                                }
                            }
                        }
                    }
                }
                sub += sub_size;
            }
        }
        offset += chunk_size;
    }

    if (best_score >= 0) {
        *value_type = 0x03u;
        *value_data = best_string_index;
        const char *best = pool_get(global, best_string_index);
        if (string != NULL && string_cap > 0 && best != NULL)
            snprintf(string, string_cap, "%s", best);
        return 1;
    }
    if (have_reference) {
        *value_type = 0x01u;
        *value_data = reference_value;
        if (string != NULL && string_cap > 0) string[0] = '\0';
        return 1;
    }
    return 0;
}

static int resolve_resource_string(const uint8_t *table, size_t table_size,
                                   uint32_t resource_id, char *out, size_t cap,
                                   int require_png) {
    uint32_t current = resource_id;
    StringPool global = {0};
    int found = 0;
    for (int depth = 0; depth < 8 && current != 0; ++depth) {
        uint8_t type = 0;
        uint32_t value = 0;
        char candidate[1024] = {0};
        if (!resource_value(table, table_size, current, &global,
                            &type, &value, candidate, sizeof(candidate), require_png)) break;
        if (type == 0x03u) {
            size_t n = strlen(candidate);
            int png = n >= 4 && strcasecmp(candidate + n - 4, ".png") == 0;
            if ((!require_png || png) && candidate[0] != '\0') {
                snprintf(out, cap, "%s", candidate);
                found = 1;
                break;
            }
            break;
        }
        if (type == 0x01u) current = value;
        else break;
    }
    pool_free(&global);
    return found;
}

int apk_metadata_extract(const char *apk_path, char *label, size_t label_size,
                         const char *icon_output_path) {
    if (label != NULL && label_size > 0) label[0] = '\0';
    if (apk_path == NULL || label == NULL || label_size == 0) return 0;

    size_t manifest_size = 0;
    uint8_t *manifest = read_zip_entry(apk_path, "AndroidManifest.xml",
                                       4u * 1024u * 1024u, &manifest_size);
    if (manifest == NULL) return 0;

    ManifestInfo info = {UINT32_MAX,0,0};
    int parsed = parse_manifest(manifest, manifest_size, &info);
    StringPool manifest_pool = {0};
    if (manifest_size >= 8) {
        for (size_t offset = le16(manifest + 2);
             range_ok(manifest_size, offset, 8); ) {
            uint16_t type = le16(manifest + offset);
            uint16_t h = le16(manifest + offset + 2);
            uint32_t n = le32(manifest + offset + 4);
            if (n < h || !range_ok(manifest_size, offset, n)) break;
            if (type == 0x0001u) (void)pool_parse(manifest, manifest_size, offset, &manifest_pool);
            offset += n;
        }
    }
    const char *direct_label = pool_get(&manifest_pool, info.label_string);
    if (direct_label != NULL && direct_label[0] != '\0') {
        snprintf(label, label_size, "%s", direct_label);
    }
    pool_free(&manifest_pool);
    free(manifest);

    size_t table_size = 0;
    uint8_t *table = read_zip_entry(apk_path, "resources.arsc",
                                    24u * 1024u * 1024u, &table_size);
    if (table != NULL) {
        if (label[0] == '\0' && info.label_reference != 0) {
            (void)resolve_resource_string(table, table_size, info.label_reference,
                                          label, label_size, 0);
        }
        if (icon_output_path != NULL && info.icon_reference != 0) {
            char icon_member[1024] = {0};
            if (resolve_resource_string(table, table_size, info.icon_reference,
                                        icon_member, sizeof(icon_member), 1)) {
                size_t icon_size = 0;
                uint8_t *icon = read_zip_entry(apk_path, icon_member,
                                               8u * 1024u * 1024u, &icon_size);
                if (icon != NULL && icon_size >= 8) {
                    FILE *out = fopen(icon_output_path, "wb");
                    if (out != NULL) {
                        int ok = fwrite(icon, 1, icon_size, out) == icon_size;
                        fclose(out);
                        if (!ok) unlink(icon_output_path);
                    }
                    free(icon);
                }
            }
        }
        free(table);
    }
    return label[0] != '\0';
}

static int paeth(int a, int b, int c) {
    int p = a + b - c;
    int pa = abs(p - a), pb = abs(p - b), pc = abs(p - c);
    return pa <= pb && pa <= pc ? a : (pb <= pc ? b : c);
}

SDL_Surface *apk_png_load(const char *path) {
    FILE *file = fopen(path, "rb");
    if (file == NULL) return NULL;
    if (fseek(file, 0, SEEK_END) != 0) { fclose(file); return NULL; }
    long file_length = ftell(file);
    if (file_length < 64 || file_length > 8 * 1024 * 1024 ||
        fseek(file, 0, SEEK_SET) != 0) {
        fclose(file);
        return NULL;
    }
    size_t length = (size_t)file_length;
    uint8_t *bytes = (uint8_t *)malloc(length);
    if (bytes == NULL || fread(bytes, 1, length, file) != length) {
        free(bytes);
        fclose(file);
        return NULL;
    }
    fclose(file);
    static const uint8_t signature[8] = {137,80,78,71,13,10,26,10};
    if (memcmp(bytes, signature, sizeof(signature)) != 0) {
        free(bytes);
        return NULL;
    }

    uint32_t width = 0, height = 0;
    uint8_t depth = 0, color = 0, interlace = 0;
    uint8_t *compressed = NULL;
    size_t compressed_size = 0;
    for (size_t offset = 8; range_ok(length, offset, 12); ) {
        uint32_t chunk_len = be32(bytes + offset);
        if (!range_ok(length, offset + 8, (size_t)chunk_len + 4)) break;
        const uint8_t *type = bytes + offset + 4;
        const uint8_t *payload = bytes + offset + 8;
        if (memcmp(type, "IHDR", 4) == 0 && chunk_len == 13) {
            width = be32(payload);
            height = be32(payload + 4);
            depth = payload[8];
            color = payload[9];
            interlace = payload[12];
        } else if (memcmp(type, "IDAT", 4) == 0) {
            if (chunk_len > 8u * 1024u * 1024u - compressed_size) break;
            uint8_t *grown = (uint8_t *)realloc(compressed, compressed_size + chunk_len);
            if (grown == NULL) break;
            compressed = grown;
            memcpy(compressed + compressed_size, payload, chunk_len);
            compressed_size += chunk_len;
        } else if (memcmp(type, "IEND", 4) == 0) {
            break;
        }
        offset += (size_t)chunk_len + 12;
    }
    if (width == 0 || height == 0 || width > 512 || height > 512 ||
        depth != 8 || interlace != 0 || compressed == NULL) {
        free(bytes); free(compressed); return NULL;
    }
    unsigned int channels = color == 6 ? 4u : color == 2 ? 3u :
                            color == 4 ? 2u : color == 0 ? 1u : 0u;
    if (channels == 0 || width > (UINT32_MAX - 1u) / channels) {
        free(bytes); free(compressed); return NULL;
    }
    size_t row_bytes = (size_t)width * channels;
    if (row_bytes > SIZE_MAX / height - 1) {
        free(bytes); free(compressed); return NULL;
    }
    size_t decoded_size = (row_bytes + 1) * height;
    uint8_t *decoded = (uint8_t *)malloc(decoded_size);
    uint8_t *pixels = (uint8_t *)malloc(row_bytes * height);
    if (decoded == NULL || pixels == NULL) {
        free(bytes); free(compressed); free(decoded); free(pixels); return NULL;
    }
    uLongf actual = (uLongf)decoded_size;
    int zresult = uncompress(decoded, &actual, compressed, (uLong)compressed_size);
    free(bytes);
    free(compressed);
    if (zresult != Z_OK || actual != decoded_size) {
        free(decoded); free(pixels); return NULL;
    }
    for (uint32_t y = 0; y < height; ++y) {
        const uint8_t *src = decoded + (size_t)y * (row_bytes + 1) + 1;
        uint8_t *dst = pixels + (size_t)y * row_bytes;
        uint8_t filter = decoded[(size_t)y * (row_bytes + 1)];
        const uint8_t *prior = y == 0 ? NULL : pixels + (size_t)(y - 1) * row_bytes;
        for (size_t x = 0; x < row_bytes; ++x) {
            int left = x >= channels ? dst[x - channels] : 0;
            int up = prior != NULL ? prior[x] : 0;
            int upper_left = (prior != NULL && x >= channels) ? prior[x - channels] : 0;
            int value = src[x];
            if (filter == 1) value += left;
            else if (filter == 2) value += up;
            else if (filter == 3) value += (left + up) / 2;
            else if (filter == 4) value += paeth(left, up, upper_left);
            else if (filter != 0) { free(decoded); free(pixels); return NULL; }
            dst[x] = (uint8_t)value;
        }
    }
    free(decoded);
    SDL_Surface *surface = SDL_CreateRGBSurfaceWithFormat(
        0, (int)width, (int)height, 32, SDL_PIXELFORMAT_RGBA32);
    if (surface == NULL) { free(pixels); return NULL; }
    if (SDL_MUSTLOCK(surface) && SDL_LockSurface(surface) != 0) {
        SDL_FreeSurface(surface); free(pixels); return NULL;
    }
    for (uint32_t y = 0; y < height; ++y) {
        const uint8_t *row = pixels + (size_t)y * row_bytes;
        Uint32 *out = (Uint32 *)((uint8_t *)surface->pixels + (size_t)y * surface->pitch);
        for (uint32_t x = 0; x < width; ++x) {
            Uint8 red = 0, green = 0, blue = 0, alpha = 255;
            if (color == 6) {
                red=row[x*4];green=row[x*4+1];blue=row[x*4+2];alpha=row[x*4+3];
            } else if (color == 2) {
                red=row[x*3];green=row[x*3+1];blue=row[x*3+2];
            } else if (color == 4) {
                red=green=blue=row[x*2];alpha=row[x*2+1];
            } else {
                red=green=blue=row[x];
            }
            out[x] = SDL_MapRGBA(surface->format, red, green, blue, alpha);
        }
    }
    if (SDL_MUSTLOCK(surface)) SDL_UnlockSurface(surface);
    free(pixels);
    return surface;
}
