#define _GNU_SOURCE

#include "titan_binder_probe.h"

#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <sys/ioctl.h>

struct fake_binder_version { uint32_t protocol_version; };
#define EXPECTED_BINDER_VERSION _IOWR('b', 9, struct fake_binder_version)

static int g_open_result = 17;
static int g_ioctl_result = 0;
static uint32_t g_version = 8u;
static int g_open_calls;
static int g_ioctl_calls;
static int g_close_calls;
static unsigned long g_request;
static int g_flags;

static int fake_open(const char *path, int flags) {
    if (strcmp(path, "/dev/binder") != 0) return -1;
    ++g_open_calls;
    g_flags = flags;
    if (g_open_result < 0) errno = ENOENT;
    return g_open_result;
}
static int fake_ioctl(int fd, unsigned long request, void *argument) {
    struct fake_binder_version *version = argument;
    if (fd != 17) return -1;
    ++g_ioctl_calls;
    g_request = request;
    if (g_ioctl_result < 0) { errno = ENOTTY; return -1; }
    version->protocol_version = g_version;
    return 0;
}
static int fake_close(int fd) {
    if (fd != 17) return -1;
    ++g_close_calls;
    return 0;
}
static void reset_fake(void) {
    g_open_result = 17; g_ioctl_result = 0; g_version = 8u;
    g_open_calls = g_ioctl_calls = g_close_calls = 0;
    g_request = 0; g_flags = 0;
}
int main(void) {
    TitanBinderProbeOps ops = {fake_open, fake_ioctl, fake_close};
    TitanBinderProbeReport report;

    reset_fake();
    if (titan_binder_probe_device("/dev/binder", &ops, &report) != 0 ||
        report.status != TITAN_BINDER_DRIVER_READY ||
        report.protocol_version != 8u || g_request != EXPECTED_BINDER_VERSION ||
        !(g_flags & O_RDWR) || !(g_flags & O_CLOEXEC) ||
        g_open_calls != 1 || g_ioctl_calls != 1 || g_close_calls != 1)
        return 1;

    reset_fake(); g_open_result = -1;
    if (titan_binder_probe_device("/dev/binder", &ops, &report) != 0 ||
        report.status != TITAN_BINDER_DEVICE_MISSING ||
        report.system_error != ENOENT || g_ioctl_calls || g_close_calls)
        return 2;

    reset_fake(); g_ioctl_result = -1;
    if (titan_binder_probe_device("/dev/binder", &ops, &report) != 0 ||
        report.status != TITAN_BINDER_IOCTL_UNAVAILABLE ||
        report.system_error != ENOTTY || g_close_calls != 1)
        return 3;

    reset_fake(); g_version = 0u;
    if (titan_binder_probe_device("/dev/binder", &ops, &report) != 0 ||
        report.status != TITAN_BINDER_PROTOCOL_INVALID || g_close_calls != 1)
        return 4;

    if (titan_binder_probe_device("", &ops, &report) != -1 ||
        titan_binder_probe_device("/dev/binder", NULL, NULL) != -1)
        return 5;
    if (strcmp(titan_binder_probe_status_name(TITAN_BINDER_DRIVER_READY),
               "binder-driver-ready") != 0)
        return 6;

    puts("Titan Binder UAPI handshake tests: PASS");
    return 0;
}
