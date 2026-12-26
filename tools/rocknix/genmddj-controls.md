# Button controls for the RG ARC-D, modelled on GENMDDJ

**Built. Checked on 2026-12-25 against the code and by pressing them with a pretend controller, on every page; how they feel is for Joey to judge.** Joey chose GENMDDJ as the model because the ARC-D is a Sega pad (A B C / X Y Z). The code is `src/gui/gamepad.cpp`; the pages are in `tracker-interface.md`. This replaces the control table in `tools/pocketterm/lsdj-entry.md`.

Source: GENMDDJ v0.29's `MANUAL.md` (sections 2, 3 and 14) and `help.txt`, in Joey's copy at `~/src/genmddj` (upstream: github.com/little-scale/genmddj). Joey has uncommitted work there: read only.

## The idea

The button you're **already holding** decides what the next one does, so nothing depends on pressing two at the same moment.

- **B** = the item: insert, edit, listen
- **A** = move within this screen: channel, page, block select
- **C** = the project: change screen, paste, play from here
- **Start** = play / stop

## Controls

"B + C" means: hold B, then tap C. A double tap has to come within 350 ms.

**Every page**

| Buttons | Does | GENMDDJ |
|---|---|---|
| D-pad | Move the cursor | Same |
| B | Put in the last value; on a note or instrument, listen; press a button | Same |
| B + left/right | Value -1 / +1 (a note: a semitone) | Same |
| B + up/down | Value + / - 16 (a note: an octave) | Same |
| C + D-pad | Another page | Same, other map |
| C + B | Play from here (PHRASE: from this row). FILES: menu, or back | Same |
| Start | Play / stop. On SONG from the cursor's row, elsewhere from the start of the pattern | Same |
| X / Y / Z | Mute / solo / everything on, for the cursor's channel | Same |
| F (beside the volume) | "Close Furnace?": save and close, close, or keep working. F or A goes back | None |
| L2 / R2 | Undo / redo, on SONG, PHRASE, INSTR, MACRO and SAMPLE | None |

**A + D-pad**

| Page | Left/right | Up/down |
|---|---|---|
| SONG | Channel | 16 rows |
| PHRASE | Channel | The pattern before or after it in the song |
| INSTR, SAMPLE, WAVE | Another one | Another one |
| MACRO | Instrument | 16 rows |
| FILES | | 16 rows |
| HELP | Effects or buttons | 16 rows |

**SONG and PHRASE**

| Buttons | SONG | PHRASE | GENMDDJ |
|---|---|---|---|
| B + A | Copy | Copy | Same |
| C, C | Paste over | Paste over | Same |
| A + B | Mark a block: D-pad stretches, B copies, C cancels | Same, and A cuts | Same; A cuts on SONG too |
| B + C | A new, empty pattern | Cut; C again on a note: OFF | Cut |
| B, B | Clone the pattern | | Same |
| A + Start | Take out the number or block, close up those channels | | Only closes empty gaps |
| C + Start | Insert what was copied, move those channels down | | Same |

**Other pages**

| Page | B | B, B | B + C |
|---|---|---|---|
| MACRO | Add steps | Loop from here, or no loop | End before this step |
| GROOVE | New groove, add rows | The song uses this groove | End before this row; first row: remove the last groove |
| WAVE, on a step | Listen | | A ready-made shape, another each time |

Select, L1 and R1 do nothing here. ROCKNIX uses L1 + a face button (screenshot, MangoHud, game guide), and L1 + Select + Start closes the program.

In Furnace's normal screens and in dialogs, the D-pad moves, B presses and A goes back. In the normal screens R2 opens the menu (and closes an open tool window, which would cover it), and L2 + R2 comes back.

## How the buttons arrive

ROCKNIX's InputPlumber presents the pad as a DualSense (`/usr/share/inputplumber/capability_maps/anbernic_arc.yaml`). As SDL names:

| ARC-D | SDL game controller |
|---|---|
| C | right stick click |
| Z | left stick click |
| L2 / R2 | triggers (an axis, not a button) |
| F | not on the controller: a keyboard's F1 key |
| D-pad, Start, Select, L1, R1 | the same names |
| A, B, X, Y | the same names (checked by pressing them, 2026-12-25) |
