#define _GNU_SOURCE
#include "titan_android_host_probe.h"

#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

static void make_dirs(const char *root, const char *relative) {
    char path[1024];
    size_t i, n;
    snprintf(path, sizeof(path), "%s/%s", root, relative);
    n = strlen(path);
    for (i = 1; i < n; ++i) {
        if (path[i] == '/') {
            path[i] = '\0';
            (void)mkdir(path, 0700);
            path[i] = '/';
        }
    }
    (void)mkdir(path, 0700);
}

static void write_file(const char *root, const char *relative,
                       const char *content) {
    char path[1024];
    FILE *fp;
    snprintf(path, sizeof(path), "%s/%s", root, relative);
    fp = fopen(path, "w");
    assert(fp != NULL);
    assert(fputs(content, fp) >= 0);
    assert(fclose(fp) == 0);
}

int main(void) {
    char root_template[] = "/tmp/titan-android-host-XXXXXX";
    char *root = mkdtemp(root_template);
    char config[1024];
    TitanAndroidHostReport report;
    assert(root != NULL);

    /* Framebuffer metadata must describe a complete, addressable image. */
    assert(titan_android_framebuffer_metadata_valid(640u, 480u, 32u,
                                                     2560u, 1228800u));
    assert(titan_android_framebuffer_metadata_valid(801u, 600u, 16u,
                                                     1602u, 961200u));
    assert(!titan_android_framebuffer_metadata_valid(640u, 480u, 32u,
                                                      2559u, 1228800u));
    assert(!titan_android_framebuffer_metadata_valid(640u, 480u, 32u,
                                                      2560u, 1228799u));
    assert(!titan_android_framebuffer_metadata_valid(0u, 480u, 32u,
                                                      2560u, 1228800u));
    assert(!titan_android_framebuffer_metadata_valid(640u, 480u, 65u,
                                                      5200u, 2496000u));
    assert(!titan_android_framebuffer_metadata_valid(1u, 2u, 8u,
                                                      UINT64_MAX, UINT64_MAX));

    make_dirs(root, "proc/self/ns");
    make_dirs(root, "dev/binderfs");
    make_dirs(root, "dev/dri");
    make_dirs(root, "sys/fs/cgroup");
    write_file(root, "proc/meminfo",
               "MemTotal:        1048576 kB\n"
               "MemAvailable:     524288 kB\n"
               "SwapTotal:        262144 kB\n");
    write_file(root, "proc/self/ns/mnt", "fixture\n");
    write_file(root, "proc/self/ns/pid", "fixture\n");
    write_file(root, "proc/self/ns/net", "fixture\n");
    {
        char path[1024];
        /* /dev/null is a real character device but not a Binder endpoint. */
        snprintf(path, sizeof(path), "%s/dev/binder", root);
        assert(symlink("/dev/null", path) == 0);
        write_file(root, "dev/hwbinder", "regular-file fixture\n");
        write_file(root, "dev/vndbinder", "regular-file fixture\n");
        /* A symlink to an ordinary file must not count as a device either. */
        snprintf(path, sizeof(path), "%s/dev/binderfs/binder", root);
        assert(symlink("../hwbinder", path) == 0);
    }
    write_file(root, "dev/ashmem", "fixture\n");
    /* Look-alike regular files must not be reported as graphics devices. */
    write_file(root, "dev/mali0", "regular-file fixture\n");
    write_file(root, "dev/dri/renderD128", "regular-file fixture\n");
    write_file(root, "dev/fb0", "regular-file fixture\n");
    {
        char path[1024];
        /* Character-device type is required, but this is not a real GPU. */
        snprintf(path, sizeof(path), "%s/dev/dri/card0", root);
        assert(symlink("/dev/null", path) == 0);
    }
    write_file(root, "sys/fs/cgroup/cgroup.controllers",
               "cpuset cpu io memory pids\n");
    write_file(root, "sys/fs/cgroup/memory.max", "268435456\n");
    write_file(root, "sys/fs/cgroup/memory.current", "1048576\n");
    snprintf(config, sizeof(config), "%s/kernel.config", root);
    write_file(root, "kernel.config",
               "CONFIG_ANDROID_BINDER_IPC=y\n"
               "# CONFIG_ANDROID_BINDERFS is not set\n"
               "CONFIG_ASHMEM=m\n");

    assert(titan_android_host_probe(root, config, &report) == 0);
    assert(report.mem_total_kib == 1048576u);
    assert(report.mem_available_kib == 524288u);
    assert(report.swap_total_kib == 262144u);
    /* Only the /dev/null symlink is a character device; it is not Binder. */
    assert((report.binder_devices & TITAN_ANDROID_BINDER) != 0u);
    assert((report.binder_devices & TITAN_ANDROID_HWBINDER) == 0u);
    assert((report.binder_devices & TITAN_ANDROID_VNDBINDER) == 0u);
    assert((report.binder_rw_devices & TITAN_ANDROID_BINDER) != 0u);
    assert((report.binder_rw_devices &
            (TITAN_ANDROID_HWBINDER | TITAN_ANDROID_VNDBINDER)) == 0u);
    /* A character device still must answer the Binder UAPI handshake. */
    assert(report.binder_ioctl_devices == 0u);
    assert(report.binder_set_threads_devices == 0u);
    assert(report.binder_mmap_devices == 0u);
    assert(report.binder_protocol_version == -1);
    assert(report.kernel_host_candidate == 0);
    assert((report.memory_devices & TITAN_ANDROID_ASHMEM) != 0u);
    /* Regular files with GPU node names are rejected. */
    assert((report.gpu_devices & TITAN_ANDROID_GPU_MALI) == 0u);
    assert((report.gpu_devices & TITAN_ANDROID_GPU_DRM_CARD) != 0u);
    assert((report.gpu_devices & TITAN_ANDROID_GPU_DRM_RENDER) == 0u);
    assert((report.gpu_devices & TITAN_ANDROID_GPU_FBDEV) == 0u);
    assert((report.gpu_rw_devices & TITAN_ANDROID_GPU_DRM_CARD) != 0u);
    assert((report.gpu_rw_devices & TITAN_ANDROID_GPU_DRM_RENDER) == 0u);
    assert((report.gpu_rw_devices & TITAN_ANDROID_GPU_FBDEV) == 0u);
    /* /dev/null is a character device, but it must fail DRM/FB ioctls. */
    assert(report.gpu_ioctl_devices == 0u);
    assert(report.gpu_drm_capabilities == 0u);
    assert(report.framebuffer_width == 0u);
    assert(report.framebuffer_height == 0u);
    assert(report.framebuffer_bits_per_pixel == 0u);
    assert(report.framebuffer_line_length == 0u);
    assert(report.framebuffer_memory_bytes == 0u);
    assert(report.drm_driver_name[0] == '\0');
    assert(report.drm_driver_version_major == 0);
    assert(report.drm_driver_version_minor == 0);
    assert(report.drm_driver_version_patchlevel == 0);
    /* A regular renderD128 file above must not be listed as a device node. */
    {
        char path[1024];
        snprintf(path, sizeof(path), "%s/dev/dri/renderD128", root);
        assert(unlink(path) == 0);
        assert(symlink("/dev/null", path) == 0);
    }
    /* A generic character device is listed by type but fails the DRM handshake. */
    assert(titan_android_host_probe(root, config, &report) == 0);
    assert((report.gpu_devices & TITAN_ANDROID_GPU_DRM_RENDER) != 0u);
    assert((report.gpu_rw_devices & TITAN_ANDROID_GPU_DRM_RENDER) != 0u);
    assert((report.gpu_ioctl_devices & TITAN_ANDROID_GPU_DRM_RENDER) == 0u);
    assert(report.gpu_ioctl_devices == 0u);
    assert((report.namespaces & TITAN_ANDROID_NS_MOUNT) != 0u);
    assert((report.namespaces & TITAN_ANDROID_NS_PID) != 0u);
    assert(report.binder_ipc_config == 1);
    assert(report.binderfs_config == 0);
    assert(report.ashmem_config == 1);
    assert(report.cgroup_memory == 1);
    assert(report.cgroup_memory_limit_bytes == 268435456u);
    assert(report.cgroup_memory_current_bytes == 1048576u);
    /* Presence and R/W access alone are not a live Binder kernel driver. */
    assert(report.kernel_host_candidate == 0);

    /* Missing Binder must never be reported as a candidate Android host. */
    {
        char path[1024];
        snprintf(path, sizeof(path), "%s/dev/binder", root);
        assert(unlink(path) == 0);
    }
    assert(titan_android_host_probe(root, config, &report) == 0);
    assert(report.kernel_host_candidate == 0);

    printf("Titan Android host probe tests: PASS\n");
    return 0;
}
