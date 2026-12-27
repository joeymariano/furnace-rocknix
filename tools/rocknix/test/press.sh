#!/usr/bin/env bash
# press.sh - press buttons on the ARC-D from this computer and fetch the pictures.
# It changes whatever song is open: use a test song.
#
# usage: ARC_HOST=root@<address> tools/rocknix/test/press.sh <step>...
#   the steps are explained in pad.py. Pictures end up in build-rocknix/pictures.
# example, the page to the right of this one:
#   press.sh +C R -C wait:0.5 page.png

set -euo pipefail

: "${ARC_HOST:?set ARC_HOST, for example ARC_HOST=root@192.168.1.50}"
HERE="$(cd "$(dirname "$0")" && pwd)"
PICTURES="$HERE/../../../build-rocknix/pictures"

scp -q "$HERE/pad.py" "$ARC_HOST:/tmp/pad.py"
# grim needs to know where ROCKNIX's screen is
ssh "$ARC_HOST" ". /etc/profile; export XDG_RUNTIME_DIR=/var/run/0-runtime-dir WAYLAND_DISPLAY=wayland-1
  python3 /tmp/pad.py $*"

mkdir -p "$PICTURES"
for step in "$@"; do
  case "$step" in *.png) scp -q "$ARC_HOST:/tmp/$step" "$PICTURES/" ;; esac
done
