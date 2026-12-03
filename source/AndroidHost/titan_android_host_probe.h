#ifndef TITAN_ANDROID_HOST_PROBE_H
#define TITAN_ANDROID_HOST_PROBE_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

enum {
    TITAN_ANDROID_BINDER = 1u << 0,
    TITAN_ANDROID_HWBINDER = 1u << 1,
    TITAN_ANDROID_VNDBINDER = 1u << 2,
    TITAN_ANDROID_ASHMEM = 1u << 0,
    TITAN_ANDROID_MEMFD = 1u << 1,
    TITAN_ANDROID_GPU_MALI = 1u << 0,
    TITAN_ANDROID_GPU_DRM_CARD = 1u << 1,
    TITAN_ANDROID_GPU_DRM_RENDER = 1u << 2,
    TITAN_ANDROID_GPU_FBDEV = 1u << 3,
    TITAN_ANDROID_DRM_CAP_DUMB_BUFFER = 1u << 0,
    TITAN_ANDROID_DRM_CAP_PRIME = 1u << 1,
    TITAN_ANDROID_DRM_CAP_SYNCOBJ = 1u << 2,
    TITAN_ANDROID_DRM_CAP_SYNCOBJ_TIMELINE = 1u << 3,
    TITAN_ANDROID_NS_MOUNT = 1u << 0,
    TITAN_ANDROID_NS_PID = 1u << 1,
    TITAN_ANDROID_NS_NET = 1u << 2,
    TITAN_ANDROID_NS_IPC = 1u << 3,
    TITAN_ANDROID_NS_UTS = 1u << 4,
    TITAN_ANDROID_NS_USER = 1u << 5
};

/* -1 means the kernel configuration was not readable; 0 = disabled; 1 = enabled. */
typedef struct TitanAndroidHostReport {
    char machine[64];
    char kernel_release[128];
    uint64_t mem_total_kib;
    uint64_t mem_available_kib;
    uint64_t swap_total_kib;
    uint64_t cgroup_memory_limit_bytes;
    uint64_t cgroup_memory_current_bytes;
    uint32_t binder_devices;
    uint32_t binder_rw_devices;
    uint32_t binder_ioctl_devices;
    uint32_t binder_set_threads_devices;
    uint32_t binder_mmap_devices;
    int binder_protocol_version; /* -1 = no successful BINDER_VERSION ioctl */
    uint32_t memory_devices;
    uint32_t gpu_devices; /* Character-device nodes present, not proof of acceleration. */
    uint32_t gpu_rw_devices; /* Nodes for which this process has R/W access. */
    uint32_t gpu_ioctl_devices; /* DRM version or valid framebuffer ioctl response. */
    uint32_t gpu_drm_capabilities; /* Nonzero DRM_GET_CAP responses; not GLES/Vulkan proof. */
    uint32_t framebuffer_width;
    uint32_t framebuffer_height;
    uint32_t framebuffer_bits_per_pixel;
    uint64_t framebuffer_line_length;
    uint64_t framebuffer_memory_bytes;
    char drm_driver_name[64]; /* Sanitized name returned by DRM_IOCTL_VERSION. */
    int drm_driver_version_major;
    int drm_driver_version_minor;
    int drm_driver_version_patchlevel;
    uint32_t namespaces;
    int binder_ipc_config;
    int binderfs_config;
    int ashmem_config;
    int cgroup_memory;
    int kernel_host_candidate;
} TitanAndroidHostReport;

/*
 * Inspect a Linux host without changing it.
 *
 * root is a filesystem prefix used for /proc, /dev and /sys inspection.
 * Pass "/" for the live system or a temporary directory for tests.
 * kernel_config is an optional plain-text kernel .config path. It is not
 * required; absent config values remain -1 (unknown), never guessed.
 */
/* Validate framebuffer geometry before treating ioctl metadata as usable. */
int titan_android_framebuffer_metadata_valid(uint32_t width, uint32_t height,
                                              uint32_t bits_per_pixel,
                                              uint64_t line_length,
                                              uint64_t memory_bytes);

int titan_android_host_probe(const char *root, const char *kernel_config,
                             TitanAndroidHostReport *out);

#ifdef __cplusplus
}
#endif

#endif
