# Android ART integration preflight

The preflight validates the core ARM32 Android userspace image. app_process32 and linker must be ELF32 little-endian ARM EABI5 images with a non-empty PT_LOAD segment (ET_EXEC or ET_DYN). libart.so, libc.so, libm.so, libdl.so, liblog.so, libandroid.so and libandroid_runtime.so must be ELF32 little-endian ARM EABI5 shared objects (ET_DYN). core-oj.jar and framework.jar must begin with a ZIP local-file signature. The Bionic baseline is now explicit: libc, libm, libdl and the Android logging/native API libraries must all be present as ARM32 shared objects. Files are opened without following a final symlink.

The result distinguishes missing components from present-but-invalid files. READY_FOR_BOOTSTRAP is only a structural preflight result. It does NOT prove ELF dependency closure, matching Android release/API level, linker namespaces, SELinux policy, Binder, service availability, graphics/audio, or successful ART startup.

This is NOT an ART implementation and does not execute Java bytecode. The R36S package does not bundle an Android system image. A compatible ARM32 Android userspace must be supplied separately and legally. Next work must validate the full dependency closure and design the Android guest-process/service boundary before attempting app_process32 execution.
