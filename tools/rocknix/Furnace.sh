#!/bin/bash
# Furnace.sh - starts Furnace from ROCKNIX's Ports menu.
# Any arguments (such as a song) are passed on to Furnace.

. /etc/profile  # screen, sound and button settings from ROCKNIX

DIR=/storage/roms/ports/furnace
SONGS=/storage/roms/furnace-songs  # not under ports: ROCKNIX scans every file there
CONFIG="$HOME/.config/furnace/furnace.cfg"

# First start: Furnace's own file browser (ROCKNIX has no system one), opening
# in the songs folder, no welcome page, and Joey's layout from the PocketTerm.
if [ ! -f "$CONFIG" ]; then
  mkdir -p "$(dirname "$CONFIG")"
  cat > "$CONFIG" <<SETTINGS
sysFileDialog=false
lastDir=$SONGS
lastDirSong=$SONGS
tutProtoWelcome2=true
fmLayout=5
effectListOpen=0
oscOpen=0
volMeterOpen=0
SETTINGS
fi

cd "$DIR" || exit 1
./furnace "$@" > "$DIR/run.log" 2>&1
