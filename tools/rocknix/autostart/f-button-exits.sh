#!/bin/bash
# The F button (left of the volume) closes the Music Player, PICO-8 and ChipNomad.
# Furnace and RetroArch open their own menu with it, so they're left alone.
KEYBOARD="InputPlumber Keyboard"  # F is not on the gamepad: it's the F1 key

close_app() {
  killall -HUP gmu.bin 2>/dev/null   # the signals ROCKNIX uses, so settings
  killall -TERM pico8_64 2>/dev/null # are saved
  killall -TERM chipnomad.aarch64 2>/dev/null # keeps its song in autosave.cnm
}

keyboard_device() {
  awk -v name="$KEYBOARD" 'index($0,name) {found=1} found && match($0,/event[0-9]+/) {
    print "/dev/input/" substr($0,RSTART,RLENGTH); exit}' /proc/bus/input/devices
}

watch_button() {
  # the keyboard goes away and comes back when the controls restart
  while true; do
    device=$(keyboard_device)
    [ -n "$device" ] && evtest "$device" 2>/dev/null | while read -r line; do
      [[ "$line" == *"(KEY_F1), value 1"* ]] && close_app
    done
    sleep 2
  done
}

watch_button </dev/null >/dev/null 2>&1 &
