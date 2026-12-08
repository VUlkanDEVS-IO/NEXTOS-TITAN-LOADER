# Build 718 — R36S physical hardware validation package

## Purpose

This checkpoint makes the previously CI-only probes runnable on the actual R36S without requiring Desktop Commander or a terminal session. It does not claim that Clash Royale launches.

## Changes

- Fix the Binder probe test's feature-test macro so glibc exposes `O_CLOEXEC` when the test is compiled as C11.
- Fix the SD package staging command that mistakenly passed the ART probe destination as a second copy source.
- Add a one-click EmulationStation port entry: `roms/ports/NEXTOS TITAN - Diagnostico.sh`.
- Package the read-only R36S host, EGL/GLES, Binder and ART-image probes beside that entry.
- Save the device report as `roms/ports/nextos-r36s-diagnostic.txt` on the SD card. The ART probe only inventories a separately supplied `roms/ports/android-root/`; it never starts ART.

## How to run on the R36S

1. Extract the Actions artifact ZIP at the SD-card root, keeping both `darklauncher/` and `roms/ports/`.
2. In EmulationStation, open **Ports** and launch **NEXTOS TITAN - Diagnostico**.
3. Wait for the completion message, then retrieve `roms/ports/nextos-r36s-diagnostic.txt` from the SD card.
4. Upload that text report in the conversation.

The diagnostic script is read-only: it does not change firmware, kernel settings, game files, APKs, saves or partitions.

## What the report can establish

- Actual ArkOS/ArkOS4Clone kernel release, machine and available memory.
- Binder device nodes and UAPI handshake readiness.
- EGL/GLES library loading, pbuffer context creation, renderer identification and pixel readback.
- Device nodes, framebuffer/DRM visibility, namespaces and relevant kernel configuration.
- Whether a separately supplied Android 10/API 29 ARM32 image has the expected structural files.

A green Binder driver result is not a running Android service manager. A successful EGL pbuffer is not proof that the game surface is integrated. A complete ART image inventory is not proof that ART boots. Those require later runtime tests.

## Acceptance gate

CI must pass the host tests, ARMHF/QEMU tests, package staging and archive validation. The physical gate remains pending until a report generated on the user's R36S is reviewed.
