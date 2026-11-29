# Android ART integration preflight

Titan now has a preflight contract for a supplied Android 32-bit system image. It checks for app_process32, the ARM32 linker, libart.so, Bionic libc.so, libandroid_runtime.so, core-oj.jar and framework.jar.

This is NOT an ART implementation and does not execute Java bytecode. READY_FOR_BOOTSTRAP means only that the named files exist as readable regular files. It does not prove ABI compatibility, dependency closure, linker namespaces, SELinux policy, Binder, Android services, graphics, audio, or successful ART startup.

The R36S build does not bundle Android system images or ART. A compatible ARM32 Android userspace must be supplied separately and legally. Next work is to validate the full dependency closure and design the guest-process boundary before attempting app_process32 execution. Never treat APK extraction or this preflight result as a successful Android runtime installation.
