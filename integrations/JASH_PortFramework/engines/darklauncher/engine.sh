# Engine backend: DarkLauncher (NextOS Titan Loader menu with importer and settings). By darkzzz.
# STATUS: a launcher/menu, NOT a game runtime. Game launch is disabled inside the program (no Android
# runtime exists on the R36S). The importer only unzips a user-supplied file into installed/.
# 32-bit ARM (armhf). Not tested on a handheld. Licence: not stated by the author.
ENGINE_PORT_32BIT=Y
ENGINE_NO_NXEXTRACT=1
REQUIRED_FILES=(darklauncher install-game.sh games.json runtime.json controls.json)
LOADER_BIN="$GAMEDIR/darklauncher"
DARK_BLOCKED=""

engine_prepare() {
    mkdir -p "$GAMEDIR/imports" "$GAMEDIR/installed" "$GAMEDIR/screenshots" "$GAMEDIR/logs"
    chmod +x "$LOADER_BIN" "$GAMEDIR/install-game.sh" "$GAMEDIR/diagnose-r36s.sh" 2>/dev/null
    sh "$GAMEDIR/diagnose-r36s.sh" "$GAMEDIR/logs/diagnostic.txt" >/dev/null 2>&1 || true
    if ! ls /lib/ld-linux-armhf.so.3 /lib/arm-linux-gnueabihf/ld-linux-armhf.so.3 \
            /usr/lib/arm-linux-gnueabihf/ld-linux-armhf.so.3 >/dev/null 2>&1; then
        echo "ERROR: no 32-bit ARM (armhf) runtime on this firmware, so DarkLauncher cannot start."
        type pm_message >/dev/null 2>&1 && pm_message "No 32-bit libraries here; DarkLauncher cannot run on this firmware."
        DARK_BLOCKED=1; sleep 6
        return 1
    fi
    command -v unzip >/dev/null 2>&1 || echo "WARNING: unzip not found; the Import screen will report it as incompatible."
    return 0
}

engine_run() {
    [ -n "$DARK_BLOCKED" ] && return 2
    export LD_LIBRARY_PATH="/lib32:/usr/lib32:/usr/lib/arm-linux-gnueabihf:/lib/arm-linux-gnueabihf:${controlfolder:+$controlfolder/libs.armhf:}$LD_LIBRARY_PATH"
    cd "$GAMEDIR" || return 1   # the program uses ./imports ./installed ./screenshots relative to here
    if ldd "$LOADER_BIN" 2>&1 | grep -q "not found"; then
        echo "ERROR: missing 32-bit libraries:"; ldd "$LOADER_BIN" 2>&1 | grep "not found"
        type pm_message >/dev/null 2>&1 && pm_message "Missing 32-bit libSDL2. See log.txt."
        sleep 8; return 3
    fi
    # Input comes from SDL GameController inside the program; gptokeyb is not used.
    "$LOADER_BIN"
}

engine_cleanup() { :; }
