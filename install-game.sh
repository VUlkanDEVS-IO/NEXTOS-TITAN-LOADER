#!/bin/sh
set -eu
ROOT="$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)"
cd "$ROOT"
ID="${1:-}"
case "$ID" in clash-royale|brawl-stars) ;; *) echo "Uso: $0 clash-royale|brawl-stars" >&2; exit 2;; esac
mkdir -p imports installed
case "$ID" in
  clash-royale) MATCH='clash|royale' ;;
  brawl-stars) MATCH='brawl|stars' ;;
esac
FILE=""
for f in imports/*; do
  [ -f "$f" ] || continue
  name="$(basename "$f" | tr '[:upper:]' '[:lower:]')"
  case "$name" in *.apk|*.xapk|*.apkm) ;; *) continue ;; esac
  echo "$name" | grep -Eq "$MATCH" || continue
  FILE="$f"; break
done
if [ -z "$FILE" ]; then echo "APK_AUSENTE"; exit 10; fi
if ! command -v unzip >/dev/null 2>&1; then echo "INCOMPATIVEL: unzip ausente"; exit 11; fi
DEST="installed/$ID"
if [ -f "$DEST/.darklauncher-ready" ]; then echo "JA_PREPARADO_NO_CARTAO"; exit 0; fi
TMP="$DEST.tmp"
rm -rf "$TMP"
mkdir -p "$TMP"
EXT="${FILE##*.}"
EXT="$(printf '%s' "$EXT" | tr '[:upper:]' '[:lower:]')"
if [ "$EXT" = apk ]; then
  unzip -t "$FILE" >/dev/null 2>&1 || { rm -rf "$TMP"; echo "INCOMPATIVEL: APK corrompido"; exit 12; }
  unzip -l "$FILE" | awk '$4=="AndroidManifest.xml"{ok=1} END{exit !ok}' || { rm -rf "$TMP"; echo "INCOMPATIVEL: sem AndroidManifest"; exit 13; }
  cp "$FILE" "$TMP/base.apk"
else
  unzip -t "$FILE" >/dev/null 2>&1 || { rm -rf "$TMP"; echo "INCOMPATIVEL: arquivo compactado corrompido"; exit 14; }
  unzip -oq "$FILE" -d "$TMP"
  find "$TMP" -type f -name '*.apk' -print | while IFS= read -r apk; do
    unzip -t "$apk" >/dev/null 2>&1 || exit 1
    unzip -l "$apk" | awk '$4=="AndroidManifest.xml"{ok=1} END{exit !ok}' || exit 1
  done || { rm -rf "$TMP"; echo "INCOMPATIVEL: APK interno invalido"; exit 15; }
  found="$(find "$TMP" -type f -name '*.apk' | wc -l | tr -d ' ')"
  [ "$found" -gt 0 ] || { rm -rf "$TMP"; echo "INCOMPATIVEL: nenhum APK no pacote"; exit 16; }
fi
printf '%s\n' "$ID" > "$TMP/.darklauncher-ready"
printf '%s\n' "Extracted/staged on SD card. This is not Android installation; runtime is not available." > "$TMP/STATUS.txt"
rm -rf "$DEST"
mv "$TMP" "$DEST"
echo "PREPARADO_NO_CARTAO"
