#!/bin/bash
# Furnace.sh - starts Furnace from ROCKNIX's Ports menu.
# Any arguments (such as a song) are passed on to Furnace.

. /etc/profile  # screen, sound and button settings from ROCKNIX

DIR=/storage/roms/ports/furnace
SONGS=/storage/roms/furnace-songs  # not under ports: ROCKNIX scans every file there
CONFIG="$HOME/.config/furnace/furnace.cfg"

# First start: Furnace's own file browser (ROCKNIX has no system one), opening
# in the songs folder, no welcome page, and Joey's layout.
# audioBufSize: with Furnace's usual 1024 the sound breaks up on this chip.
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
audioBufSize=4096
SETTINGS
fi

cd "$DIR" || exit 1

# Songs are also saved to the second card, at low priority: the music comes first.
nice -n 19 ionice -c 3 ./backup-songs.sh --watch > "$DIR/backup.log" 2>&1 &
BACKUP_WATCHER=$!

./furnace "$@" > "$DIR/run.log" 2>&1

kill "$BACKUP_WATCHER"
./backup-songs.sh >> "$DIR/backup.log" 2>&1  # the last save, right away
