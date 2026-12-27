#!/bin/bash
# sound-output.sh - where the ARC-D's sound goes, for OUTPUT and BT QUALITY on
# Furnace's OPTIONS page (src/gui/arcOutput.cpp).
#
# usage: sound-output.sh outputs             the speaker and all paired earbuds
#        sound-output.sh use <output>        switch, connecting them if needed
#        sound-output.sh qualities           what the connected earbuds can do
#        sound-output.sh quality <quality>   switch
# Lists have a line for each: <id> tab <name> tab <1 if it's in use>

. /etc/profile  # tells pactl where ROCKNIX's sound server is

connect_time=15  # seconds

# The names PipeWire gives to earbuds have _ in place of the address's colons.
in_use() { pactl get-default-sink; }
speaker_sink() { pactl list short sinks | cut -f2 | grep -m1 -i speaker; }
earbuds_sink() { pactl list short sinks | cut -f2 | grep -m1 "^bluez_output\.${1//:/_}"; }
earbuds_card() { pactl list short cards | cut -f2 | grep -m1 '^bluez_card\.'; }

outputs() {
  local current active address name
  current=$(in_use)
  active=1
  [[ $current == bluez_output.* ]] && active=0
  printf 'speaker\tSPEAKER\t%s\n' "$active"
  # bluetoothctl mixes other messages into its answers
  bluetoothctl devices Paired | grep '^Device ' | while read -r _ address name; do
    active=0
    [[ $current == bluez_output.${address//:/_}* ]] && active=1
    printf '%s\t%s\t%s\n' "$address" "$name" "$active"
  done
}

use() {
  local sink
  if [ "$1" = speaker ]; then
    sink=$(speaker_sink)
  else
    [ -n "$(earbuds_sink "$1")" ] || timeout "$connect_time" bluetoothctl connect "$1" >/dev/null
    # the sound server needs a moment to notice them
    for _ in {1..20}; do
      sink=$(earbuds_sink "$1")
      [ -n "$sink" ] && break
      sleep 0.25
    done
  fi
  [ -n "$sink" ] && pactl set-default-sink "$sink"
}

qualities() {
  local card
  card=$(earbuds_card)
  [ -n "$card" ] || return 0
  # "a2dp-sink-sbc_xq: High Fidelity Playback (A2DP Sink, codec SBC-XQ) (sinks: 1...)"
  pactl list cards | awk -v card="$card" '
    $1 == "Name:" { here = ($2 == card) }
    here && $1 ~ /^a2dp-sink/ && /codec / {
      id = $1; sub(/:$/, "", id)
      name = $0; sub(/.*codec /, "", name); sub(/\).*/, "", name)
      names[++count] = name; ids[count] = id
    }
    here && /Active Profile:/ { active = $3 }
    END { for (i = 1; i <= count; i++) printf "%s\t%s\t%d\n", ids[i], names[i], ids[i] == active }'
}

case "$1" in
  outputs) outputs ;;
  use) use "$2" ;;
  qualities) qualities ;;
  quality) pactl set-card-profile "$(earbuds_card)" "$2" ;;
  *) echo "usage: sound-output.sh outputs | use <output> | qualities | quality <quality>" >&2; exit 1 ;;
esac
