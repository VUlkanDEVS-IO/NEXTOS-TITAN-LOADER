# Build 713 — guest TPIDR call gate

**Target:** ARMv7 / ARMHF, host GLIBC process with a software-owned Android guest TP image  
**Status:** host + ARMHF/QEMU CI passed in GitHub Actions run 47019176155; DarkLauncher package validation passed  
**Scope:** bounded synchronous guest entry and guest-to-host callback transition

## Implemented in this checkpoint

- Add an ARM assembly guest-entry gate that saves the current host TPIDRURO, installs a supplied guest TP, calls one guest function, and restores the host TP before returning to C.
- Add a guest-to-host callback gate that temporarily restores the host TP for a host provider call, then reinstates the guest TP.
- Switch TPIDRURO through Linux ARM EABI private syscall __ARM_NR_set_tls (0x0f0005); user mode must not attempt MCR to the read-only TPIDRURO register. Block blockable host signals during the synchronous guest call so a host signal handler cannot run while the guest TP is installed.
- Add an ARMHF/QEMU test that verifies the guest function observes its supplied TP, a host callback sees the original host TP and host thread-local value, and control returns with the guest TP restored before the outer gate restores the host TP.
- Non-ARM builds expose an explicit ENOTSUP result rather than pretending to switch a hardware thread pointer.

## Hard limits

- This is a call-gate prototype, not a complete Android thread runtime. It is not yet wired around every imported host provider or every JNI/native callback.
- The synchronous guest call must not allow arbitrary host C code to execute with guest TPIDR active. All host callbacks must use the host-call gate.
- Blockable signals are masked during the guest call. This is safe for a short synchronous test/entry point, not a final asynchronous game loop or a signal-rich runtime.
- It does not create or initialize a verified API-29 bionic_tcb, bionic_tls, or pthread_internal_t; the caller must supply a valid guest TP image.
- No physical R36S TPIDR test is claimed. QEMU validates the ARM instruction path only.
- TLSDESC is not the default ARM32/API-29 access model; traditional GD/LD plus IE/LE are the priority. Optional TLSDESC support remains separate.

## Next

Integrate the gate into a controlled guest-call dispatcher, add host-provider wrappers for the imported symbol set, and replace signal masking with a guest-aware signal trampoline before long-running guest execution.

## CI result

Host tests, ARM32 linker/TLS tests, JNI tests, ARMHF cross-compilation, the TPIDRURO set_tls syscall gate test under QEMU, screenshots and DarkLauncher package validation all passed in run 47019176155. Artifact `darklauncher-r36s-armhf` is 273,519 bytes (SHA-256 `747d78818f4c897a766ef93dbe1c8ca22811b831c754cf518915975a0dbb6119`). This validates the synchronous QEMU gate only, not the full APK runtime or physical R36S.
