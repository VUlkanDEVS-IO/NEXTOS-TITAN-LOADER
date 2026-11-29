# Stage-1 executable bootstrap

The ARMHF executable `royale-offline-nextos` is a native loader bootstrap,
not a playable game binary.

It initializes the existing Android/Bionic compatibility table and the
partial JNI 1.6 ABI foundation, validates the three beta3 ELF32 ARM modules,
then applies relocations and resolves imports using the NextOS `so_util`
implementation. It intentionally does not run ELF constructors or
`JNI_OnLoad`.

The JNI foundation implements only the function-table slots verified in the
APK disassembly: `JavaVM.GetEnv`, `JNIEnv.GetVersion`, `FindClass`,
`NewGlobalRef`, basic local/global reference handling, `GetArrayLength`,
`GetByteArrayElements`, and `ReleaseByteArrayElements`. A separate host
self-test exercises those slots. This is not a complete JVM or ART.

The program exits with status 78 after a successful stage-1 load as well as
when a dependency is unresolved. This is deliberate: Java strings, method
and field IDs, arbitrary Android objects/callbacks, a full Android
AssetManager contract, the POSIX import bridge, EGL/GLES2 context, FMOD audio
output, and the `GameApp` lifecycle are not yet integrated. Calling native
constructors or `JNI_OnLoad` before those dependencies are ready would be
unsafe.

The two ARMHF support objects in `vendor/armhf-stage1-support.zip.b64` were
copied from the existing R36S project build directory and are decoded and
SHA-256-checked by CI. They contain:
- `so_util_armhf.o`: ELF32 ARM hard-float loader with unresolved-import count.
- `titan_android_compat.o`: baseline Android/Bionic, AssetManager, logging,
  property and legacy stdio compatibility shims.

They are compiled objects, not source. Do not enable constructors, call
`JNI_OnLoad`, or enter Titan's lifecycle until all imports and interfaces
have been implemented and tested on the target device.

[executed on device: SnyX-PC (cde0589c-0418-41c7-a0c5-371e66fb4eb6)]