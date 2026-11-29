# Titan native loader — stage 1

## Scope
This adds a Titan-specific module-loading sequence on top of the existing
NextOS ARMHF so_util loader. It does not yet start Royale Offline.

## APK payload
Only these entries are ELF shared objects:
1. lib/armeabi-v7a/libfmod.so
2. lib/armeabi-v7a/libg.so
3. lib/armeabi-v7a/liboffline.so

liboffline.config.so (JSON) and libnatesworks.so (JavaScript) are data,
not ELF modules. Keep both outside the loader.

## Implemented
- Validates ELF32, little-endian, EM_ARM inputs.
- Computes PT_LOAD span from actual ELF headers rather than guessing heap sizes.
- Loads modules in APK dependency order.
- Relocates and resolves against base shims and prior module exports.
- Retains module mappings so export-name strings remain valid.
- Stops before finalization if the patched so_util reports missing imports.
- Exposes symbol lookup for the next JNI/lifecycle stage.
- Makes ELF constructor execution caller-controlled.

## Required upstream patch
Apply patches/0001-so-util-unresolved-import-count.patch to the
partyhard-upstream/ports/kotor-nextos/upstream checkout. The original
so_resolve() prints unresolved imports but returns zero; the patch adds a
counter so Titan can fail fast rather than continuing with broken relocations.

## Deliberately deferred
- No JNI_OnLoad: KOTOR's fake JavaVM/JNIEnv is not verified for Titan.
- No claim of ART, Zygote, ActivityManager, Binder, AssetManager,
  Android EGL/ANativeWindow, or Android audio compatibility.
- No GameApp entrypoint invocation and no SD installation.

## Integration contract
The caller must provide a complete ARMHF base import table, including the
Android/Bionic/GLES/audio shims required by these modules. Keep constructors
disabled until the Android callback surface is ready and constructors audited.

Build in the ARMHF NextOS target with the existing upstream so_util.c and
the required patch. The current CI compiles the loader source as an object;
it does not link or execute ELF relocations.

[executed on device: SnyX-PC (cde0589c-0418-41c7-a0c5-371e66fb4eb6)]