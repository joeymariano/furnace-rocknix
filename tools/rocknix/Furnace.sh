#!/bin/bash
# Furnace.sh - starts Furnace from ROCKNIX's Ports menu.
# Any arguments (such as a song) are passed on to Furnace.

. /etc/profile  # screen, sound and button settings from ROCKNIX

DIR=/storage/roms/ports/furnace
SONGS=/storage/roms/furnace-songs  # not under ports: ROCKNIX scans every file there
CONFIG="$HOME/.config/furnace/furnace.cfg"

# First start: Furnace's own file browser (ROCKNIX has no system one), opening
# in the songs folder, no welcome page, and Joey's layout.
# audioRate: ROCKNIX's own rate; with Furnace's usual 44100, the sound breaks up.
# audioBufSize: 85 ms, so that a short hiccup can't be heard.
# ym2612Core: ymfm. Nuked is too heavy for the ARC-D with a busy song.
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
audioBufSize=4096
ym2612Core=1
SETTINGS
fi

cd "$DIR" || exit 1

# Runs after every save. Low priority: the music comes first. systemd-run:
# ROCKNIX stops whatever a game started when the game closes, and that would cut
# off the copy of "save and close".
export FURNACE_AFTER_SAVE="systemd-run --quiet --collect --setenv=HOME=$HOME \
  --property=Nice=19 --property=IOSchedulingClass=idle $DIR/backup-songs.sh"

# OUTPUT and BT QUALITY on the OPTIONS page
export FURNACE_SOUND_OUTPUT="$DIR/sound-output.sh"

./furnace "$@" > "$DIR/run.log" 2>&1
