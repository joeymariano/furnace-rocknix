# Button controls for the RG ARC-D, modelled on GENMDDJ

**Status (2026-12-25): design, not built.** Joey chose GENMDDJ as the model because the ARC-D is a Sega pad (A B C / X Y Z). This replaces the control table in `tools/pocketterm/lsdj-entry.md`; that file's list of Furnace functions to reuse still helps.

Source: GENMDDJ v0.29's `MANUAL.md` (sections 2, 3 and 14) and `help.txt`, in Joey's copy at `~/src/genmddj` (upstream: github.com/little-scale/genmddj). Joey has uncommitted work there: read only.

**2026-12-25, later:** these buttons now drive completely new pages, see `tracker-interface.md`. The screen map below is replaced by the one there.

## The idea

The button you're **already holding** decides what the next one does, so nothing depends on pressing two at the same moment.

- **B** = the item: insert, edit, listen
- **A** = move within this screen: channel, page, block select
- **C** = the project: change screen, paste, play from here
- **Start** = play / stop

## Controls

| Buttons | GENMDDJ | In Furnace |
|---|---|---|
| D-pad | Move the cursor | Same |
| B tap | Insert the last value; on a note, listen to it | Same |
| B hold + left/right | Value -1 / +1 (a semitone) | Same |
| B hold + up/down | Value +/-16 (an octave) | Same |
| B hold, tap A | Copy | Same |
| B hold, tap C | Cut (the next B tap inserts it again) | Same |
| B twice, on a chain/phrase number | Empty: new one. Filled: clone it | On Orders: new pattern / clone the pattern |
| A hold + left/right | Previous / next channel | Same |
| A hold + up/down | Previous / next phrase | Previous / next order |
| A hold, tap B | Block select: D-pad stretches, B copies, A cuts, C cancels | Same |
| C hold + D-pad | Change screen | Same, map below |
| C twice | Paste | Same |
| C hold, tap B | Play from here | Play from the cursor |
| Start | Play / stop; on SONG, from the cursor's row | Same; on Orders, from the cursor's row |
| X / Y / Z | Mute / solo / clear all mutes and solos | Same |
| A or C hold, tap Start | SONG only, experimental: close / open a gap | Later: remove / add an order |

Not in GENMDDJ (its pad doesn't have these buttons), proposed: **L2 = undo, R2 = redo**. Leave Select, L1 and R1 alone: ROCKNIX uses Select, Start and L1 for its shortcuts, and L1 + Select + Start closes the program.

## Screen map (C + D-pad), proposed

GENMDDJ keeps its main row as song > chain > phrase > instrument. Furnace has no chains, so:

```
  Song      Chips      Wave
  Orders    Pattern    Ins      Sample
  Other     Channels   Mixer
```

## How the buttons arrive

ROCKNIX's InputPlumber presents the pad as a DualSense (`/usr/share/inputplumber/capability_maps/anbernic_arc.yaml`). As SDL names:

| ARC-D | SDL game controller |
|---|---|
| C | right stick click |
| Z | left stick click |
| L2 / R2 | triggers (an axis, not a button) |
| D-pad, Start, Select, L1, R1 | the same names |
| A, B, X, Y | the four face buttons: **check which is which by pressing them** |

## Build order

1. Gamepad support (`SDL_INIT_GAMECONTROLLER`), Start, D-pad, B tap and B + D-pad on the Pattern screen.
2. Cut, copy, paste, block select, A + D-pad, X / Y / Z, undo.
3. C + D-pad screen map; Orders with new / clone.
4. The Ins screen: moving between and editing FM values with B + D-pad.

New code goes in its own file, `src/gui/gamepad.cpp`, with short hooks in the event loop. Always on when a gamepad is connected and PocketTerm mode is on; the Select + Start switch from the PocketTerm plan is dropped.
