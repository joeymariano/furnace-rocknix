#!/bin/bash
# Furnace.sh - starts Furnace from ROCKNIX's Ports menu.
# Any arguments (such as a song) are passed on to Furnace.

. /etc/profile  # screen, sound and button settings from ROCKNIX

DIR=/storage/roms/ports/furnace
SONGS=/storage/roms/furnace-songs  # not under ports: ROCKNIX scans every file there
CONFIG="$HOME/.config/furnace/furnace.cfg"

# First start: Furnace's own file browser (ROCKNIX has no system one), opening
# in the songs folder, no welcome page, and Joey's layout.
# audioRate: ROCKNIX's own rate. With Furnace's usual 44100, the sound breaks up
# unless the buffer (audioBufSize) is twice as long, which is twice the delay.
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
audioRate=48000
audioBufSize=2048
SETTINGS
fi

cd "$DIR" || exit 1

# Runs after every save. Low priority: the music comes first. setsid: ROCKNIX
# stops whatever Furnace started when it closes, even a copy that isn't finished.
export FURNACE_AFTER_SAVE="setsid nice -n 19 ionice -c 3 $DIR/backup-songs.sh"

./furnace "$@" > "$DIR/run.log" 2>&1
