#!/usr/bin/env bash
# install.sh - copy the built Furnace, and Joey's songs, to the RG ARC-D.
#
# usage: ARC_HOST=root@<address> tools/rocknix/install.sh [--songs]
#   --songs  also copy ~/Documents/Furnace. Never overwrites or deletes a
#            song that's already on the ARC-D.
#
# Run build.sh first. Close Furnace on the ARC-D before installing.

set -euo pipefail

: "${ARC_HOST:?set ARC_HOST, for example ARC_HOST=root@192.168.1.50}"
SONGS="${SONGS:-$HOME/Documents/Furnace}"
PORTS=/storage/roms/ports
SONGS_ON_ARC=/storage/roms/furnace-songs
HERE="$(cd "$(dirname "$0")" && pwd)"
ROOT="$(cd "$HERE/../.." && pwd)"

if ssh "$ARC_HOST" pidof furnace >/dev/null; then
  echo "Furnace is open on the ARC-D: save the song and close it first" >&2
  exit 1
fi

ssh "$ARC_HOST" mkdir -p "$PORTS/furnace" "$SONGS_ON_ARC"
# no owner/permission syncing: the games card may not support it
rsync -rt "$ROOT/build-rocknix/furnace" "$ARC_HOST:$PORTS/furnace/"
rsync -rt "$HERE/Furnace.sh" "$ARC_HOST:$PORTS/"
rsync -rt "$HERE/backup-songs.sh" "$ARC_HOST:$PORTS/furnace/"
ssh "$ARC_HOST" chmod +x "$PORTS/furnace/furnace" "$PORTS/Furnace.sh" "$PORTS/furnace/backup-songs.sh"

if [ "${1:-}" = "--songs" ]; then
  rsync -rt --ignore-existing --exclude=.DS_Store "$SONGS/" "$ARC_HOST:$SONGS_ON_ARC/"
fi
echo "installed: refresh the game list on the ARC-D, then open Ports > Furnace"
