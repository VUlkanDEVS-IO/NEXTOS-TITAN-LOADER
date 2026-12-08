# Build 722 — APK identity, icons and R36S controller fixes

- Reads the application label from AndroidManifest.xml, resolving string references in resources.arsc.
- Extracts and displays density-specific PNG launcher icons without SDL_image; zlib is statically linked into the ARMHF binary.
- XAPK/APKM/APKS extraction now copies a base APK to extracted/<slug>/base.apk for metadata inspection.
- Supports generic SDL joystick input with editable raw button indexes in controls.cfg.
- Start and Select both open the theme screen. B is treated as a safe secondary select on the library and never exits the app.
- APKs containing only WebP or adaptive XML icons show a fallback tile. Their real labels remain readable.
- App launch is still disabled until a complete Titan runtime is integrated.
