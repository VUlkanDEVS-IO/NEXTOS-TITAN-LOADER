# Android guest runtime on NEXTOS — engineering direction

## Non-negotiable target

Run the unmodified official Clash Royale APK on the R36S while NEXTOS remains the host environment. This project is not switching the user's handheld to another firmware and is not replacing the game with a launcher demo.

## Chosen architecture to investigate

The Linux NEXTOS system remains the host. A separate Android userspace root is hosted as a guest environment on the same Linux kernel. The guest must contain and start the real Android components together:

- Android init and property service;
- Bionic libc/linker and Android linker namespaces;
- ART, Zygote and the Java class-loading/runtime environment;
- Android Framework services, including Binder-based services and Package Manager;
- graphics, audio, input, network and application lifecycle integration.

This is not a plan to copy a few .so files into the Linux filesystem. ART and Framework must start as a coherent Android userspace. The exact isolation mechanism (mount/PID namespaces with a controlled root, or a tighter container launcher) will be selected only after kernel facilities and service startup are demonstrated on the target.

## Same-device source reference

The public andr36oid project contains an Android 11 / LineageOS 18.1 device configuration for lineage_r36s and a kernel tree for the RK3326 R36S. Its device product enables the regular Android product build; its optional 64-bit-only Zygote switch is commented out, so the checked-in configuration does not intentionally remove 32-bit app support.

The R36S Android kernel configuration includes Binder IPC, the classic Binder device set (binder,hwbinder,vndbinder), Ashmem, memory cgroups, namespaces and an Android-oriented Mali Bifrost driver configuration. This is valuable same-hardware engineering evidence. It does not prove the Linux kernel currently shipped by NEXTOS has those settings, nor that the Android image can be started as a guest under NEXTOS.

References:
- Device tree: https://github.com/andr36oid/android_device_gameconsole_r36s/tree/lineage-18.1
- R36S kernel: https://github.com/andr36oid/android_kernel_gameconsole_r36s/tree/lineage-18.1
- Kernel defconfig: https://github.com/andr36oid/android_kernel_gameconsole_r36s/blob/lineage-18.1/arch/arm64/configs/lineageos_r36s_defconfig
- Android build environment: https://github.com/andr36oid/docker_build
- Android 11 release metadata: https://github.com/andr36oid/releases/releases

These repositories are references and potential upstream sources. No firmware image is flashed by this project, and no third-party ROM binary is copied into this repository.

## Existing Android-in-container implementation to evaluate

ReDroid is a concrete upstream reference for the guest model: its documentation describes Android 11 images for ARM64, started as Android-in-container on a Linux host, using the host kernel rather than a full CPU-emulation layer. Its setup documentation calls out Binder and Ashmem support as host-kernel prerequisites. That aligns with the direction here and gives us an implementation to study instead of inventing every namespace/init detail ourselves.

We will evaluate its Android 11 ARM64 userspace and container startup code for reusable guest-boot pieces. We will not assume its stock graphics path is compatible with the R36S: the documented accelerated paths focus on AMD, Intel and virtio-gpu, not the R36S Mali driver. The same-device Android 11 kernel/vendor configuration remains the more relevant graphics reference.

References:
- ReDroid documentation: https://github.com/remote-android/redroid-doc
- ReDroid Android 11 image: https://hub.docker.com/r/redroid/redroid
- ReDroid container setup and kernel requirements: https://github.com/ArtBreguez/redroid-docs#overview

This is still an Android guest hosted by NEXTOS, not a request to replace NEXTOS with another firmware.

## Build 88 — host primitive inventory

titan-android-host-probe is a read-only diagnostic compiled for ARMHF and included in the SD-card package. It reports:

- kernel identity and available/total RAM and swap from /proc/meminfo;
- Binder device nodes and read/write access;
- Ashmem and memfd_create availability;
- mount/PID/network/IPC/UTS/user namespace visibility;
- memory cgroup availability;
- likely GPU device nodes (Mali, DRM and framebuffer);
- Binder IPC, BinderFS and Ashmem settings when a plain-text kernel .config is supplied.

A kernel_host_candidate result means only that a minimum set of Linux host primitives was detected. It is not an ART boot result, a Framework result, a GPU acceleration result, or proof that an APK can launch. Unknown kernel config values are reported as unknown instead of guessed.

Run on the R36S from the extracted package:

    ./titan-android-host-probe

When a readable plain-text kernel config exists, pass it explicitly:

    ./titan-android-host-probe --config /path/to/kernel.config

The probe does not mount filesystems, create device nodes, change permissions, load kernel modules, or modify firmware.

## Required acceptance gates

1. Host kernel gate: collect the probe output from the actual NEXTOS/R36S kernel. Confirm Binder device access, Ashmem/memfd, namespaces, cgroups and available memory. Missing kernel support becomes a kernel-port task, not a reason to silently change firmware.
2. Android root gate: assemble a compatible Android 11 ARM userspace from auditable source/build outputs, with matching system/vendor components and correct ownership, permissions, properties and linker namespaces.
3. Runtime boot gate: start Android init, Binder services, Zygote and ART in the guest. Execute a small real DEX/JAR test app through ART; merely finding libart.so does not pass.
4. Framework gate: start Package Manager and the services the target app actually calls. Install and launch an unmodified test APK.
5. Hardware gate: establish a real EGL/GLES context and rendering path on the R36S GPU, plus audio, input/touch and network.
6. Game gate: install the official unmodified Clash Royale package, complete login, reach a match, render frames, accept controls and sustain a repeatable session.

Every gate must have logs and a reproducible test. CI compilation, QEMU, file-presence probes and old offline APK experiments do not substitute for the physical-device and official-game gates.

## Memory and storage policy

The R36S is a tight-memory target. We will measure total and available RAM on the actual device and record the idle Android guest, ART/zygote, Framework, game process, graphics buffers and peak memory separately. We will optimize services and processes only after identifying what the target app requires. Do not claim that a memory budget is safe from an estimate alone.

The Android 11 reference build process is large and uses substantial host build storage. That is build-machine cost, not necessarily runtime RAM; keep those constraints separate. Do not flash or repartition the user's card as part of a diagnostic step.
