# Build 719.1 — ARMHF compiler warning fixes

The first Build 719 cross-compile stopped in the new SDL2 library UI because three warnings are fatal under `-Werror`:

- separate the list-scroll bounds checks to remove misleading indentation;
- separate controller cleanup from the remaining shutdown calls;
- cap the runtime message copy to the notice buffer size.

No runtime behavior was relaxed and `-Werror` remains enabled. The next CI run must prove the compiler gate, screenshot rendering, package assembly, APK/XAPK fixture handling, delete actions and final ZIP layout.

This is still the Dark Loader app library manager. It does not include a full Android image and does not yet provide the Titan ART/Bionic runtime or launch Clash Royale.
