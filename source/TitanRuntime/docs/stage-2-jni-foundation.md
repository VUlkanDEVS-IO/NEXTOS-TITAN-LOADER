# Stage 2 — JNI ABI foundation

This stage adds a deliberately small JNI 1.6 ABI foundation derived from the
actual ARM32 beta3 binaries. It is not ART, Dalvik, a Java class loader, or a
complete Android runtime.

## Reverse-engineered calls covered

The beta3 native libraries were inspected on the original APK:

- `libg.so`'s `JNI_OnLoad` calls `JavaVM.GetEnv` and requests JNI 1.6.
- `libfmod.so`'s `JNI_OnLoad` calls `JavaVM.GetEnv`, resolves
  `org/fmod/AudioDevice`, `org/fmod/MediaCodec`, and `org/fmod/FMOD` with
  `JNIEnv.FindClass`, and retains those classes using `NewGlobalRef`.
- `libfmod.so`'s `MediaCodec.fmodReadAt` path calls
  `GetByteArrayElements` and `ReleaseByteArrayElements`.

The implementation provides those exact table slots, plus the corresponding
version, reference, and byte-array operations needed for a deterministic test.
It provides opaque class handles for the three FMOD class names and the Titan
`GameApp` class.

## Files added

- `include/titan_jni_runtime.h` — ARM32 JNI interface table slot definitions
  and public API.
- `src/titan_jni_runtime.c` — partial `JavaVM` / `JNIEnv` tables, small opaque
  object handles and byte-array storage.
- `src/titan_jni_runtime_test.c` — host-side ABI self-test.
- The main executable initializes this partial table and exposes
  `--jni-selftest`.

## Test

The CI first compiles and runs `titan_jni_runtime_test.c` on the host. It then
cross-compiles the same implementation for ARMHF. ARM32 static assertions
check the byte offsets observed in the disassembly:

| Interface function | Slot | Byte offset |
|---|---:|---:|
| `JNIEnv.FindClass` | 6 | `0x18` |
| `JNIEnv.NewGlobalRef` | 21 | `0x54` |
| `JNIEnv.GetByteArrayElements` | 184 | `0x2e0` |
| `JNIEnv.ReleaseByteArrayElements` | 192 | `0x300` |
| `JavaVM.GetEnv` | 6 | `0x18` |

The `--jni-selftest` executable mode exercises `GetEnv`, `FindClass`,
`NewGlobalRef`, `GetArrayLength`, `GetByteArrayElements`, and
`ReleaseByteArrayElements` without loading the proprietary libraries.

## Not implemented yet

The JNI table is partial. It does not implement Java strings, class-loader
lookup beyond the explicit class handles, method/field IDs, method calls,
exceptions, monitors, native registration, weak references, arbitrary objects,
or callback dispatch. `AttachCurrentThread` currently returns the process
environment and is not a thread-local ART implementation.

This foundation must not be described as a working JVM or ART. It is a
testable ABI shim for the specific slots identified so far. Unknown slots
remain null, and unsupported class names fail closed.

## Remaining work

1. Expand JNI only from observed call sites, including Java strings, asset
   manager objects and any callbacks reached by the lifecycle.
2. Implement the host POSIX/Bionic import bridge required by `liboffline.so`.
3. Bring up a real EGL/GLES2 context on the R36S and provide the 65 GLES imports
   used by `libg.so`; validate the actual GPU driver before enabling it.
4. Connect FMOD to a real audio output backend and test the MediaCodec bridge.
5. Recover the exact Java-side call sequence and arguments for the Titan
   `GameApp` lifecycle before invoking `init`, `createGameMain`, `start`,
   `update`, `stop`, or `deinit`.
6. Enable native constructors and `JNI_OnLoad` only after all dependencies
   and object contracts pass tests on the target.

Passing this stage's ABI self-test does not prove that the game libraries load,
that rendering/audio work, or that gameplay is possible on the R36S.

[executed on device: SnyX-PC (cde0589c-0418-41c7-a0c5-371e66fb4eb6)]