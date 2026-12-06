#include "titan_binder_probe.h"

#include <stdio.h>

int main(void) {
    static const char *const paths[] = {
        "/dev/binder", "/dev/vndbinder", "/dev/hwbinder"
    };
    TitanBinderProbeReport report;
    size_t i;

    for (i = 0; i < sizeof(paths) / sizeof(paths[0]); ++i) {
        if (titan_binder_probe_device(paths[i], NULL, &report) != 0) {
            fprintf(stderr, "Binder probe argument or syscall setup error\n");
            return 64;
        }
        if (report.status == TITAN_BINDER_DRIVER_READY) break;
    }

    printf("{\n  \"status\":\"%s\",\n  \"device\":\"%s\",\n"
           "  \"protocol_version\":%u,\n  \"errno\":%d\n}\n",
           titan_binder_probe_status_name(report.status),
           report.device_path, report.protocol_version, report.system_error);

    /* Driver readiness is only a kernel UAPI handshake, not a running
     * Android servicemanager or usable framework Binder service graph. */
    return report.status == TITAN_BINDER_DRIVER_READY ? 0 : 1;
}
