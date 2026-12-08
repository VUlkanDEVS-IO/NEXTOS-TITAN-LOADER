#!/bin/sh
set -eu
[ "$#" -ge 2 ] || { echo "MISSING_ARGUMENTS" >&2; exit 2; }
ROOT="$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)"
cd "$ROOT"
ACTION="$1"
NAME="$2"
case "$NAME" in ""|.|..|*/*|*\\*) echo "INVALID_APK_NAME" >&2; exit 2 ;; esac
case "$NAME" in *[!A-Za-z0-9._\ -]*) echo "INVALID_APK_NAME" >&2; exit 2 ;; esac
APK_DIR="$ROOT/apk"
OUT_DIR="$ROOT/extracted"
mkdir -p "$APK_DIR" "$OUT_DIR" "$ROOT/logs"
SLUG="$(printf '%s' "$NAME" | tr '[:upper:]' '[:lower:]' | sed -E 's/[^a-z0-9]+/-/g; s/^-//; s/-$//')"
[ -n "$SLUG" ] || SLUG="android-app"
SOURCE="$APK_DIR/$NAME"
DEST="$OUT_DIR/$SLUG"
check_zip_paths() {
    archive="$1"
    list="$2"
    unzip -tq "$archive" >/dev/null 2>&1 || return 1
    unzip -Z1 "$archive" > "$list" || return 1
    while IFS= read -r entry; do
        case "$entry" in /*|..|../*|*/../*|*/..|*\\*) return 1 ;; esac
    done < "$list"
    return 0
}
has_manifest() { unzip -Z1 "$1" | grep -Eq '(^|/)AndroidManifest\.xml$'; }
case "$ACTION" in
  extract)
    [ -f "$SOURCE" ] && [ ! -L "$SOURCE" ] || { echo "APK_NOT_FOUND"; exit 10; }
    EXT="$(printf '%s' "$NAME" | sed 's/.*\.//' | tr '[:upper:]' '[:lower:]')"
    case "$EXT" in apk|xapk|apkm|apks) KIND="$EXT" ;; *) echo "UNSUPPORTED_PACKAGE"; exit 11 ;; esac
    if [ -e "$DEST" ]; then
        if [ -f "$DEST/.darkloader-extracted" ]; then echo "ALREADY_EXTRACTED"; exit 0; fi
        echo "EXTRACTION_FOLDER_EXISTS_NOT_TOUCHED"; exit 12
    fi
    TMP="$OUT_DIR/.$SLUG.tmp.$$"
    rm -rf "$TMP"
    mkdir -p "$TMP/contents"
    if ! check_zip_paths "$SOURCE" "$TMP/outer-files.txt"; then rm -rf "$TMP"; echo "INVALID_OR_UNSAFE_ARCHIVE"; exit 13; fi
    cp "$SOURCE" "$TMP/source.$KIND"
    if [ "$KIND" = "apk" ]; then
        has_manifest "$SOURCE" || { rm -rf "$TMP"; echo "APK_MANIFEST_MISSING"; exit 14; }
        cp "$SOURCE" "$TMP/base.apk"
        unzip -oq "$SOURCE" -d "$TMP/contents"
    else
        unzip -oq "$SOURCE" -d "$TMP/contents"
        FOUND=0
        find "$TMP/contents" -type f -name '*.apk' -print > "$TMP/nested-apks.txt"
        while IFS= read -r inner; do
            [ -n "$inner" ] || continue
            FOUND=1
            check_zip_paths "$inner" "$TMP/inner-files.txt" || { rm -rf "$TMP"; echo "INVALID_NESTED_APK"; exit 15; }
            has_manifest "$inner" || { rm -rf "$TMP"; echo "NESTED_APK_MANIFEST_MISSING"; exit 16; }
        done < "$TMP/nested-apks.txt"
        [ "$FOUND" -eq 1 ] || { rm -rf "$TMP"; echo "NO_APK_SPLITS_FOUND"; exit 17; }
        BASE_CANDIDATE="$(find "$TMP/contents" -type f -name 'base.apk' -print | sed -n '1p')"
        if [ -z "$BASE_CANDIDATE" ]; then
            BASE_CANDIDATE="$(find "$TMP/contents" -type f -name '*.apk' -print | sed -n '1p')"
        fi
        [ -n "$BASE_CANDIDATE" ] && [ -f "$BASE_CANDIDATE" ] || { rm -rf "$TMP"; echo "BASE_APK_NOT_FOUND"; exit 18; }
        cp "$BASE_CANDIDATE" "$TMP/base.apk"
    fi
    printf '%s\n' "$NAME" > "$TMP/APP_SOURCE.txt"
    printf '%s\n' "Extracted for Titan only. This is not Android installation and does not prove that the app can launch." > "$TMP/STATUS.txt"
    : > "$TMP/.darkloader-extracted"
    rm -f "$TMP/outer-files.txt" "$TMP/inner-files.txt" "$TMP/nested-apks.txt"
    mv "$TMP" "$DEST"
    echo "EXTRACTED"
    ;;
  delete-apk)
    if [ -f "$SOURCE" ] && [ ! -L "$SOURCE" ]; then rm -f -- "$SOURCE"; fi
    echo "ORIGINAL_APK_DELETED"
    ;;
  delete-extracted)
    if [ -d "$DEST" ] && [ ! -L "$DEST" ]; then rm -rf -- "$DEST"; fi
    echo "EXTRACTED_FILES_DELETED"
    ;;
  delete-both)
    if [ -f "$SOURCE" ] && [ ! -L "$SOURCE" ]; then rm -f -- "$SOURCE"; fi
    if [ -d "$DEST" ] && [ ! -L "$DEST" ]; then rm -rf -- "$DEST"; fi
    echo "APP_FILES_DELETED"
    ;;
  *)
    echo "Usage: manage-apk.sh extract|delete-apk|delete-extracted|delete-both <filename>" >&2
    exit 2
    ;;
esac
