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

## Status

**Step 1 is built and installed (2026-12-25):** SONG and PHRASE pages, the side
strip, moving, placing, changing, cutting, cloning, undo/redo (L2/R2),
mute/solo/clear (X/Y/Z), play/stop. Code: `src/gui/arcTracker.cpp` (pages),
`src/gui/gamepad.cpp` (buttons), `src/gui/arcFont.h` (font). On in builds with
`-DARCD=ON`, otherwise off; saved as `arcTracker` in `furnace.cfg`. F1 on a
keyboard switches to Furnace's normal screens and back.

Tested with a pretend controller and screenshots, and by recording a song
playing (no gaps). Still to check: Joey's own hands on the real buttons.

**Next: FILES (open, save, new).** Until then a song can only be opened or
named with a keyboard. It matters more than expected:

- ROCKNIX's quit shortcut (L1+Select+Start) force-closes a program 5 seconds
  after asking it to stop, so "save before quitting?" can't be relied on.
- Furnace backs up unsaved changes every 30 seconds to
  `/storage/.config/furnace/backups`.

A new song has no instruments yet, so notes play Furnace's built-in FM sound
until the INSTR page exists.
