# Android runtime bring-up tools

This folder contains the Build 708 device-side probes compiled as ARMHF binaries:

- `titan-android-host-probe`: kernel/device/cgroup inventory and Binder UAPI probes.
- `titan-graphics-probe`: EGL/GLES2 pbuffer rendering and pixel readback.
- `titan-art-image-probe`: strict preflight of a separately supplied Android 10 ARM32 system image.

The probes are diagnostics, not an Android runtime. They do not install an Android system,
start ART, Zygote or system_server, implement a Binder service manager, or launch an APK.

Run `./diagnose-r36s.sh` from this directory on the R36S. The ART inventory requires an
explicit root path; the default package does not bundle Android system files.
