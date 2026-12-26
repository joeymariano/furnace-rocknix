#!/bin/bash
# Opens a tool from the Creative folder: follows the link to the real file and
# starts it the way its own console's folder would. On the ARC-D this is
# /storage/roms/creative/.launch.sh; creative-folder.py puts it in the menu.
. /etc/profile

rom=$(readlink -f "$1")
system=${rom#/storage/roms/}
system=${system%%/*}
shift

core=$(get_setting core "$system" "${rom##*/}")
emulator=$(get_setting emulator "$system" "${rom##*/}")
exec /usr/bin/runemu.sh "$rom" "-P$system" "--core=$core" "--emulator=$emulator" "$@"
