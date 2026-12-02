#define _GNU_SOURCE
#include "titan_android_host_probe.h"

#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <sys/utsname.h>
#include <sys/syscall.h>
#include <unistd.h>
#include <linux/fb.h>
#if defined(__linux__)
#include <linux/memfd.h>
#endif

#ifndef MFD_CLOEXEC
#define MFD_CLOEXEC 0x0001U
#endif

static int make_path(char *out, size_t capacity, const char *root,
                     const char *relative) {
    int n;
    if (!out || !capacity || !relative || relative[0] == '/') return -1;
    if (!root || !root[0]) root = "/";
    if (strcmp(root, "/") == 0)
        n = snprintf(out, capacity, "/%s", relative);
    else
        n = snprintf(out, capacity, "%s/%s", root, relative);
    return n < 0 || (size_t)n >= capacity ? -1 : 0;
}

static int path_exists(const char *root, const char *relative) {
    char path[1024];
    struct stat st;
    return make_path(path, sizeof(path), root, relative) == 0 &&
           stat(path, &st) == 0;
}

/* Binder endpoints must resolve to character devices, not look-alike files. */
static int path_is_character_device(const char *root, const char *relative) {
    char path[1024];
    struct stat st;
    return make_path(path, sizeof(path), root, relative) == 0 &&
           stat(path, &st) == 0 && S_ISCHR(st.st_mode);
}

static int path_rw(const char *root, const char *relative) {
    char path[1024];
    return make_path(path, sizeof(path), root, relative) == 0 &&
           access(path, R_OK | W_OK) == 0;
}

static void read_meminfo(const char *root, TitanAndroidHostReport *out) {
    char path[1024], line[256], key[64], unit[32];
    unsigned long long value;
    FILE *fp;
    if (make_path(path, sizeof(path), root, "proc/meminfo") != 0) return;
    fp = fopen(path, "r");
    if (!fp) return;
    while (fgets(line, sizeof(line), fp)) {
        key[0] = unit[0] = '\0';
        value = 0;
        if (sscanf(line, "%63[^:]: %llu %31s", key, &value, unit) < 2)
            continue;
        if (strcmp(key, "MemTotal") == 0)
            out->mem_total_kib = (uint64_t)value;
        else if (strcmp(key, "MemAvailable") == 0)
            out->mem_available_kib = (uint64_t)value;
        else if (strcmp(key, "SwapTotal") == 0)
            out->swap_total_kib = (uint64_t)value;
    }
    fclose(fp);
}

static int config_value(const char *path, const char *name) {
    char line[512], unset[160];
    FILE *fp;
    size_t n;
    int result = -1;
    if (!path || !path[0] || !name || !name[0]) return -1;
    fp = fopen(path, "r");
    if (!fp) return -1;
    n = strlen(name);
    if (snprintf(unset, sizeof(unset), "# %s is not set", name) >=
        (int)sizeof(unset)) {
        fclose(fp);
        return -1;
    }
    while (fgets(line, sizeof(line), fp)) {
        if (strncmp(line, name, n) == 0 && line[n] == '=') {
            result = (line[n + 1] == 'y' || line[n + 1] == 'm') ? 1 : 0;
            break;
        }
        if (strncmp(line, unset, strlen(unset)) == 0) {
            result = 0;
            break;
        }
    }
    fclose(fp);
    return result;
}

static void probe_namespaces(const char *root, TitanAndroidHostReport *out) {
    static const struct {
        const char *path;
        uint32_t bit;
    } entries[] = {
        {"proc/self/ns/mnt", TITAN_ANDROID_NS_MOUNT},
        {"proc/self/ns/pid", TITAN_ANDROID_NS_PID},
        {"proc/self/ns/net", TITAN_ANDROID_NS_NET},
        {"proc/self/ns/ipc", TITAN_ANDROID_NS_IPC},
        {"proc/self/ns/uts", TITAN_ANDROID_NS_UTS},
        {"proc/self/ns/user", TITAN_ANDROID_NS_USER}
    };
    size_t i;
    for (i = 0; i < sizeof(entries) / sizeof(entries[0]); ++i)
        if (path_exists(root, entries[i].path))
            out->namespaces |= entries[i].bit;
}

struct TitanBinderVersion { int protocol_version; };
#define TITAN_BINDER_VERSION _IOWR('b', 9, struct TitanBinderVersion)
#define TITAN_BINDER_SET_MAX_THREADS _IOW('b', 5, uint32_t)
#define TITAN_BINDER_MAP_BYTES (1024u * 1024u)
#ifndef MAP_NORESERVE
#define MAP_NORESERVE 0
#endif

static void probe_binder_protocol(const char *root,
                                  TitanAndroidHostReport *out) {
    static const struct {
        const char *path;
        uint32_t bit;
    } nodes[] = {
        {"dev/binder", TITAN_ANDROID_BINDER},
        {"dev/binderfs/binder", TITAN_ANDROID_BINDER},
        {"dev/hwbinder", TITAN_ANDROID_HWBINDER},
        {"dev/binderfs/hwbinder", TITAN_ANDROID_HWBINDER},
        {"dev/vndbinder", TITAN_ANDROID_VNDBINDER},
        {"dev/binderfs/vndbinder", TITAN_ANDROID_VNDBINDER}
    };
    size_t i;
    out->binder_protocol_version = -1;
    for (i = 0; i < sizeof(nodes) / sizeof(nodes[0]); ++i) {
        char path[1024];
        struct TitanBinderVersion version;
        uint32_t max_threads = 1u;
        void *mapping;
        int fd;
        if (!path_is_character_device(root, nodes[i].path) ||
            make_path(path, sizeof(path), root, nodes[i].path) != 0)
            continue;
        /* Match libbinder's O_RDWR open before considering this a usable
         * Android Binder endpoint. Character-device presence is not enough. */
        fd = open(path, O_RDWR | O_CLOEXEC);
        if (fd < 0) continue;
        version.protocol_version = -1;
        if (ioctl(fd, TITAN_BINDER_VERSION, &version) == 0 &&
            version.protocol_version > 0) {
            out->binder_ioctl_devices |= nodes[i].bit;
            if (out->binder_protocol_version < 0)
                out->binder_protocol_version = version.protocol_version;

            /* Configure one Binder worker for this process/FD, as libbinder
             * does. This does not register a context manager or start a
             * service manager. */
            if (ioctl(fd, TITAN_BINDER_SET_MAX_THREADS, &max_threads) == 0)
                out->binder_set_threads_devices |= nodes[i].bit;

            /* libbinder maps a read-only transaction buffer from the driver.
             * Probe the same kernel contract, then immediately unmap it. */
            mapping = mmap(NULL, TITAN_BINDER_MAP_BYTES, PROT_READ,
                           MAP_PRIVATE | MAP_NORESERVE, fd, 0);
            if (mapping != MAP_FAILED) {
                out->binder_mmap_devices |= nodes[i].bit;
                munmap(mapping, TITAN_BINDER_MAP_BYTES);
            }
        }
        close(fd);
    }
}

struct TitanDrmVersion {
    int version_major;
    int version_minor;
    int version_patchlevel;
    size_t name_len;
    char *name;
    size_t date_len;
    char *date;
    size_t desc_len;
    char *desc;
};
#define TITAN_DRM_IOCTL_VERSION _IOWR('d', 0x00, struct TitanDrmVersion)

struct TitanDrmGetCap { uint64_t capability; uint64_t value; };
#define TITAN_DRM_IOCTL_GET_CAP _IOWR('d', 0x0c, struct TitanDrmGetCap)
#define TITAN_DRM_CAP_DUMB_BUFFER 0x1u
#define TITAN_DRM_CAP_PRIME 0x5u
#define TITAN_DRM_CAP_SYNCOBJ 0x13u
#define TITAN_DRM_CAP_SYNCOBJ_TIMELINE 0x14u

static void probe_drm_capabilities(int fd, TitanAndroidHostReport *out) {
    static const struct { uint64_t id; uint32_t bit; } caps[] = {
        {TITAN_DRM_CAP_DUMB_BUFFER, TITAN_ANDROID_DRM_CAP_DUMB_BUFFER},
        {TITAN_DRM_CAP_PRIME, TITAN_ANDROID_DRM_CAP_PRIME},
        {TITAN_DRM_CAP_SYNCOBJ, TITAN_ANDROID_DRM_CAP_SYNCOBJ},
        {TITAN_DRM_CAP_SYNCOBJ_TIMELINE, TITAN_ANDROID_DRM_CAP_SYNCOBJ_TIMELINE}
    };
    size_t i;
    for (i = 0; i < sizeof(caps) / sizeof(caps[0]); ++i) {
        struct TitanDrmGetCap cap;
        cap.capability = caps[i].id;
        cap.value = 0;
        if (ioctl(fd, TITAN_DRM_IOCTL_GET_CAP, &cap) == 0 && cap.value != 0u)
            out->gpu_drm_capabilities |= caps[i].bit;
    }
}

static void probe_drm_version(const char *root, const char *relative,
                              uint32_t bit, TitanAndroidHostReport *out) {
    char path[1024], driver_name[64];
    struct TitanDrmVersion version;
    size_t i;
    int fd, valid_name = 1;
    if (!path_is_character_device(root, relative) ||
        make_path(path, sizeof(path), root, relative) != 0)
        return;
    fd = open(path, O_RDWR | O_CLOEXEC);
    if (fd < 0) return;
    memset(&version, 0, sizeof(version));
    memset(driver_name, 0, sizeof(driver_name));
    version.name = driver_name;
    version.name_len = sizeof(driver_name) - 1u;
    if (ioctl(fd, TITAN_DRM_IOCTL_VERSION, &version) == 0 &&
        version.name_len > 0u &&
        version.name_len < sizeof(driver_name) &&
        version.version_major >= 0 && version.version_minor >= 0 &&
        version.version_patchlevel >= 0) {
        driver_name[version.name_len] = '\0';
        for (i = 0; i < version.name_len; ++i) {
            unsigned char c = (unsigned char)driver_name[i];
            if (!((c >= 'a' && c <= 'z') ||
                  (c >= 'A' && c <= 'Z') ||
                  (c >= '0' && c <= '9') || c == '_' || c == '-')) {
                valid_name = 0;
                break;
            }
        }
        if (valid_name && driver_name[0] != '\0') {
            out->gpu_ioctl_devices |= bit;
            probe_drm_capabilities(fd, out);
            if (out->drm_driver_name[0] == '\0') {
                memcpy(out->drm_driver_name, driver_name,
                       version.name_len + 1u);
                out->drm_driver_version_major = version.version_major;
                out->drm_driver_version_minor = version.version_minor;
                out->drm_driver_version_patchlevel =
                    version.version_patchlevel;
            }
        }
    }
    close(fd);
}

int titan_android_framebuffer_metadata_valid(uint32_t width, uint32_t height,
                                              uint32_t bits_per_pixel,
                                              uint64_t line_length,
                                              uint64_t memory_bytes) {
    uint64_t row_bits, minimum_line, required_memory;
    if (width == 0u || height == 0u || bits_per_pixel == 0u ||
        bits_per_pixel > 64u || line_length == 0u || memory_bytes == 0u)
        return 0;
    row_bits = (uint64_t)width * (uint64_t)bits_per_pixel;
    minimum_line = (row_bits + 7u) / 8u;
    if (line_length < minimum_line ||
        line_length > UINT64_MAX / (uint64_t)height)
        return 0;
    required_memory = line_length * (uint64_t)height;
    return memory_bytes >= required_memory;
}

static void probe_framebuffer_info(const char *root,
                                   TitanAndroidHostReport *out) {
    char path[1024];
    struct fb_fix_screeninfo fixed;
    struct fb_var_screeninfo variable;
    int fd;
    if (!path_is_character_device(root, "dev/fb0") ||
        make_path(path, sizeof(path), root, "dev/fb0") != 0)
        return;
    fd = open(path, O_RDONLY | O_CLOEXEC);
    if (fd < 0) return;
    memset(&fixed, 0, sizeof(fixed));
    memset(&variable, 0, sizeof(variable));
    if (ioctl(fd, FBIOGET_FSCREENINFO, &fixed) == 0 &&
        ioctl(fd, FBIOGET_VSCREENINFO, &variable) == 0 &&
        titan_android_framebuffer_metadata_valid(
            variable.xres, variable.yres, variable.bits_per_pixel,
            fixed.line_length, fixed.smem_len)) {
        out->gpu_ioctl_devices |= TITAN_ANDROID_GPU_FBDEV;
        out->framebuffer_width = variable.xres;
        out->framebuffer_height = variable.yres;
        out->framebuffer_bits_per_pixel = variable.bits_per_pixel;
        out->framebuffer_line_length = fixed.line_length;
        out->framebuffer_memory_bytes = fixed.smem_len;
    }
    close(fd);
}

static void probe_gpu_interfaces(const char *root,
                                 TitanAndroidHostReport *out) {
    probe_drm_version(root, "dev/dri/card0", TITAN_ANDROID_GPU_DRM_CARD,
                      out);
    probe_drm_version(root, "dev/dri/renderD128",
                      TITAN_ANDROID_GPU_DRM_RENDER, out);
    probe_framebuffer_info(root, out);
}

static void probe_devices(const char *root, TitanAndroidHostReport *out) {
    static const struct {
        const char *path;
        uint32_t bit;
    } binder[] = {
        {"dev/binder", TITAN_ANDROID_BINDER},
        {"dev/binderfs/binder", TITAN_ANDROID_BINDER},
        {"dev/hwbinder", TITAN_ANDROID_HWBINDER},
        {"dev/binderfs/hwbinder", TITAN_ANDROID_HWBINDER},
        {"dev/vndbinder", TITAN_ANDROID_VNDBINDER},
        {"dev/binderfs/vndbinder", TITAN_ANDROID_VNDBINDER}
    };
    static const struct {
        const char *path;
        uint32_t bit;
    } gpu[] = {
        {"dev/mali0", TITAN_ANDROID_GPU_MALI},
        {"dev/mali", TITAN_ANDROID_GPU_MALI},
        {"dev/dri/card0", TITAN_ANDROID_GPU_DRM_CARD},
        {"dev/dri/renderD128", TITAN_ANDROID_GPU_DRM_RENDER},
        {"dev/fb0", TITAN_ANDROID_GPU_FBDEV}
    };
    size_t i;
    for (i = 0; i < sizeof(binder) / sizeof(binder[0]); ++i) {
        if (path_is_character_device(root, binder[i].path)) {
            out->binder_devices |= binder[i].bit;
            if (path_rw(root, binder[i].path))
                out->binder_rw_devices |= binder[i].bit;
        }
    }
    if (path_exists(root, "dev/ashmem"))
        out->memory_devices |= TITAN_ANDROID_ASHMEM;
    if (path_is_character_device(root, "dev/mali0")) {
        out->gpu_devices |= TITAN_ANDROID_GPU_MALI;
        if (path_rw(root, "dev/mali0"))
            out->gpu_rw_devices |= TITAN_ANDROID_GPU_MALI;
    }
    if (path_is_character_device(root, "dev/mali")) {
        out->gpu_devices |= TITAN_ANDROID_GPU_MALI;
        if (path_rw(root, "dev/mali"))
            out->gpu_rw_devices |= TITAN_ANDROID_GPU_MALI;
    }
    for (i = 0; i < sizeof(gpu) / sizeof(gpu[0]); ++i) {
        if (path_is_character_device(root, gpu[i].path)) {
            out->gpu_devices |= gpu[i].bit;
            if (path_rw(root, gpu[i].path))
                out->gpu_rw_devices |= gpu[i].bit;
        }
    }
}

static int probe_memfd(void) {
#if defined(__NR_memfd_create)
    int fd = (int)syscall(__NR_memfd_create, "titan-android-probe",
                          (unsigned int)MFD_CLOEXEC);
    if (fd >= 0) {
        close(fd);
        return 1;
    }
#endif
    return 0;
}

static uint64_t read_cgroup_value(const char *root, const char *relative) {
    char path[1024], line[128], *end;
    unsigned long long value;
    FILE *fp;
    if (make_path(path, sizeof(path), root, relative) != 0) return 0;
    fp = fopen(path, "r");
    if (!fp) return 0;
    if (!fgets(line, sizeof(line), fp)) {
        fclose(fp);
        return 0;
    }
    fclose(fp);
    if (strncmp(line, "max", 3) == 0) return 0;
    errno = 0;
    value = strtoull(line, &end, 10);
    if (errno != 0 || end == line) return 0;
    /* cgroup v1 uses a very large sentinel for an unlimited memory limit. */
    if (value >= (1ULL << 60)) return 0;
    return (uint64_t)value;
}

static void read_cgroup_memory(const char *root, TitanAndroidHostReport *out) {
    out->cgroup_memory_limit_bytes =
        read_cgroup_value(root, "sys/fs/cgroup/memory.max");
    out->cgroup_memory_current_bytes =
        read_cgroup_value(root, "sys/fs/cgroup/memory.current");
    if (out->cgroup_memory_limit_bytes == 0) {
        out->cgroup_memory_limit_bytes =
            read_cgroup_value(root, "sys/fs/cgroup/memory/memory.limit_in_bytes");
        out->cgroup_memory_current_bytes =
            read_cgroup_value(root, "sys/fs/cgroup/memory/memory.usage_in_bytes");
    }
}

static int probe_cgroup_memory(const char *root) {
    char path[1024], line[256];
    FILE *fp;
    if (path_exists(root, "sys/fs/cgroup/memory") ||
        path_exists(root, "sys/fs/cgroup/memory.max"))
        return 1;
    if (make_path(path, sizeof(path), root,
                  "sys/fs/cgroup/cgroup.controllers") != 0)
        return 0;
    fp = fopen(path, "r");
    if (!fp) return 0;
    while (fgets(line, sizeof(line), fp)) {
        if (strstr(line, "memory")) {
            fclose(fp);
            return 1;
        }
    }
    fclose(fp);
    return 0;
}

int titan_android_host_probe(const char *root, const char *kernel_config,
                             TitanAndroidHostReport *out) {
    struct utsname u;
    if (!out) return -1;
    memset(out, 0, sizeof(*out));
    out->binder_ipc_config = -1;
    out->binderfs_config = -1;
    out->ashmem_config = -1;
    if (uname(&u) == 0) {
        {
            size_t machine_len = strnlen(u.machine, sizeof(out->machine) - 1u);
            size_t release_len = strnlen(u.release,
                                         sizeof(out->kernel_release) - 1u);
            memcpy(out->machine, u.machine, machine_len);
            out->machine[machine_len] = '\0';
            memcpy(out->kernel_release, u.release, release_len);
            out->kernel_release[release_len] = '\0';
        }
    }
    read_meminfo(root, out);
    probe_devices(root, out);
    probe_binder_protocol(root, out);
    probe_gpu_interfaces(root, out);
    probe_namespaces(root, out);
    out->memory_devices |= probe_memfd() ? TITAN_ANDROID_MEMFD : 0u;
    out->cgroup_memory = probe_cgroup_memory(root);
    read_cgroup_memory(root, out);
    out->binder_ipc_config =
        config_value(kernel_config, "CONFIG_ANDROID_BINDER_IPC");
    out->binderfs_config =
        config_value(kernel_config, "CONFIG_ANDROID_BINDERFS");
    out->ashmem_config = config_value(kernel_config, "CONFIG_ASHMEM");

    /*
     * This is only a host-primitives gate. It deliberately does not mean
     * ART, Zygote, system_server, graphics, or an APK can boot.
     */
    {
        const uint32_t required_binder =
            TITAN_ANDROID_BINDER | TITAN_ANDROID_HWBINDER |
            TITAN_ANDROID_VNDBINDER;
        out->kernel_host_candidate =
        ((out->binder_devices & required_binder) == required_binder) &&
        ((out->binder_rw_devices & required_binder) == required_binder) &&
        ((out->memory_devices &
          (TITAN_ANDROID_ASHMEM | TITAN_ANDROID_MEMFD)) != 0u) &&
        ((out->namespaces &
          (TITAN_ANDROID_NS_MOUNT | TITAN_ANDROID_NS_PID)) ==
         (TITAN_ANDROID_NS_MOUNT | TITAN_ANDROID_NS_PID)) &&
        (out->binder_ioctl_devices & required_binder) == required_binder &&
        (out->binder_set_threads_devices & required_binder) == required_binder &&
        (out->binder_mmap_devices & required_binder) == required_binder &&
        out->binder_protocol_version > 0 &&
        out->mem_total_kib != 0u;
    }
    return 0;
}
