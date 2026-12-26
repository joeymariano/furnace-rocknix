#!/bin/bash
# backup-songs.sh - copies Joey's Furnace files to the second card. Furnace runs
# this after every save. Does nothing when there's only one card.
#
# Only new and changed files are copied, and nothing is ever deleted from the
# backup. The version before the last save is kept as "<name>.previous", so a
# bad save can't ruin both copies.

SONGS=/storage/roms/furnace-songs
AUTOMATIC_SAVES="$HOME/.config/furnace/backups"
SECOND_CARD=/storage/games-external
BACKUP="$SECOND_CARD/furnace-backup"  # outside its roms folder, or songs show up twice

mountpoint -q "$SECOND_CARD" || exit 0

exec 9> /tmp/furnace-backup.lock  # two quick saves: the second copy waits for the first
flock 9

mkdir -p "$BACKUP/songs" "$BACKUP/automatic-saves"
rsync -rt --backup --suffix=.previous "$SONGS/" "$BACKUP/songs/"
rsync -rt "$AUTOMATIC_SAVES/" "$BACKUP/automatic-saves/"
sync -f "$BACKUP"
