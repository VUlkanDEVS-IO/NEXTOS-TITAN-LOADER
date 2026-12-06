# Build 717 — Binder kernel UAPI preflight

This build adds a small ARMHF diagnostic for the Linux Binder driver boundary.

## What it does

- Tries `/dev/binder`, `/dev/vndbinder` and `/dev/hwbinder`.
- Opens a candidate device read/write and issues the documented `BINDER_VERSION` ioctl.
- Reports the protocol version and distinguishes a missing device, rejected ioctl and invalid response.
- Uses injectable syscalls so the handshake can be tested on CI without pretending that the CI host has Android Binder.

## What a pass means

`binder-driver-ready` means only that a Binder device node accepted the version ioctl and returned a non-zero protocol version. It does **not** mean that servicemanager is running, that a process can register services, or that Android framework services are available. The probe deliberately does not transact with an unknown service manager.

## ART and graphics status

- The existing ART probe is still an Android 10/API 29 ARM32 filesystem/image inventory. It does not start ART, Zygote, load DEX or execute Java bytecode.
- The existing graphics probe creates an EGL display/context and performs an actual GLES2 pbuffer clear/readback when the selected host libraries and display backend permit it. Hardware and software renderers are reported separately. It does not yet bind an SDL/ANativeWindow surface into Titan's app lifecycle.
- No Android image or proprietary Mali driver is bundled. Device-side tests are still required on the target R36S.

## Next real-runtime gates

1. Confirm Binder kernel support and service-manager availability on the exact ArkOS4Clone kernel.
2. Establish a controlled Binder process/service boundary; do not emulate successful framework calls when the kernel driver is absent.
3. Supply a legally obtained, ABI-compatible Android 10 ARM32 runtime image and validate every ELF dependency and symbol version.
4. Boot the matching ART runtime under the guest process boundary, then validate DEX loading and JNI invocation.
5. Create a GLES context on the R36S's actual Mali/Panfrost userspace and connect it to the launcher surface before enabling the APK lifecycle.
