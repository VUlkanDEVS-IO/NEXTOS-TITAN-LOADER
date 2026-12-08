#!/bin/sh
set -eu
ROOT="dist/roms/ports/darkloader"
ARCHIVE=""
if [ "$#" -ge 1 ]; then ROOT="$1"; fi
if [ "$#" -ge 2 ]; then ARCHIVE="$2"; fi
PORTS="$(dirname "$ROOT")"
[ -d "$ROOT" ] || { echo "Dark Loader folder missing: $ROOT" >&2; exit 1; }
for f in darkloader DARKLOADER.sh manage-apk.sh runtime_adapter.c README.txt theme.cfg; do
    [ -s "$ROOT/$f" ] || { echo "missing Dark Loader file: $f" >&2; exit 1; }
done
for d in apk extracted runtime logs; do [ -d "$ROOT/$d" ] || { echo "missing folder: $d" >&2; exit 1; }; done
sh -n "$ROOT/DARKLOADER.sh"
sh -n "$ROOT/manage-apk.sh"
sh -n "$PORTS/Dark Loader.sh"
readelf -h "$ROOT/darkloader" | grep -q 'Class:.*ELF32'
readelf -h "$ROOT/darkloader" | grep -q 'Machine:.*ARM'
readelf -A "$ROOT/darkloader" | grep -q 'Tag_ABI_VFP_args: VFP registers'
grep -Eqi "TITAN CORE NOT INTEGRATED|n.cleo Titan ainda n.o est. integrado" "$ROOT/README.txt"
TMP="$(mktemp -d)"
trap 'rm -rf "$TMP"' EXIT HUP INT TERM
cp "$ROOT/manage-apk.sh" "$TMP/manage-apk.sh"
mkdir -p "$TMP/apk" "$TMP/extracted" "$TMP/logs" "$TMP/payload"
printf 'fixture manifest placeholder\n' > "$TMP/payload/AndroidManifest.xml"
(cd "$TMP/payload" && zip -q "$TMP/apk/sample-game.apk" AndroidManifest.xml)
(cd "$TMP" && sh ./manage-apk.sh extract sample-game.apk >/dev/null)
[ -f "$TMP/extracted/sample-game-apk/.darkloader-extracted" ]
[ -f "$TMP/extracted/sample-game-apk/base.apk" ]
(cd "$TMP" && sh ./manage-apk.sh delete-extracted sample-game.apk >/dev/null)
[ ! -e "$TMP/extracted/sample-game-apk" ]
(cd "$TMP/payload" && zip -q "$TMP/apk/Clash Royale.apk" AndroidManifest.xml)
(cd "$TMP" && sh ./manage-apk.sh extract "Clash Royale.apk" >/dev/null)
[ -f "$TMP/extracted/clash-royale-apk/.darkloader-extracted" ]
mkdir -p "$TMP/nested"
(cd "$TMP/payload" && zip -q "$TMP/nested/base.apk" AndroidManifest.xml)
(cd "$TMP/nested" && zip -q "$TMP/apk/sample-pack.xapk" base.apk)
(cd "$TMP" && sh ./manage-apk.sh extract sample-pack.xapk >/dev/null)
[ -f "$TMP/extracted/sample-pack-xapk/.darkloader-extracted" ]
[ -f "$TMP/extracted/sample-pack-xapk/contents/base.apk" ]
(cd "$TMP" && sh ./manage-apk.sh delete-both sample-pack.xapk >/dev/null)
[ ! -e "$TMP/apk/sample-pack.xapk" ] && [ ! -e "$TMP/extracted/sample-pack-xapk" ]
if [ -n "$ARCHIVE" ]; then
    [ -s "$ARCHIVE" ] || { echo "ZIP missing: $ARCHIVE" >&2; exit 1; }
    unzip -tq "$ARCHIVE" >/dev/null
    listing="$(unzip -Z1 "$ARCHIVE")"
    for item in "roms/ports/Dark Loader.sh" "roms/ports/darkloader/darkloader" "roms/ports/darkloader/DARKLOADER.sh" "roms/ports/darkloader/manage-apk.sh" "roms/ports/darkloader/apk/README.txt" "roms/ports/darkloader/extracted/README.txt" "roms/ports/darkloader/runtime/README.txt"; do
        printf '%s\n' "$listing" | grep -Fxq "$item" || { echo "ZIP entry missing: $item" >&2; exit 1; }
    done
    if printf '%s\n' "$listing" | grep -Eqi 'diagnos|titan-.*-probe|roms/ports/.*Diagnostico'; then
        echo "Diagnostics must not ship inside Dark Loader" >&2
        exit 1
    fi
fi
echo "DARK LOADER package validation: PASS"
