#!/bin/sh
set -eu
HERE="$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)"
cd "$HERE"
mkdir -p imports installed
chmod +x ./darklauncher ./install-game.sh 2>/dev/null || true
exec ./darklauncher
