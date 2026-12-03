#include "titan_android_host_probe.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int main(int argc, char **argv) {
    const char *root = "/";
    const char *config = NULL;
    TitanAndroidHostReport r;
    int i;

    for (i = 1; i < argc; ++i) {
        if (strcmp(argv[i], "--root") == 0 && i + 1 < argc) {
            root = argv[++i];
        } else if (strcmp(argv[i], "--config") == 0 && i + 1 < argc) {
            config = argv[++i];
        } else {
            fprintf(stderr, "Usage: %s [--root DIR] [--config KERNEL_CONFIG]\n",
                    argv[0]);
            return 64;
        }
    }
    if (titan_android_host_probe(root, config, &r) != 0) {
        fprintf(stderr, "Android host probe failed\n");
        return 1;
    }

    printf("{\n");
    printf("  \"machine\":\"%s\",\n", r.machine);
    printf("  \"kernel_release\":\"%s\",\n", r.kernel_release);
    printf("  \"mem_total_kib\":%llu,\n",
           (unsigned long long)r.mem_total_kib);
    printf("  \"mem_available_kib\":%llu,\n",
           (unsigned long long)r.mem_available_kib);
    printf("  \"swap_total_kib\":%llu,\n",
           (unsigned long long)r.swap_total_kib);
    printf("  \"binder_devices_mask\":%u,\n", r.binder_devices);
    printf("  \"binder_rw_devices_mask\":%u,\n", r.binder_rw_devices);
    printf("  \"binder_ioctl_devices_mask\":%u,\n", r.binder_ioctl_devices);
    printf("  \"binder_set_threads_devices_mask\":%u,\n", r.binder_set_threads_devices);
    printf("  \"binder_mmap_devices_mask\":%u,\n", r.binder_mmap_devices);
    printf("  \"memory_devices_mask\":%u,\n", r.memory_devices);
    printf("  \"gpu_devices_mask\":%u,\n", r.gpu_devices);
    printf("  \"gpu_rw_devices_mask\":%u,\n", r.gpu_rw_devices);
    printf("  \"gpu_ioctl_devices_mask\":%u,\n", r.gpu_ioctl_devices);
    printf("  \"gpu_drm_capabilities_mask\":%u,\n", r.gpu_drm_capabilities);
    printf("  \"framebuffer_width\":%u,\n", r.framebuffer_width);
    printf("  \"framebuffer_height\":%u,\n", r.framebuffer_height);
    printf("  \"framebuffer_bits_per_pixel\":%u,\n", r.framebuffer_bits_per_pixel);
    printf("  \"framebuffer_line_length\":%llu,\n", (unsigned long long)r.framebuffer_line_length);
    printf("  \"framebuffer_memory_bytes\":%llu,\n", (unsigned long long)r.framebuffer_memory_bytes);
    printf("  \"drm_driver_name\":\"%s\",\n", r.drm_driver_name);
    printf("  \"drm_driver_version\":\"%d.%d.%d\",\n",
           r.drm_driver_version_major, r.drm_driver_version_minor,
           r.drm_driver_version_patchlevel);
    printf("  \"namespaces_mask\":%u,\n", r.namespaces);
    printf("  \"config\":{\n");
    printf("    \"binder_ipc\":%d,\n", r.binder_ipc_config);
    printf("    \"binderfs\":%d,\n", r.binderfs_config);
    printf("    \"ashmem\":%d\n", r.ashmem_config);
    printf("  },\n");
    printf("  \"cgroup_memory\":%s,\n",
           r.cgroup_memory ? "true" : "false");
    printf("  \"kernel_host_candidate\":%s\n",
           r.kernel_host_candidate ? "true" : "false");
    printf("}\n");

    return 0;
}
