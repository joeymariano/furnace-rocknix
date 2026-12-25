# The ARC-D tracker interface

**Status (2026-12-25): design and mockups, waiting for Joey's verdict on the look.** Not built.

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

GENMDDJ's, as listed in `genmddj-controls.md`.

## Polish taken from LSDJ

Source: the LSDJ 9.2.6 manual. LSDJ is closed source, so this copies how it behaves, not its code.

- The cursor moves and values change on the press, never on the release.
- Adjustable key delay and repeat (LSDJ: Project page). Start with GENMDDJ's 16 and 4 frames.
- Prelisten: hear notes and instruments while entering them.
- With a block marked, change every value in it at once (LSDJ: A + D-pad; here B + D-pad would copy the block, so the exact buttons are still to be decided).
- Quick-mark a whole column, then the whole page, by tapping again.
- Screens follow the cursor: from a pattern number to that pattern, from a note to its instrument.
- Help on the page itself: the bottom line explains the field under the cursor.

## How it's built

- Own files in `src/gui/`, with short hooks in `gui.cpp`. A setting turns it on; Furnace's normal screens stay available with a keyboard or mouse for anything the new pages don't cover yet.
- One small grid drawer (character, color, background) that every page uses.
- Pages only describe their fields; moving, editing, repeat, copy and undo are shared code.
- `src/gui/gamepad.cpp` is an unfinished first draft, never compiled. Its note preview is wrong: the engine takes notes counted as in the pattern (C-0 = 60), so don't subtract 60.

## Build order

1. Grid drawer, side strip, SONG and PHRASE with moving, placing, changing, playing.
2. Copy, cut, paste, blocks, clone, undo, mute and solo.
3. INSTR for FM, then the PSG instruments.
4. FILES: open, save, new. Until then: keyboard or mouse.
5. Project, macros, samples, waves, mixer.

## Status (2026-12-25)

Built and installed: SONG, PHRASE, INSTR, MACRO, PROJECT, FILES, with
GENMDDJ's buttons, copy/paste and block select. Joey tried the first version:
"this is a great start". The buttons of the second version still need Joey's
hands.

| Code | What |
|---|---|
| `src/gui/arcTracker.h` | Button names, drawing on the grid, shared helpers |
| `src/gui/arcTracker.cpp` | SONG, PHRASE, side strip, screen map, blocks, playing |
| `src/gui/arcPages.cpp` | INSTR, MACRO, PROJECT, FILES |
| `src/gui/gamepad.cpp` | Which button does what |
| `src/gui/arcFont.h` | GENMDDJ's font |

On in builds with `-DARCD=ON`, otherwise off; saved as `arcTracker` in
`furnace.cfg`. F1 on a keyboard switches to Furnace's normal screens.

Screen map (C + D-pad):

```
  PROJECT
  SONG     PHRASE   INSTR   MACRO
  FILES
```

**Buttons, checked by Joey pressing each one:** A = SDL A, B = SDL B, X = SDL X,
Y = SDL Y, C = right stick click, Z = left stick click. ROCKNIX's device-tree
labels for A/B and X/Y are the wrong way around: don't trust them.

Different from GENMDDJ, because Furnace is:

- Hold B, tap C twice on a note: OFF (Furnace needs it to end a note).
- SONG: A + Start removes a row, C + Start repeats it, for all channels. A
  pattern number can't be empty, so cutting there only copies.
- MACRO instead of TABLE: B adds steps, B twice sets the loop, B + C ends it.
- FILES: renaming and deleting are left out. Names are for new files only.

Good to know:

- ROCKNIX's quit shortcut (L1+Select+Start) force-closes a program 5 seconds
  after asking it to stop, so "save before quitting?" can't be relied on.
  Furnace backs up unsaved changes every 30 seconds to
  `/storage/.config/furnace/backups`.

**Next:** WAVE and samples (F6), a groove page, HELP and OPTIONS (key repeat),
changing every value in a block at once.
