# Titan minimal runtime strategy — no full Android firmware

ArkOS4Clone remains the booted system. Dark Loader is a normal ArkOS port. We do not flash Android, replace boot partitions, bundle SystemUI, Android Settings, a home screen, or a full Android image.

Titan is our own runtime/loader, not a separately downloadable Android subsystem. Reuse only coherent Android platform components required by the selected application, built from one matching Android version and ABI:
- Bionic libc/libm/libdl, Android dynamic linker and linker namespaces;
- ART runtime, app_process32, boot class path and matching boot image files;
- only the Android JNI/native APIs and framework services called by the target APK;
- Binder service endpoints or real compatible bridges;
- target-matched EGL/GLES/gralloc, audio, input, network and surface integration.

A random collection of .so files cannot replace this contract. Unsupported service calls must fail explicitly, not return fake success.

The public andr36oid Android 11 project is a source/reference for the R36S device, kernel, vendor stack and runtime. It is not the firmware to install and will not be packaged as a complete image. Its device config is built around a dedicated Linux 5.10 kernel; compatibility with the exact ArkOS4Clone kernel must be verified before reusing binaries or vendor libraries.

Sources:
- https://github.com/andr36oid/android_device_gameconsole_r36s/tree/lineage-18.1
- https://github.com/andr36oid/android_kernel_gameconsole_r36s/tree/lineage-18.1
- https://github.com/andr36oid/android_kernel_gameconsole_r36s/blob/lineage-18.1/arch/arm64/configs/lineageos_r36s_defconfig
- https://github.com/andr36oid/releases/releases

Runtime gates: identify exact ArkOS kernel/DTB, ABI, Mali driver, RAM and Binder/Ashmem; create a versioned component manifest; implement Titan's Bionic/linker/ABI boundary; start ART and run a real DEX test without SystemUI; implement only app-required framework services; bind GLES, audio, input and network; then run the unmodified APK and verify gameplay on device.

CI compilation, APK extraction, ELF inventory or a pbuffer test is not a passing runtime gate.
