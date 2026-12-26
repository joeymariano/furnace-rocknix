# The ARC-D tracker interface

**Built and in use: see Status at the end.** The sections before it are the original design.

Joey's decision: on the RG ARC-D, Furnace gets completely new full-screen pages that look and work like **GENMDDJ**. **Buttons come from GENMDDJ** (the ARC-D is a Sega pad); **polish comes from LSDJ**. Furnace's engine, song files and undo stay underneath.

Why now: the touch chip doesn't answer in ROCKNIX or with Anbernic's own kernel and drivers (see CLAUDE.md), so everything must work with buttons.

## Look

- 640x480 is GENMDDJ's 320x240 doubled: a grid of 40x30 characters, 16 px each, sharp pixels.
- GENMDDJ's font and page layouts (MIT license, Sebastian Tomczak: keep the notice).
- From LSDJ: row numbers shaded every 4 rows, shaded value columns, a side strip that is always there (play state, tempo, what each channel plays, screen map).
- Dracula colors. GENMDDJ's 8 palettes could be added as choices.
- Mockups: `mockups/mock-song.png`, `mock-phrase.png`, `mock-instr.png`. The song data in them is made up.

## Pages

| Page | In Furnace |
|---|---|
| SONG | Orders: a pattern number per channel. The 10 Genesis channels fit exactly as in GENMDDJ |
| PHRASE | One channel's pattern: note, instrument, volume, effects |
| INSTR | FM editor on one page: algorithm drawing, 4 operators as a grid, envelopes |
| Later | Files, Project (tempo, speed), macros, waves, samples, mixer |

There is no CHAIN page: Furnace has nothing between orders and patterns. Patterns can be longer than 16 rows, so PHRASE scrolls.

## Buttons

All listed in `genmddj-controls.md`. In these notes and in code comments, "B + C" means:
hold B, then tap C. The first one is always the one held. On screen it's written out
("HOLD B, TAP C"), because the other way around does something else.

## Polish taken from LSDJ

Source: the LSDJ 9.2.6 manual. LSDJ is closed source, so this copies how it behaves, not its code.

- The cursor moves and values change on the press, never on the release.
- Adjustable key delay and repeat (LSDJ: Project page). Start with GENMDDJ's 16 and 4 frames.
- Prelisten: hear notes and instruments while entering them.
- Not built yet: with a block marked, change every value in it at once (LSDJ: A + D-pad; here B + D-pad would copy the block, so the exact buttons are still to be decided).
- Not built yet: quick-mark a whole column, then the whole page, by tapping again.
- Screens follow the cursor: from a pattern number to that pattern, from a note to its instrument.
- Help on the page itself: the bottom line explains the field under the cursor.

## How it's built

- Own files in `src/gui/`, with short hooks in `gui.cpp`. A setting turns it on; Furnace's normal screens stay available with a keyboard or mouse for anything the new pages don't cover yet.
- One small grid drawer (character, color, background) that every page uses.
- Pages only describe their fields; moving, editing, repeat, copy and undo are shared code.

## Status (2026-12-25)

All twelve pages of the screen map are built, with GENMDDJ's buttons, copy/paste
and block select. Joey tried the first version ("this is a great start"); how the
buttons of the later ones feel still needs Joey's hands.

Screen map (C + D-pad):

```
  PROJECT  GROOVE   HELP     OPTIONS
  SONG     PHRASE   INSTR    MACRO
  FILES    SCOPE    SAMPLE   WAVE
```

| Code | What |
|---|---|
| `src/gui/arcTracker.h` | Button names, colors, drawing on the grid, fields, shared helpers |
| `src/gui/arcTracker.cpp` | SONG, PHRASE, the table of pages (`arcPageSpec`), blocks, playing |
| `src/gui/arcPages.cpp` | INSTR, MACRO, PROJECT, and what all pages made of fields share |
| `src/gui/arcFiles.cpp` | FILES: songs (open, save, rename...), sample files, backups, WAV and VGM |
| `src/gui/arcMenus.cpp` | menus over a page: closing Furnace, Furnace's warnings and errors, WAV progress. Up/down, B chooses, A goes back |
| `src/gui/arcSounds.cpp` | SAMPLE, WAVE |
| `src/gui/arcTools.cpp` | GROOVE, HELP, OPTIONS, SCOPE |
| `src/gui/gamepad.cpp` | Which button does what |
| `src/gui/arcFont.h` | GENMDDJ's font |

A new page: add it to `ArcPages`, give it a line in `arcPageSpec`, and return its
fields from `arcFields()`. Moving, changing and hints then work by themselves.

On in builds with `-DARCD=ON`, otherwise off; saved as `arcTracker` in
`furnace.cfg`. OPTIONS > FURNACE MENUS shows Furnace's
normal screens: R2 opens their menu, L2+R2 comes back.
The D-pad and B work there too, but roughly: some lists are selected as a whole,
and text needs a keyboard.

**Buttons, checked by Joey pressing each one:** A = SDL A, B = SDL B, X = SDL X,
Y = SDL Y, C = right stick click, Z = left stick click. ROCKNIX's device-tree
labels for A/B and X/Y are the wrong way around: don't trust them.

Different from GENMDDJ, because Furnace is:

- Hold B, tap C twice on a note: OFF (Furnace needs it to end a note).
- SONG: a pattern number can't be empty, so B + C puts the next unused, empty
  pattern there, and a block can't be cut. A + Start takes out the block or number
  and closes up those channels (GENMDDJ only closes gaps that are already empty);
  C + Start inserts what was copied and moves those channels down. Empty patterns
  fill what that leaves open at the end of the song. Mark every channel for whole rows.
- L2 and R2 only work on SONG, PHRASE, INSTR, MACRO and SAMPLE: Furnace can't undo
  the rest, and would undo the last note instead.
- MACRO instead of TABLE: B adds steps, B twice sets or removes the loop, B + C ends it.
- GROOVE: the first column is the song's own speed, which Furnace treats as a
  groove. Only the last groove can be removed: effect 09 counts on the numbers.
- Samples play on FM6. KIT on SAMPLE puts every sample on its own note from C-4 up.
- INSTR: the type (FM, PSG, SAMPLE...) is a field: only what the song's chips can play.
  Switching keeps the other types' settings. SAMPLE MAP gives every note its own
  sample and pitch. Wavetable types (Virtual Boy, Game Boy...) choose their wave there,
  or step by step in MACRO's WAV column.
- WAVE works, but the Genesis chips don't use wavetables. Songs for other consoles can
  be opened, not started: NEW always makes a Genesis song.
- FILES: renaming and deleting are left out. Names are for new files only.

Good to know:

- ROCKNIX's quit shortcut (L1+Select+Start) force-closes a program 5 seconds
  after asking it to stop, so "save before quitting?" can't be relied on.
  Furnace backs up unsaved changes every 30 seconds to
  `/storage/.config/furnace/backups`: FILES > BACKUPS.
- OPTIONS are written to `furnace.cfg` when leaving the page, for the same reason.
- Exporting a WAV takes about half as long as the song.

## Only in Furnace's normal screens

- **Song:** chips (add, change, set up), several songs in one file (subsongs),
  comments, compatibility flags
- **Mixing:** mixer and patchbay, channel names and order
- **Editing:** find/replace, pattern manager, interpolate/expand/collapse
- **Sound:** instrument and wave files, instrument delete, macros made from an
  envelope or LFO, macros other than volume/arpeggio/pitch/noise, sample
  resize/resample/filter/draw
- **Export:** ROM, S98, text, command stream
- **Watching:** X-Y scope, spectrum, tuner, volume meter, register view,
  statistics, memory
- **The program:** all settings, presets, log, debug, music player, command
  stream player, CV

**Next:** find logical places for the list above with Joey; rename and delete
files; change every value in a block at once. Later: remove the other themes and
the touch screens from this project (the older project keeps them).
