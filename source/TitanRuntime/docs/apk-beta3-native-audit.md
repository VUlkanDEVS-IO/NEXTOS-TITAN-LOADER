# Royale Offline beta3 — native APK audit

This report was generated from the local `royaleoffline-beta3.apk` without adding the APK or its proprietary libraries to this repository.

## Package layout found

The APK contains five `.so`-named entries under `lib/armeabi-v7a/`. Only three are ELF shared objects:

| Entry | Size | Actual content |
|---|---:|---|
| `libfmod.so` | 1,211,664 bytes | ELF32, little-endian, ARM |
| `libg.so` | 5,877,336 bytes | ELF32, little-endian, ARM |
| `liboffline.so` | 15,700,304 bytes | ELF32, little-endian, ARM |
| `libnatesworks.so` | 51,441 bytes | JavaScript text, not ELF |
| `liboffline.config.so` | 80 bytes | JSON text, not ELF |

The extension is not a reliable content-type check. The loader must only receive files whose ELF header, class, endianness and machine type have been validated.

## ELF dependencies and undefined dynamic symbols

| ELF | `DT_NEEDED` | Undefined dynamic symbols |
|---|---|---:|
| `libfmod.so` | `liblog.so, libstdc++.so, libm.so, libc.so, libdl.so` | 109 |
| `libg.so` | `libfmod.so, liblog.so, libGLESv2.so, libandroid.so, libc.so, libm.so, libstdc++.so, libdl.so` | 323 |
| `liboffline.so` | `libm.so, liblog.so, libdl.so, libc.so` | 292 |

The counts are per-library symbol-table entries, not a count of unique functions across the APK.

Important dependency groups observed:

- `libg.so`: Android AssetManager functions (`AAssetManager_fromJava`, `AAssetManager_open`, `AAsset_read`, etc.), Android logging/property APIs, **65 GLESv2 imports**, and FMOD C++ APIs.
- `liboffline.so`: extensive Bionic/POSIX and pthread surface, including rwlocks, condition variables, sockets, epoll/eventfd, inotify, memory mapping and process functions.
- `libfmod.so`: pthread, libc/libm/libdl and Android logging, plus its own JNI callbacks.

The JNI function-table calls are indirect through `JNIEnv`; they do not appear as ordinary undefined ELF imports. A symbol-import table alone therefore cannot specify the required JNI function slots.

## Java native method ABI

The APK's `classes.dex` declares **62 static native Java methods**. The binary exports match these methods:

- `libg.so`: 60 `Java_...` exports plus `JNI_OnLoad`.
- `libfmod.so`: 2 `Java_...` exports plus `JNI_OnLoad`.
- `liboffline.so`: no direct `Java_...` exports.

The declarations are recorded in `include/titan_native_methods.h`. A compile-only probe checks the key signatures in CI.

Confirmed lifecycle signatures:

- `GameApp.init(IIString): boolean`
- `GameApp.createGameMain(AssetManager, String, String, String, long, int, int, int, int): String`
- `GameApp.start(String): void`
- `GameApp.update(): boolean`
- `GameApp.stop(): void`
- `GameApp.deinit(): void`

Input method confirmed from DEX:

- `GameApp.setTouch(IIII): void` — static, four 32-bit integer arguments, no return value. The semantic meaning/order of those four integers is **not established by the descriptor** and must be recovered from the Java touch-event call site before mapping gamepad/touch input.

FMOD callback signatures:

- `MediaCodec.fmodGetSize(long): long`
- `MediaCodec.fmodReadAt(long, long, byte[], int, int): int`

## JNI_OnLoad disassembly findings

The actual ARM32 `JNI_OnLoad` routines were disassembled from the APK:

- `libg.so` `JNI_OnLoad` calls `JavaVM.GetEnv` and requests JNI 1.6.
- `libfmod.so` `JNI_OnLoad` calls `JavaVM.GetEnv`, resolves `org/fmod/AudioDevice`, `org/fmod/MediaCodec`, and `org/fmod/FMOD` using `JNIEnv.FindClass`, then retains those class handles with `NewGlobalRef`.
- The `MediaCodec.fmodReadAt` native path calls `GetByteArrayElements` and `ReleaseByteArrayElements`.

The corresponding ARM32 JNI table byte offsets are:

| Function | Slot | Byte offset |
|---|---:|---:|
| `JNIEnv.FindClass` | 6 | `0x18` |
| `JNIEnv.NewGlobalRef` | 21 | `0x54` |
| `JNIEnv.GetByteArrayElements` | 184 | `0x2e0` |
| `JNIEnv.ReleaseByteArrayElements` | 192 | `0x300` |
| `JavaVM.GetEnv` | 6 | `0x18` |

A partial ABI implementation and a host self-test now cover these slots, the version function, basic reference handling, and byte-array access. This is an ABI shim only; it is not a JVM/ART.

## What this audit does not prove

This report does not prove that any of these libraries load or execute on the R36S. The partial JNI implementation does not provide ART, a general Java class loader, Java strings, arbitrary Java objects, method/field IDs, method invocation, exceptions, or general Android callbacks. It does not provide the complete Android AssetManager contract, the host POSIX import bridge, EGL/GLES2, FMOD audio output, or the Titan application lifecycle.

## Next implementation gates

1. Expand JNI only from observed call sites, including Java strings, Android asset-manager objects and callbacks reached by the lifecycle.
2. Implement the ARM32 host POSIX/Bionic import bridge required by the ELF dependencies.
3. Bring up EGL/GLES2 and a real graphics context on the R36S before binding the 65 GLES imports.
4. Connect FMOD to a real audio output backend and validate the MediaCodec byte-array callbacks.
5. Recover the exact Java-side call sequence and arguments for the Titan lifecycle.
6. Only label the port playable after a real R36S launch reaches and renders the game, accepts gamepad input, and runs reliably through a repeatable test.

No APK binary or extracted third-party library is stored in this repository.

[executed on device: SnyX-PC (cde0589c-0418-41c7-a0c5-371e66fb4eb6)]