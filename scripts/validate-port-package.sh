#!/bin/sh
# Validate the assembled R36S SD-card package without touching a real device.
set -eu
ROOT="${1:-dist/darklauncher}"
PORTS_ROOT="$(dirname "$ROOT")/roms/ports"
[ -d "$ROOT" ] || { echo "package directory missing: $ROOT" >&2; exit 1; }
for f in darklauncher titan-android-host-probe DARKLAUNCHER.sh install-game.sh README.md LEIA-ME-ANTES.txt games.json runtime.json controls.json ARM32-LINKER-PLAN.md BUILD-709-RECURSIVE-ELF-DEPENDENCIES.md build709-clash-royale-160402017-dependencies.json inventory-arm32-elf.py resolve-elf-dependencies.py titan_elf32_linker.h titan_elf32_linker.c titan_elf32_linker_test.c; do
  [ -s "$ROOT/$f" ] || { echo "missing package file: $f" >&2; exit 1; }
done
for f in DARKLAUNCHER.sh install-game.sh; do
  sh -n "$ROOT/$f"
done
[ -d "$PORTS_ROOT" ] || { echo "ports test folder missing: $PORTS_ROOT" >&2; exit 1; }
[ -s "$PORTS_ROOT/NEXTOS TITAN - Diagnostico.sh" ] || { echo "R36S diagnostic port script missing" >&2; exit 1; }
for f in diagnose-r36s.sh titan-android-host-probe titan-graphics-probe titan-art-image-probe titan-binder-probe; do
  [ -s "$PORTS_ROOT/$f" ] || { echo "missing field-test file: $f" >&2; exit 1; }
done
sh -n "$PORTS_ROOT/NEXTOS TITAN - Diagnostico.sh"
sh -n "$PORTS_ROOT/diagnose-r36s.sh"
python3 "$ROOT/inventory-arm32-elf.py" --self-test
python3 "$ROOT/resolve-elf-dependencies.py" --self-test
python3 - "$ROOT/build709-clash-royale-160402017-dependencies.json" <<'PY'
import json, pathlib, sys
with pathlib.Path(sys.argv[1]).open(encoding="utf-8") as stream:
    report = json.load(stream)
summary = report.get("summary", {})
if summary.get("native_modules") != 14 or summary.get("dependency_cycles") != 0:
    raise SystemExit("Build 709 audit summary does not match expected native-module graph")
if summary.get("safe_load_order_entries") != 0:
    raise SystemExit("Build 709 blocked audit must not publish a safe load order")
PY
[ -s "$ROOT/titan_elf32_linker.c" ] && [ -s "$ROOT/titan_elf32_linker.h" ]
readelf -h "$ROOT/darklauncher" | grep -q 'Class:.*ELF32'
readelf -h "$ROOT/darklauncher" | grep -q 'Machine:.*ARM'
readelf -A "$ROOT/darklauncher" | grep -q 'Tag_ABI_VFP_args: VFP registers'
python3 - "$ROOT" <<'PY'
import json, pathlib, sys
root = pathlib.Path(sys.argv[1])
for name in ("games.json", "runtime.json", "controls.json"):
    with (root / name).open(encoding="utf-8") as stream:
        json.load(stream)
readme = (root / "LEIA-ME-ANTES.txt").read_text(encoding="utf-8").lower()
if "android runtime is not included" not in readme and not ("nao inclui" in readme and "runtime android" in readme):
    raise SystemExit("package must disclose that Android runtime is not included")
PY
# Exercise the SD-card staging path with a disposable APK-shaped ZIP fixture.
tmp="$(mktemp -d)"
trap 'rm -rf "$tmp"' EXIT HUP INT TERM
cp "$ROOT/install-game.sh" "$tmp/install-game.sh"
mkdir -p "$tmp/imports" "$tmp/installed" "$tmp/apk-fixture"
printf 'fixture-only manifest placeholder\n' > "$tmp/apk-fixture/AndroidManifest.xml"
(cd "$tmp/apk-fixture" && zip -q "$tmp/imports/clash-royale-fixture.apk" AndroidManifest.xml)
(cd "$tmp" && sh ./install-game.sh clash-royale > install.log)
grep -q 'PREPARADO_NO_CARTAO' "$tmp/install.log"
[ -s "$tmp/installed/clash-royale/.darklauncher-ready" ]
grep -qi 'not Android installation' "$tmp/installed/clash-royale/STATUS.txt"
# Exercise XAPK: the installer must validate and stage nested APK splits.
mkdir -p "$tmp/xapk-fixture"
printf 'fixture-only manifest placeholder\n' > "$tmp/xapk-fixture/AndroidManifest.xml"
(cd "$tmp/xapk-fixture" && zip -q "$tmp/xapk-fixture/base.apk" AndroidManifest.xml)
(cd "$tmp/xapk-fixture" && zip -q "$tmp/imports/brawl-stars-fixture.xapk" base.apk)
(cd "$tmp" && sh ./install-game.sh brawl-stars > brawl-xapk.log)
grep -q 'PREPARADO_NO_CARTAO' "$tmp/brawl-xapk.log"
[ -s "$tmp/installed/brawl-stars/.darklauncher-ready" ]
[ -s "$tmp/installed/brawl-stars/base.apk" ]
grep -qi 'not Android installation' "$tmp/installed/brawl-stars/STATUS.txt"
# Exercise APKM independently using the same split-package shape.
mkdir -p "$tmp/apkm-case/imports" "$tmp/apkm-case/installed" "$tmp/apkm-case/payload"
cp "$ROOT/install-game.sh" "$tmp/apkm-case/install-game.sh"
printf 'fixture-only manifest placeholder\n' > "$tmp/apkm-case/payload/AndroidManifest.xml"
(cd "$tmp/apkm-case/payload" && zip -q "$tmp/apkm-case/payload/base.apk" AndroidManifest.xml)
(cd "$tmp/apkm-case/payload" && zip -q "$tmp/apkm-case/imports/clash-royale-fixture.apkm" base.apk)
(cd "$tmp/apkm-case" && sh ./install-game.sh clash-royale > apkm.log)
grep -q 'PREPARADO_NO_CARTAO' "$tmp/apkm-case/apkm.log"
[ -s "$tmp/apkm-case/installed/clash-royale/.darklauncher-ready" ]
[ -s "$tmp/apkm-case/installed/clash-royale/base.apk" ]
grep -qi 'not Android installation' "$tmp/apkm-case/installed/clash-royale/STATUS.txt"
if (cd "$tmp" && sh ./install-game.sh unknown-game >/dev/null 2>&1); then
  echo "installer accepted an unknown game id" >&2
  exit 1
fi
ARCHIVE="${2:-}"
if [ -n "$ARCHIVE" ]; then
  [ -s "$ARCHIVE" ] || { echo "package ZIP missing: $ARCHIVE" >&2; exit 1; }
  unzip -tq "$ARCHIVE" >/dev/null
  listing="$(unzip -Z1 "$ARCHIVE")"
  for f in darklauncher/darklauncher darklauncher/DARKLAUNCHER.sh darklauncher/install-game.sh darklauncher/ARM32-LINKER-PLAN.md darklauncher/BUILD-709-RECURSIVE-ELF-DEPENDENCIES.md darklauncher/build709-clash-royale-160402017-dependencies.json darklauncher/resolve-elf-dependencies.py darklauncher/titan_elf32_linker.c darklauncher/titan_elf32_linker.h darklauncher/LEIA-ME-ANTES.txt "roms/ports/NEXTOS TITAN - Diagnostico.sh" roms/ports/diagnose-r36s.sh roms/ports/titan-android-host-probe roms/ports/titan-graphics-probe roms/ports/titan-art-image-probe roms/ports/titan-binder-probe; do
    printf '%s\n' "$listing" | grep -Fxq "$f" || { echo "ZIP entry missing: $f" >&2; exit 1; }
  done
  mkdir -p "$tmp/archive"
  unzip -oq "$ARCHIVE" -d "$tmp/archive"
  [ -s "$tmp/archive/darklauncher/darklauncher" ]
  [ -s "$tmp/archive/darklauncher/ARM32-LINKER-PLAN.md" ]
  [ -s "$tmp/archive/roms/ports/NEXTOS TITAN - Diagnostico.sh" ]
fi
echo "R36S package validation: PASS (ARMHF launcher, scripts, SD staging, ZIP integrity and required entries)"
