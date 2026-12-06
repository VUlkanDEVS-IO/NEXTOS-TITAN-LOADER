#define _GNU_SOURCE
#include "titan_binder_probe.h"

#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <sys/ioctl.h>
#include <unistd.h>

struct titan_binder_version {
    uint32_t protocol_version;
};

#define TITAN_BINDER_VERSION _IOWR('b', 9, struct titan_binder_version)

static int real_open(const char *path, int flags) {
    return open(path, flags);
}
static int real_ioctl(int fd, unsigned long request, void *argument) {
    return ioctl(fd, request, argument);
}
static int real_close(int fd) {
    return close(fd);
}

const char *titan_binder_probe_status_name(TitanBinderProbeStatus status) {
    switch (status) {
    case TITAN_BINDER_DEVICE_MISSING: return "device-missing";
    case TITAN_BINDER_IOCTL_UNAVAILABLE: return "binder-version-ioctl-unavailable";
    case TITAN_BINDER_PROTOCOL_INVALID: return "invalid-protocol-version";
    case TITAN_BINDER_DRIVER_READY: return "binder-driver-ready";
    default: return "unknown";
    }
}

int titan_binder_probe_device(const char *path,
                              const TitanBinderProbeOps *provided,
                              TitanBinderProbeReport *out) {
    TitanBinderProbeOps defaults = {real_open, real_ioctl, real_close};
    const TitanBinderProbeOps *ops = provided ? provided : &defaults;
    struct titan_binder_version version = {0};
    int fd;
    int saved_error;

    if (!out) return -1;
    memset(out, 0, sizeof(*out));
    out->status = TITAN_BINDER_DEVICE_MISSING;
    if (!path || !path[0] || strlen(path) >= sizeof(out->device_path) ||
        !ops->open_device || !ops->ioctl_device || !ops->close_device)
        return -1;

    memcpy(out->device_path, path, strlen(path) + 1u);
    fd = ops->open_device(path, O_RDWR | O_CLOEXEC);
    if (fd < 0) {
        out->system_error = errno;
        return 0;
    }

    if (ops->ioctl_device(fd, TITAN_BINDER_VERSION, &version) < 0) {
        saved_error = errno;
        (void)ops->close_device(fd);
        out->status = TITAN_BINDER_IOCTL_UNAVAILABLE;
        out->system_error = saved_error;
        return 0;
    }

    (void)ops->close_device(fd);
    out->protocol_version = version.protocol_version;
    if (version.protocol_version == 0u) {
        out->status = TITAN_BINDER_PROTOCOL_INVALID;
        return 0;
    }
    out->status = TITAN_BINDER_DRIVER_READY;
    return 0;
}
