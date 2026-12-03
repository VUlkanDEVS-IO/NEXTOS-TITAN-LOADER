# Android ART image preflight (API 29 / ARM32)

The probe is a **structural inventory only**, not an ART runtime. It requires an explicit
Android system root supplied separately by the user.

It checks:
- ARM32 little-endian EABI5 (soft/softfp argument ABI) ELF files with bounded PT_LOAD and
  PT_DYNAMIC segments for app_process32, linker, dex2oat, libart, libart-compiler, libartbase,
  libnativehelper, Bionic, libandroid_runtime and the required native support libraries.
- Real ZIP/JAR structure (EOCD, central-directory header and local-file header) for core-oj,
  core-libart, framework and services jars. A four-byte PK header is not accepted.
- Expected ART/OAT/VDEX boot-image magic in either the arm/ subdirectory or framework root.

The result states missing and invalid component bitmasks. `image-complete` only means that the
listed files pass this structural inventory. It does NOT prove:
- all DT_NEEDED dependencies or symbol versions resolve;
- the image matches the kernel/userspace/SELinux policy;
- app_process32 can be executed under the host's Bionic/loader boundary;
- ART initializes, verifies/loads DEX, starts its GC, creates Zygote or launches system_server;
- Binder services, EGL/GLES, audio, input or a full APK lifecycle are available.

The R36S package does not bundle Android framework/runtime files. Supply a legally obtained
Android 10/API-29 ARM32 system image separately under `android-root/`; do not assume another
device's proprietary firmware is redistributable or compatible.

The next implementation stage must establish the actual Binder service-manager contract and
the guest process boundary before attempting ART/Zygote startup. A host preflight is not a
substitute for running it on the physical R36S.
