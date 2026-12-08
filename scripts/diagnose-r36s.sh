#!/bin/sh
# Read-only diagnostic collector for the R36S / RK3326.
set -u
OUT="${1:-nextos-r36s-diagnostic.txt}"
{
 echo "NEXTOS TITAN LOADER - DEVICE DIAGNOSTICS"
 date 2>/dev/null || true
 echo
 echo "== SYSTEM =="
 uname -a 2>&1 || true
 echo "Userspace bits: $(getconf LONG_BIT 2>/dev/null || echo unknown)"
 echo "Machine: $(uname -m 2>/dev/null || echo unknown)"
 echo
 echo "== MEMORY =="
 grep -E 'MemTotal|MemAvailable|SwapTotal|SwapFree' /proc/meminfo 2>/dev/null || true
 echo
 echo "== GRAPHICS =="
 for p in /dev/dri /sys/class/drm /dev/mali /dev/pvr; do
  if [ -e "$p" ]; then ls -la "$p" 2>&1; else echo "$p: absent"; fi
 done
 echo
 echo "== BINDER / ANDROID IPC =="
 for p in /dev/binder /dev/hwbinder /dev/vndbinder /dev/binderfs/binder /dev/binderfs/hwbinder /dev/binderfs/vndbinder; do
  if [ -c "$p" ]; then ls -l "$p" 2>&1; else echo "$p: absent or not a character device"; fi
 done
 echo
 echo "== INPUT =="
 for p in /dev/input /dev/uinput; do
  if [ -e "$p" ]; then ls -la "$p" 2>&1; else echo "$p: absent"; fi
 done
 echo
 echo "== LIBRARIES =="
 for lib in libSDL2-2.0.so.0 libEGL.so.1 libGLESv2.so.2 libvulkan.so.1; do
  if command -v ldconfig >/dev/null 2>&1; then ldconfig -p 2>/dev/null | grep -F "$lib" || echo "$lib: not listed"; else echo "ldconfig unavailable; cannot query $lib"; fi
 done
 echo
 echo "== KERNEL MODULES =="
 if command -v lsmod >/dev/null 2>&1; then lsmod 2>&1 | grep -Ei 'mali|pvr|drm|gpu|uinput' || true; else echo "lsmod unavailable"; fi
 echo
 echo "== EGL / GLES REAL RENDER PROBE =="
 GFX_PROBE="$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)/titan-graphics-probe"
 if [ -x "$GFX_PROBE" ]; then
  if command -v timeout >/dev/null 2>&1; then timeout 20 "$GFX_PROBE" || echo "EGL/GLES probe returned non-zero (see JSON above)"; else "$GFX_PROBE" || echo "EGL/GLES probe returned non-zero (see JSON above)"; fi
 else
  echo "titan-graphics-probe: not found beside this script"
 fi
 echo
 echo "== ANDROID 10 / API 29 ARM32 ART IMAGE INVENTORY =="
 ART_PROBE="$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)/titan-art-image-probe"
 ART_ROOT="$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)/android-root"
 if [ -x "$ART_PROBE" ] && [ -d "$ART_ROOT" ]; then
  "$ART_PROBE" --root "$ART_ROOT" || echo "ART image is incomplete/invalid; no Android runtime was started"
 else
  echo "No ./android-root staged. ART image inventory skipped; no Android runtime was started."
 fi
 echo
 echo "== BINDER UAPI HANDSHAKE =="
 BINDER_PROBE="$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)/titan-binder-probe"
 if [ -x "$BINDER_PROBE" ]; then
  "$BINDER_PROBE" || echo "Binder UAPI handshake failed or no usable Binder device is present"
 else
  echo "titan-binder-probe: not found beside this script"
 fi
 echo
 echo "== ANDROID GUEST HOST PRIMITIVES =="
 PROBE="$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)/titan-android-host-probe"
 KCFG="/boot/config-$(uname -r 2>/dev/null)"
 if [ -x "$PROBE" ]; then
  if [ -r "$KCFG" ]; then "$PROBE" --config "$KCFG"; else "$PROBE"; fi
 else
  echo "titan-android-host-probe: not found beside this script"
 fi
 echo
 echo "This report is read-only. No firmware, settings, or game files were changed."
} > "$OUT" 2>&1
echo "Diagnostic saved to: $OUT"
