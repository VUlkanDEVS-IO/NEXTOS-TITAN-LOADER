#!/bin/sh
set -eu
PORT_DIR="$(CDPATH= cd -- "$(dirname -- "$0")/darkloader" && pwd)"
exec "$PORT_DIR/DARKLOADER.sh"
