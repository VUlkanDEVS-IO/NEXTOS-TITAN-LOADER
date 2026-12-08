# Dark Loader — Build 722

Extract the ZIP at the SD card root and open EmulationStation → Ports → Dark Loader. Place APK, XAPK, APKM or APKS files in \`roms/ports/darkloader/apk/\`.

The library reads the app label from AndroidManifest.xml/resources.arsc and extracts density-specific PNG launcher icons when available. PNG icons are decoded locally; APKs that only contain adaptive XML or WebP icon variants use the generated fallback tile, while their real app label is still displayed.

Controls: A opens details. B is a safe secondary select/back control and does not exit from the library. Start and Select both open the theme screen. Generic SDL joystick button numbers can be changed in \`controls.cfg\`.

TITAN CORE NOT INTEGRATED: the library extracts packages but does not yet run official Android APKs. Launch remains fail-closed until the Android runtime is completed and validated.
