# Build 721 — Dark Loader graphical interface

The Dark Loader SDL2 application library is redesigned for the R36S 640x480 screen.

- two-column app cards with generated app icons, package type and file size;
- extracted/pending status labels;
- quick-action panel and detailed app page;
- delete confirmation with three choices: source APK, extracted files, or both;
- persistent Magma, Ocean and Forest themes;
- D-pad navigation, A/B, X/Y and Start mappings;
- no runtime dependency on SDL_ttf, SDL_image, network access or downloaded assets.

The app scans multiple APK, XAPK, APKM and APKS files in the port's \`apk/\` directory. Extraction and deletion are delegated to the existing package manager. Launch remains fail-closed while the Titan runtime is not integrated; extraction does not mean the Android app can run.
