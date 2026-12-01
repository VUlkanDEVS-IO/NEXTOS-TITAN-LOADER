# Build 701 — Android ALooper and guest FD bridge

Date: 2026-12-01  
CI ARMHF/QEMU provider tests: passed in [Actions run 46766192762](https://github.com/VUlkanDEVS-IO/NEXTOS-TITAN-LOADER/actions/runs/46766192762). Package assembly with the expanded source bundle is running in [Actions run 46766263721](https://github.com/VUlkanDEVS-IO/NEXTOS-TITAN-LOADER/actions/runs/46766263721).

## Added exports

The Titan table grows from 436 to 444 unique exports with eight imported NDK APIs:

- `ALooper_prepare`, `ALooper_forThread`
- `ALooper_acquire`, `ALooper_release`
- `ALooper_addFd`, `ALooper_removeFd`
- `ALooper_pollOnce`, `ALooper_wake`

## Implementation

New files:
- `source/TitanRuntime/include/titan_guest_looper.h`
- `source/TitanRuntime/src/titan_guest_looper.c`
- `source/TitanRuntime/src/titan_guest_looper_test.c`

Each thread gets its own looper backed by epoll and eventfd. The implementation supports non-callback identifiers, guest-PCS callbacks, poll timeout/wake/callback/error return codes, descriptor registration/removal, refcounted acquire/release, and cross-thread wake.

The looper does not pass virtual guest descriptors directly to epoll. It obtains a duplicate host descriptor through the guest-FD bridge, stores both identities, and returns the guest FD to NDK callbacks and poll outputs.

The same bridge was added to the sandbox filesystem:
- `titan_guest_fs_adopt_host_fd` transfers a host FD into the bounded virtual guest-FD table.
- `titan_guest_fs_duplicate_host_fd` safely duplicates a guest FD's host descriptor.

Build 700's `AAsset_openFileDescriptor64` now returns a virtual guest FD through this table instead of leaking a host FD. The filesystem must be initialized first.

## Validation

- Host ALooper tests passed for prepare/forThread, fd registration, invalid arguments, callback dispatch, timeout, remove and cross-thread wake/refcount.
- ARMHF cross-compilation and QEMU tests passed with the guest FD bridge.
- Platform table test passed with exactly 444 unique exports.
- The synthetic APK asset test now verifies that AAsset file descriptors are returned as virtual guest FDs.
- Screenshot generation and package validation are completing in the follow-up workflow run.

## Limits

- The looper implements the imported `ALooper_pollOnce` API; `ALooper_pollAll` is not part of the current import set and is not exported.
- Per-thread ownership is explicit. The JNI/ART runtime still needs to prepare the correct looper on the actual guest thread.
- AssetManager jobject creation/binding remains pending JNI integration.
- No official game ELF has been loaded or executed. ANativeWindow, Android bitmap, EGL/GLES, C++ ABI, ART/Framework, Binder, audio/input and physical R36S validation remain pending. Launch stays blocked.
