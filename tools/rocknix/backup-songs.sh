#!/bin/bash
# backup-songs.sh - keeps a second copy of Joey's Furnace files on the second
# card. Does nothing when there's only one card.
#
# usage: backup-songs.sh          copy everything new, once
#        backup-songs.sh --watch  copy, then again soon after every save
#
# Nothing is ever deleted from the backup, and the version before the last save
# is kept as "<name>.previous", so a bad save can't ruin both copies.

SONGS=/storage/roms/furnace-songs
AUTOMATIC_SAVES="$HOME/.config/furnace/backups"
SECOND_CARD=/storage/games-external
BACKUP="$SECOND_CARD/furnace-backup"  # outside its roms folder, or songs show up twice
LAST_COPY=/tmp/furnace-last-backup    # its date is when the last copy started
SECONDS_BETWEEN_CHECKS=10

copy_new_files() {
  mountpoint -q "$SECOND_CARD" || return 0
  mkdir -p "$BACKUP/songs" "$BACKUP/automatic-saves"
  touch "$LAST_COPY.new"
  rsync -rt --backup --suffix=.previous "$SONGS/" "$BACKUP/songs/" &&
    rsync -rt "$AUTOMATIC_SAVES/" "$BACKUP/automatic-saves/" &&
    sync -f "$BACKUP" &&
    mv "$LAST_COPY.new" "$LAST_COPY"  # only after success, so a failed copy is tried again
}

saved_since_last_copy() {
  # Furnace's own file types only: checking every sample would slow the music
  [ ! -e "$LAST_COPY" ] ||
    [ -n "$(find "$SONGS" "$AUTOMATIC_SAVES" -iname '*.fu[riw]' -newer "$LAST_COPY" | head -1)" ]
}

copy_new_files
while [ "$1" = "--watch" ]; do
  sleep "$SECONDS_BETWEEN_CHECKS"
  saved_since_last_copy && copy_new_files
done
