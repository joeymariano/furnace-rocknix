#!/usr/bin/env bash
# fm-speed-test.sh - how long the ARC-D needs to work out a whole song with each FM chip
# (OPTIONS > FM CHIP). Silent, and doesn't touch Joey's settings. Close Furnace first.
#
# usage: ARC_HOST=root@<address> tools/rocknix/test/fm-speed-test.sh <song on the ARC-D>
# result on 2026-12-26, guitar.fur (131 s of music): YMFM 10 s, NUKED 67 s

set -euo pipefail

: "${ARC_HOST:?set ARC_HOST, for example ARC_HOST=root@192.168.1.50}"
: "${1:?which song? for example /storage/roms/furnace-songs/guitar.fur}"

if ssh "$ARC_HOST" pidof furnace >/dev/null; then
  echo "Furnace is open on the ARC-D: close it first, or both get slower" >&2
  exit 1
fi

ssh "$ARC_HOST" bash -s -- "$(printf %q "$1")" <<'ON_THE_ARC'
. /etc/profile
for chip in "1 YMFM" "0 NUKED"; do
  read -r core name <<< "$chip"
  home=/tmp/fm-speed-test-$core  # settings of its own
  mkdir -p "$home/.config/furnace"
  printf 'ym2612Core=%s\nym2612CoreRender=%s\naudioRate=48000\n' "$core" "$core" > "$home/.config/furnace/furnace.cfg"
  echo "$name: $(HOME=$home timeout -s KILL 200 /storage/roms/ports/furnace/furnace -benchmark render "$1" 2>/dev/null | grep -a RESULT)"
  rm -r "$home"
done
ON_THE_ARC
