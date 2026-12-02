# JASH PortFramework v0.5 adapter

This directory preserves the DarkLauncher backend adapter supplied in
`JASH_PortFramework_v0.5/engines/darklauncher`.

## Use

Copy `engines/darklauncher/engine.sh` into the matching engine directory of JASH
PortFramework v0.5. The generated port directory must contain the DarkLauncher executable,
`install-game.sh`, `games.json`, `runtime.json`, `controls.json` and its diagnostic script.

This adapter launches the SDL2 Titan menu only. Importing an APK/XAPK/APKM extracts files;
it does not install Android packages. Game launch remains disabled until a real ART/Bionic/
Android Framework and graphics runtime are available and validated.

## Redistribution

The supplied framework notes do not state a license for the DarkLauncher loader binary.
This integration is retained in the connected private repository. Obtain permission and
confirm the applicable license before publishing or redistributing it publicly.
