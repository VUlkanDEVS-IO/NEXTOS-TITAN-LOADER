# Build 707 — sandbox filesystem: openat family

**Target:** NEXTOS Titan Loader / R36S (RK3326), Android ARM32 guest ABI  
**Scope:** first checkpoint of the extended sandbox filesystem roadmap

## Implemented

- Added guest AAPCS exports for `openat` and `openat64`.
- Reused the existing `__openat_2` fortify export from Build 702; it already delegates to `titan_guest_fs_openat_guest`, so no duplicate symbol was added.
- Reused the existing `guest_openat_impl` and `resolve_parent_at` path resolver rather than opening host paths directly.
- Relative paths may use a Titan virtual guest directory descriptor. Host directory descriptors are never accepted as guest handles.
- Absolute guest paths resolve from the guest root, independent of the supplied directory descriptor, matching the expected `openat` path rule.
- Parent traversal remains rejected. Path components are traversed with `O_NOFOLLOW`; the final open also forces `O_NOFOLLOW`.
- Variadic wrappers read `mode_t` only when `O_CREAT` is present. The fortified no-mode entrypoint rejects `O_CREAT` rather than reading a missing variadic argument.
- The provider table grows from 602 to 604 unique guest-PCS exports.

## Tests added

- Create a file relative to a virtual guest directory descriptor and read it back.
- Exercise both `openat` and `openat64`.
- Exercise the existing fortified `__openat_2` provider against a relative path and virtual guest dirfd.
- Reject `..` traversal with `EACCES`.
- Reject an invalid guest directory descriptor with `EBADF`.
- Confirm an absolute guest path remains confined to the sandbox even when the supplied dirfd is invalid.
- Run the filesystem suite in the host job and as ARMHF under QEMU in CI.

## JASH PortFramework integration

The package adds the supplied JASH PortFramework v0.5 DarkLauncher backend adapter under
`JASH_PortFramework/engines/darklauncher/engine.sh`. It launches the existing SDL2 menu,
sets the ARMHF library path, performs a read-only diagnostic, and leaves input handling to
SDL GameController. The adapter is packaging/launcher integration only; it does not provide
ART or make an APK executable.

The original loader binary's license is not stated in the supplied framework notes. Keep
redistribution private until its author confirms the license and permission.

## Not completed by this build

- `chdir`, `getcwd`, `fdopendir`, `pathconf`, `realpath`, `remove`, `fchown`,
  `statvfs`, timestamp APIs and the remaining filesystem imports.
- Android init/property service, Binder/service manager, ART/Zygote, Java class loading and
  real JNI application lifecycle.
- Working R36S Mali EGL/GLES surface, Android native window/bitmap lifecycle, audio, touch,
  networking and an actual official-game launch.
- Physical R36S validation.

## Acceptance boundary

A passing host/ARMHF/QEMU CI run proves the tested wrappers and fixtures only. It does not
prove that all official APK imports resolve, that Android starts, or that Clash Royale runs
on the handheld. The launch button must remain blocked until the real Android guest and
hardware acceptance gates are met.
