#!/bin/bash
# ROCKNIX's Music Player can't open an album (an .m3u list) from the menu:
# start_gmu.sh puts extra quote marks around the name and splits it at spaces.
# This puts a corrected copy in its place, which also plays albums in order
# instead of shuffled. It lasts until the next restart; ROCKNIX's own file is
# never changed.
SCRIPT=/usr/bin/start_gmu.sh
FIXED=/storage/.config/start_gmu.fixed.sh

grep -q " $SCRIPT " /proc/mounts && umount "$SCRIPT"
sed -e 's|^if \[ "${1}" \]|if [[ "${1}" == *.m3u ]]|' \
    -e 's|^  PLAYLIST=.*|  PLAYLIST=(-l "${1}")\n  sed -i "s~Gmu.DefaultPlayMode=.*~Gmu.DefaultPlayMode=continue~" ${GMUCONFIG}|' \
    -e 's|gmu.conf ${PLAYLIST}|gmu.conf "${PLAYLIST[@]}"|' "$SCRIPT" > "$FIXED"
chmod 755 "$FIXED"
mount --bind "$FIXED" "$SCRIPT"
