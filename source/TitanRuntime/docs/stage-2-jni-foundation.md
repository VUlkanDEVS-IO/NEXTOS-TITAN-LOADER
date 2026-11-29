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

The JNI table is partial. It does not implement ART-backed Java strings, class-loader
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

## JNI modified UTF-8 strings — first slice

The partial JNI table now implements `NewStringUTF`, `GetStringUTFLength`, `GetStringUTFChars`, and `ReleaseStringUTFChars` at the standard JNI slots 167–170. Strings use canonical UTF-16 code-unit storage. `NewStringUTF` validates and decodes modified UTF-8, including the two-byte encoding of U+0000 and surrogate code units, while `GetStringUTFLength` and `GetStringUTFChars` encode that same string back to modified UTF-8. `GetStringUTFChars` lazily caches the encoded representation and reports `isCopy = JNI_TRUE`; `GetStringChars` returns canonical UTF-16 storage and reports `isCopy = JNI_FALSE`.

The host and ARMHF/QEMU self-tests cover both conversion directions, embedded modified NUL, a supplementary character represented as a surrogate pair, byte/unit lengths, access, release, and malformed input rejection. This is not a full Java String implementation: ART heap integration, method calls, class loading, exceptions, and callbacks remain unimplemented. It also does not establish that the official Clash Royale library calls these exact string APIs; the current test validates the JNI table contract only.


## JNI UTF-16 strings — first slice

The JNI table now also implements `NewString`, `GetStringLength`, `GetStringChars`, and `ReleaseStringChars` at slots 163–166. The implementation copies exact UTF-16 code units into an opaque, reference-counted runtime object. It preserves embedded U+0000 and surrogate code units without normalization. Both string constructors share this canonical representation: `NewStringUTF` decodes modified UTF-8, and `GetStringUTFChars` encodes it back on demand. `GetStringChars` returns immutable object-owned UTF-16 storage and reports `isCopy = JNI_FALSE`.

The host and ARMHF/QEMU self-tests cover a string containing an embedded zero and a surrogate pair, exact length and round-trip code-unit equality, plus negative-length and null-input rejection. CI run 46298004088 passed. This does not create an ART `java.lang.String` or implement Java heap semantics. No official APK native library has yet been executed against this table. This does not create an ART `java.lang.String`, implement Java heap semantics, or provide conversion between UTF-16 and modified UTF-8. No official APK native library has yet been executed against this table.


## JNI local-reference frames — first slice

The JNI table now provides PushLocalFrame (slot 19), PopLocalFrame (slot 20), and EnsureLocalCapacity (slot 26), alongside tracked NewLocalRef and DeleteLocalRef. Local references are tracked per attached native thread in a bounded registry (512 entries, 32 nested frames). Popping a frame releases its tracked references; a non-null result is retained in the parent frame. Detaching a thread releases its remaining local references.

The self-test covers capacity validation, nested frames, automatic cleanup, result preservation across a pop, and rejection of popping the base frame. This is not ART: object handles are still opaque pointers, class handles are static descriptors, local/global handles are not distinct wrapper types, and there is no garbage collector or Java heap integration. Host and ARMHF/QEMU CI validation is pending.


## JNI object class checks — first slice

The JNI table now includes `GetObjectClass` (slot 31) and `IsInstanceOf` (slot 32) for the opaque object kinds currently represented by Titan: class descriptors, UTF-16 strings, and byte arrays. `FindClass` recognizes `java/lang/Class`, `java/lang/String`, `java/lang/Object`, and `[B`. The limited `IsInstanceOf` implementation handles exact supported types, the `Object` supertype, and JNI's null-reference rule. It is not a class loader or Java type system: inheritance beyond `Object`, arbitrary classes, interfaces, reflection, and ART objects remain unsupported. Host and ARMHF/QEMU validation is being added; device execution has not been tested.


## Sandboxed filesystem access() — first slice

The guest filesystem provider now exports `access(path, mode)`. It resolves the parent directory beneath the preconfigured sandbox root, rejects parent traversal and symlinked intermediate components using the existing `O_NOFOLLOW` policy, and calls `faccessat` relative to the validated parent descriptor. Only `F_OK`, `R_OK`, `W_OK`, and `X_OK` mode bits are accepted. Tests cover existing-file checks, missing-file `ENOENT`, parent traversal rejection, and a symlink escape attempt. Host and ARMHF/QEMU validation is pending for this change; this does not implement `stat/fstat`, directory iteration, or runtime initialization by the launcher.
