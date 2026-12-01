# Build 700 — APK-backed Android NDK assets

Date: 2026-12-01  
CI validation: Build 700 ARMHF/QEMU and package assembly passed in [Actions run 46765079102](https://github.com/VUlkanDEVS-IO/NEXTOS-TITAN-LOADER/actions/runs/46765079102). A follow-up validation of the 128-APK capacity change is running in [Actions run 46765198260](https://github.com/VUlkanDEVS-IO/NEXTOS-TITAN-LOADER/actions/runs/46765198260).

## Added exports

The Titan provider table grows from 425 to 436 unique exports with 11 NDK asset APIs:

- `AAssetManager_fromJava`, `AAssetManager_open`
- `AAsset_close`, `AAsset_read`, `AAsset_seek64`
- `AAsset_getLength`, `AAsset_getLength64`, `AAsset_getRemainingLength64`
- `AAsset_getBuffer`, `AAsset_isAllocated`, `AAsset_openFileDescriptor64`

## APK ZIP backend

New files:
- `source/TitanRuntime/include/titan_guest_assets.h`
- `source/TitanRuntime/src/titan_guest_assets.c`
- `source/TitanRuntime/src/titan_guest_assets_test.c`

The manager opens staged APK split files and searches their ZIP central directories for entries under `assets/`. It supports ZIP stored entries and raw-deflate entries backed by zlib. Reads are streamed; seeking a compressed asset resets and advances the inflater. Stored assets return a duplicated APK descriptor with the asset's offset/length. Compressed assets can be materialized to a temporary descriptor. Both are adopted into the sandbox virtual guest-FD table, so the value returned by AAsset_openFileDescriptor64 is a guest FD rather than a raw host FD; the guest filesystem must be initialized first.

The implementation currently accepts up to 128 APK files per manager, rejects encrypted/unsupported entries and Zip64, limits `AAsset_getBuffer` allocations to 128 MiB, and validates CRC when materializing a buffer. Asset paths are checked against absolute paths and `..` traversal.

## JNI boundary — not yet integrated

`AAssetManager_fromJava` only returns the manager when the exact Java AssetManager reference has first been registered with `titan_guest_assets_bind_java_manager`. This deliberately avoids treating an arbitrary jobject as a valid asset manager.

The real JNI/ART bridge still needs to create/hold the Java global reference, bind it, and initialize the manager with the staged APK split paths in correct search order. Until that bridge exists, the provider is independently testable but is not yet available to the actual game startup path.

## Validation

- Host synthetic-APK test passed.
- ARMHF cross-compilation passed.
- ARMHF/QEMU test passed for compressed ZIP asset open/read/seek, buffer materialization, CRC validation, remaining length, compressed file descriptor, missing entry and path traversal rejection.
- Platform provider table test passed with exactly 436 unique exports.
- DarkLauncher screenshot, ZIP assembly and package validation passed in Build 700 CI.
- The 128-APK capacity follow-up passed cross-compilation and is completing its package job.

## Deferred / remaining

- ALooper is split into Build 701 so its epoll/eventfd, wake, callback, refcount and per-thread behavior can be tested independently.
- Zip64 and compressed assets larger than the 128 MiB getBuffer cap are not supported by the current buffer materialization path.
- The manager is not wired into ART/JNI yet. AAsset_openFileDescriptor64 also depends on the guest-FD table being initialized. No official Clash Royale ELF has been loaded and no APK has been executed.
- ANativeWindow, Android bitmap, EGL/GLES, full Bionic/ART/Framework, Binder, audio/input and physical R36S testing remain pending. Launch stays blocked.
