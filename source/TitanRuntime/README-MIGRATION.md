# Legacy TitanRuntime migration note

This directory preserves the earlier experimental Titan native-loader and partial JNI ABI source tree for engineering reference.

## Important distinction

The archived prototype was investigated against a separate Royale Offline beta3 APK package. It is **not** a runtime for the official online Clash Royale or Brawl Stars applications. It is not ART, Dalvik, or a complete Android userspace. It does not launch gameplay.

The code is kept separate from the current SDL2 launcher and is not wired into its launch adapter.

## What was migrated

- Titan native loader, partial JNI 1.6 ABI implementation and host self-test.
- ARM32 ABI declarations/probes and module-order metadata.
- Native dependency audit, stage notes, and the so_util unresolved-import patch.
- Original placeholder and read-only device inspection scripts.
- Original ARMHF build workflow as an archived file under `source/.github/workflows/`; it is not an active workflow at that location.

## Deliberately excluded

- The original APK and extracted proprietary shared libraries.
- `vendor/armhf-stage1-support.zip.b64`: an opaque base64 archive of precompiled ARMHF object files, excluded by the original project's `.gitignore`. It was not copied into this repository.
- The unrelated GTA V Mobile workflow and its external Unity runtime checkout.

Because the precompiled support archive is excluded, the historical stage-1 workflow is preserved for reference but cannot produce the old standalone Titan bootstrap as-is. The current root workflow instead runs the JNI host self-test and compiles the archived Titan source files to ARMHF object files, while producing only the SDL2 launcher binary.

## Safety/status

ELF constructors and JNI_OnLoad remain disabled. Do not treat a successful compile or JNI self-test as proof of Android runtime compatibility or playable games on the R36S.
