# Official Android APK compatibility

## Decision

The target is the official online Clash Royale and Brawl Stars apps. The launcher must not alter game binaries, authentication, network traffic, anti-cheat, or game memory.

## Why the launcher cannot start an APK directly

The R36S runs a Linux ARMHF userspace. An APK is an Android application package, not a Linux executable. Starting it requires Android runtime components such as ART, Bionic compatibility, Android framework services, graphics and input integration. SDL2 only provides the native launcher UI; it does not execute APKs.

## Current project evidence

The earlier TitanRuntime checkout contains an ELF native-library loader and a partial JNI ABI foundation. Its own bootstrap deliberately stops before calling game entrypoints. It explicitly lacks a complete ART/class loader/Android framework and does not complete EGL/GLES, FMOD audio, or the game application lifecycle. It is therefore not a suitable runtime for official Supercell APKs.

## Required gates before enabling Launch

1. Identify the exact APK version and supported ABIs from the official package.
2. Verify the R36S kernel and userspace can host a compatible Android runtime.
3. Verify ART, Bionic, required Android framework services, TLS/network stack and certificate handling.
4. Verify GPU acceleration and EGL/GLES compatibility on the actual RK3326 device.
5. Validate login and online gameplay using the unmodified official app.
6. Validate controller-to-touch mapping without bypassing any game security.

Until all gates pass, the launcher must display a clear blocked state and must not pretend that a game has launched.

## Practical constraint

The R36S is a low-memory handheld designed around Linux retro-gaming firmware. A complete Android runtime plus modern online games may exceed available memory, graphics, kernel, or service requirements. This is an engineering risk to test, not a compatibility claim.

## Current status

- Native SDL2 launcher UI: prototype source written, not yet compiled.
- Official APK execution: blocked / runtime missing.
- Gamepad navigation in launcher: implemented in source, not yet tested on hardware.
- Virtual touch: not implemented.
- Game-specific calibration: pending.
