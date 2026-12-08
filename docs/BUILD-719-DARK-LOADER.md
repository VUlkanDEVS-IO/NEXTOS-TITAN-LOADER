# Build 719 — Dark Loader and minimal Titan boundary

The target layout is one ArkOS port entry, \`roms/ports/Dark Loader.sh\`, with app data under \`roms/ports/darkloader/\`:

- \`apk/\`: user-supplied APK, XAPK, APKM and APKS files, multiple apps supported;
- \`extracted/\`: validated package contents and one extraction marker per app;
- \`runtime/\`: reserved for Titan only, never a complete Android firmware image;
- \`logs/\`: last manager action and future runtime logs.

The SDL2 UI includes a scrollable library, extracted/not-extracted status, details, extraction, a delete confirmation with original/extracted/both choices, and Magma/Ocean themes. D-pad, A/B, X/Y and Start are mapped.

The runtime adapter looks for \`runtime/titan-launch\` and \`runtime/TITAN_RUNTIME_READY\`. It only passes an extracted app directory to that entry point when both exist. Until then, Launch fails closed. Extraction is not Android installation or game execution.

This build does not bundle LineageOS, SystemUI, Android Settings, Android home, a boot image or a complete Android image. The minimal Titan target is a coherent subset of one matching Android platform: Bionic/linker, ART/boot class path, only required framework/native APIs and services, Binder and matching graphics/audio/input/network bridges. A random collection of .so files is not enough.

CI tests the ARMHF UI binary, shell syntax, APK/XAPK extraction fixtures, deletion and one-ZIP ArkOS layout. CI does not prove ART boot or Clash Royale execution. Official APKs are not modified or bundled.
