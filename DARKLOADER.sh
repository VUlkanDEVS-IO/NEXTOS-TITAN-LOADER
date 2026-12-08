#!/bin/sh
set -eu
ROOT="$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)"
cd "$ROOT"
mkdir -p apk extracted runtime logs cache
chmod 755 ./darkloader ./manage-apk.sh
exec ./darkloader
