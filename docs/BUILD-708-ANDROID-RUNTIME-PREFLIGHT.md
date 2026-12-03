# Build 708 — real Android runtime bring-up prerequisites

**Target:** R36S / RK3326, ArkOS4Clone host userspace, Android ARM32 guest  
**Scope:** harden the runtime image gate and add real kernel/graphics capability probes

## What this checkpoint implements

### ART image inventory (not ART execution)

The previous preflight treated a four-byte ZIP local-file signature as a JAR and required only
a small subset of the Android runtime files. That was too weak to identify an Android image
that can even be considered for an ART bootstrap.

Build 708 changes the result name to `image-complete` and validates, at minimum:

- ARM32 little-endian EABI5, soft/softfp argument ABI ELF images with bounded
  `PT_LOAD` and `PT_DYNAMIC` segments for `app_process32`, `linker`,
  `dex2oat`, `libart.so`, `libart-compiler.so`, `libartbase.so`,
  `libnativehelper.so`, Bionic and required Android native libraries.
- ZIP/JAR end-of-central-directory, central-directory and local-header structure
  for `core-oj.jar`, `core-libart.jar`, `framework.jar` and `services.jar`.
- ART/OAT/VDEX magic for the ARM boot image set.

The new `titan-art-image-probe --root PATH` reports missing and invalid bitmasks.
It does **not** execute `app_process32`, create a VM, verify every ELF dependency,
load DEX, or start Zygote. A structurally complete image is only a necessary condition.

### Binder kernel path

The read-only device inventory is strengthened into a driver contract probe. For each
Binder domain it now requires a character device, an `O_RDWR` open, a successful
`BINDER_VERSION` ioctl, successful `BINDER_SET_MAX_THREADS`, and a read-only
transaction-buffer `mmap` which is immediately unmapped. The report has independent
masks for each stage and for each Binder domain.

This tests the kernel Binder interface only. It does not register a context manager,
send a service-manager transaction, start `servicemanager`, `hwservicemanager`,
`vndservicemanager`, `system_server`, or prove Android framework service availability.
The host-candidate bit remains deliberately strict.

### EGL/GLES real render smoke test

The new `titan-graphics-probe` dynamically loads the host's EGL and GLES libraries,
initializes an EGL display, chooses a GLES2 pbuffer config, creates a context and pbuffer,
makes the context current, clears a 16x16 surface red and checks the result with
`glReadPixels`.

Renderer classification is conservative:

- known software rasterizers report `rendered-software`;
- known GPU renderer names (including Mali-G31/Panfrost families) report
  `rendered-hardware`;
- an unknown renderer reports `rendered-unclassified`, never hardware by default.

This is a real pbuffer render test, not proof of an Android `ANativeWindow`, a window-system
surface, the full game shader/extension set, or a stable 640x480 display path. The diagnostic
script reports the exact renderer string and pixel readback.

## What remains deliberately unimplemented

- ART/Runtime initialization, DEX verification/loading, class linking, GC, JNI invocation
  against real ART objects, Zygote and Java application lifecycle.
- Binder context-manager/service-manager transactions, Android init, service registration,
  system_server and framework permissions/SELinux.
- Mali EGL window surfaces, ANativeWindow, AndroidBitmap, real game swapchain/present,
  input/touch, audio, Wi-Fi/TLS integration.
- A physical R36S run of these probes and a complete Android image has not yet been supplied
  or tested in this workflow.

No Binder provider or JNI success stub is added. Launch stays blocked.

## R36S validation procedure

1. Copy the updated SD package to the card and launch the read-only `diagnose-r36s.sh`.
2. Keep the generated diagnostic file intact. It includes the kernel release, device nodes,
   Binder ioctl/mmap masks, EGL/GLES libraries, renderer name, GL version and pixel readback.
3. To run the ART inventory, place a legally obtained Android 10/API-29 ARM32 system root
   beneath `darklauncher/android-root/` and run
   `./titan-art-image-probe --root ./android-root`. Do not copy proprietary firmware images
   from another device without permission.
4. Return the full diagnostic and ART preflight JSON before choosing the actual Binder/service
   and graphics implementation path.

## Acceptance boundary

Host and ARMHF/QEMU tests validate the parsers, wrappers and renderer classification logic.
Only the physical R36S can validate the installed kernel driver, real Binder mmap, EGL context,
GLES readback and Mali renderer. Even those probes do not equal successful ART/Zygote startup
or Clash Royale execution.
