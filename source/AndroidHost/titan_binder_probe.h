#ifndef TITAN_BINDER_PROBE_H
#define TITAN_BINDER_PROBE_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define TITAN_BINDER_PATH_MAX 128

typedef enum TitanBinderProbeStatus {
    TITAN_BINDER_DEVICE_MISSING = 0,
    TITAN_BINDER_IOCTL_UNAVAILABLE = 1,
    TITAN_BINDER_PROTOCOL_INVALID = 2,
    TITAN_BINDER_DRIVER_READY = 3
} TitanBinderProbeStatus;

typedef struct TitanBinderProbeReport {
    TitanBinderProbeStatus status;
    int system_error;
    uint32_t protocol_version;
    char device_path[TITAN_BINDER_PATH_MAX];
} TitanBinderProbeReport;

/* Injectable syscalls keep the UAPI handshake testable without a Binder kernel
 * driver. A passing result proves only that BINDER_VERSION answered; it does
 * not prove servicemanager, framework services, or Android IPC are running. */
typedef struct TitanBinderProbeOps {
    int (*open_device)(const char *path, int flags);
    int (*ioctl_device)(int fd, unsigned long request, void *argument);
    int (*close_device)(int fd);
} TitanBinderProbeOps;

int titan_binder_probe_device(const char *path,
                              const TitanBinderProbeOps *ops,
                              TitanBinderProbeReport *out);
const char *titan_binder_probe_status_name(TitanBinderProbeStatus status);

#ifdef __cplusplus
}
#endif
#endif
