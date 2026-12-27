#!/usr/bin/env bash
# install.sh - copy the built Furnace, and Joey's songs, to the RG ARC-D.
#
# usage: ARC_HOST=root@<address> tools/rocknix/install.sh [--songs] [--sounds]
#   --songs   also copy ~/Documents/Furnace
#   --sounds  also copy instruments, samples and waves to open: Furnace's for the
#             Genesis, and the ones from Deflemask
# Neither overwrites or deletes anything that's already on the ARC-D.
#
# Run build.sh first. Close Furnace on the ARC-D before installing.

set -euo pipefail

: "${ARC_HOST:?set ARC_HOST, for example ARC_HOST=root@192.168.1.50}"
SONGS="${SONGS:-$HOME/Documents/Furnace}"
DEFLEMASK="${DEFLEMASK:-$HOME/Documents/Deflemask_songs}"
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
rsync -rt "$HERE/backup-songs.sh" "$HERE/sound-output.sh" "$ARC_HOST:$PORTS/furnace/"
ssh "$ARC_HOST" chmod +x "$PORTS/furnace/furnace" "$PORTS/Furnace.sh" "$PORTS/furnace/backup-songs.sh" "$PORTS/furnace/sound-output.sh"

# copy_new <folder> <folder on the ARC-D>: leaves what's already there alone
copy_new() {
  ssh "$ARC_HOST" mkdir -p "$2"
  rsync -rt --ignore-existing --exclude=.DS_Store "$1/" "$ARC_HOST:$2/"
}

for option in "$@"; do
  case "$option" in
    --songs)
      copy_new "$SONGS" "$SONGS_ON_ARC"
      ;;
    --sounds)
      # the folders that OPEN and SAVE use (src/gui/arcSoundFiles.cpp)
      copy_new "$ROOT/instruments/OPN" "$SONGS_ON_ARC/instruments/OPN"
      copy_new "$ROOT/instruments/SN7" "$SONGS_ON_ARC/instruments/SN7"
      copy_new "$ROOT/wavetables" "$SONGS_ON_ARC/waves/FURNACE"
      copy_new "$DEFLEMASK/instruments" "$SONGS_ON_ARC/instruments/DEFLEMASK"
      copy_new "$DEFLEMASK/samples" "$SONGS_ON_ARC/samples/DEFLEMASK"
      copy_new "$DEFLEMASK/wavetables" "$SONGS_ON_ARC/waves/DEFLEMASK"
      ;;
    *) echo "unknown option: $option" >&2; exit 1 ;;
  esac
done
echo "installed: refresh the game list on the ARC-D, then open Ports > Furnace"
