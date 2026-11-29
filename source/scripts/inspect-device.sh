#!/bin/sh
set -eu
echo "Device / kernel:"
uname -a
echo
echo "Userspace:"
getconf LONG_BIT 2>/dev/null || true
echo
echo "GPU and input nodes (if exposed):"
for p in /dev/dri /dev/input; do
  if [ -d "$p" ]; then ls -la "$p"; else echo "$p: unavailable"; fi
done
echo
echo "This script only collects diagnostics; it changes no device files."
