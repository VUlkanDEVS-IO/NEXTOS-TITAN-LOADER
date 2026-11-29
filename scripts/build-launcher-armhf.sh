#!/bin/sh
set -eu

ROOT="$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)"
OUT="$ROOT/builds/nextos-titan-loader"
CC="${CC:-arm-linux-gnueabihf-gcc}"
PKG_CONFIG_LIBDIR="${PKG_CONFIG_LIBDIR:-/usr/lib/arm-linux-gnueabihf/pkgconfig:/usr/share/pkgconfig}"
export PKG_CONFIG_LIBDIR
export PKG_CONFIG_SYSROOT_DIR="${PKG_CONFIG_SYSROOT_DIR:-/}"

command -v "$CC" >/dev/null 2>&1 || {
  echo "Missing ARMHF compiler: $CC" >&2
  exit 1
}
command -v pkg-config >/dev/null 2>&1 || {
  echo "Missing pkg-config" >&2
  exit 1
}
pkg-config --exists sdl2 || {
  echo "SDL2 ARMHF development files are not visible to pkg-config." >&2
  echo "Install SDL2 headers and libraries for armhf, then set PKG_CONFIG_LIBDIR." >&2
  exit 1
}

mkdir -p "$ROOT/builds"
"$CC" -std=c11 -O2 -Wall -Wextra -Werror \
  -march=armv7-a -mfpu=vfpv3-d16 -mfloat-abi=hard \
  $(pkg-config --cflags sdl2) \
  "$ROOT/launcher/main.c" "$ROOT/launcher/runtime_adapter.c" -o "$OUT" \
  $(pkg-config --libs sdl2)

file "$OUT"
echo "Built ARMHF launcher: $OUT"
