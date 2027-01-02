# The ARC-D tracker interface

**Built and in use: see Status at the end.** The sections before it are the original design.

Joey's decision: on the RG ARC-D, Furnace gets completely new full-screen pages that look and work like **GENMDDJ**. **Buttons come from GENMDDJ** (the ARC-D is a Sega pad); **polish comes from LSDJ**. Furnace's engine, song files and undo stay underneath.

Why now: the touch chip doesn't answer in ROCKNIX or with Anbernic's own kernel and drivers (see CLAUDE.md), so everything must work with buttons.

## Look

- 640x480 is GENMDDJ's 320x240 doubled: a grid of 40x30 characters, 16 px each, sharp pixels.
- GENMDDJ's font and page layouts (MIT license, Sebastian Tomczak: keep the notice).
- From LSDJ: row numbers shaded every 4 rows, shaded value columns, a side strip that is always there (play state, tempo, what each channel plays, screen map).
- Dracula colors, or one of GENMDDJ's 8 palettes (OPTIONS > COLORS).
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
- With a block marked, change every value in it at once (LSDJ: A + D-pad; here B + D-pad, so B copies when it's let go).
- Quick-mark a whole column, then everything, by tapping again: A + B, B, B.
- Screens follow the cursor: from a pattern number to that pattern, from a note to its instrument.
- Help on the page itself: the bottom line explains the field under the cursor.

## How it's built

- Own files in `src/gui/`, with short hooks in `gui.cpp`. A setting turns it on; with it on, Furnace's normal screens can't be reached at all (Joey, 2026-12-26).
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
| `src/gui/arcPages.cpp` | INSTR, MACRO, and what all pages made of fields share |
| `src/gui/arcProject.cpp` | PROJECT: name, speed, size, and the song's chips with their menus. A new console or chip is a line in `chipChoices` |
| `src/gui/arcFiles.cpp` | FILES: the list of files, songs (open, save, delete...), backups, WAV and VGM |
| `src/gui/arcSoundFiles.cpp` | OPEN and SAVE on INSTR, SAMPLE and WAVE |
| `src/gui/arcMenus.cpp` | menus over a page: closing Furnace, Furnace's warnings and errors, WAV progress. Up/down, B chooses, A goes back |
| `src/gui/arcSounds.cpp` | SAMPLE, WAVE |
| `src/gui/arcTools.cpp` | GROOVE, HELP, OPTIONS, SCOPE |
| `src/gui/arcOther.cpp` | OPTIONS > OTHER: levels, registers, memory, stats, messages. A new view is a line in `arcOtherView` and a function that draws it |
| `src/gui/arcOutput.cpp` | OPTIONS > OUTPUT and BT QUALITY, through `sound-output.sh` |
| `src/gui/arcWatch.cpp` | The sound log: a line a second in `watch.csv` beside `furnace.cfg`, while the song plays or buttons are pressed |
| `src/gui/gamepad.cpp` | Which button does what |
| `src/gui/arcFont.h` | GENMDDJ's font |

A new page: add it to `ArcPages`, give it a line in `arcPageSpec`, and return its
fields from `arcFields()`. Moving, changing and hints then work by themselves.

On in builds with `-DARCD=ON`, otherwise off; saved as `arcTracker` in
`furnace.cfg`. Nothing leads to Furnace's normal screens anymore (Joey, 2026-12-26: they
shouldn't be on the device).

**Buttons, checked by Joey pressing each one:** A = SDL A, B = SDL B, X = SDL X,
Y = SDL Y, C = right stick click, Z = left stick click. ROCKNIX's device-tree
labels for A/B and X/Y are the wrong way around: don't trust them.

Different from GENMDDJ, because Furnace is:

- Hold B, tap C twice on a note: OFF (Furnace needs it to end a note).
- SONG: a pattern number can't be empty, so B + C puts the next unused, empty
  pattern there, and a block can't be cut. A + Start takes out the block or number
  and closes up those channels (GENMDDJ only closes gaps that are already empty);
  C + Start inserts what was copied and moves those channels down. Empty patterns
  fill what that leaves open at the end of the song. Without a block, A + Start
  deletes the whole row (Joey, 2027-01-01).
- L2 and R2 only work on SONG, PHRASE, INSTR, MACRO and SAMPLE: Furnace can't undo
  the rest, and would undo the last note instead.
- MACRO instead of TABLE: B adds steps, B twice sets or removes the loop, B + C ends it.
  B twice on the last step loops all of it: Joey's first arpeggio (2026-12-27) looped only
  its last step, which sounds like no loop.
- GROOVE: the first column is the song's own speed, which Furnace treats as a
  groove. Only the last groove can be removed: effect 09 counts on the numbers.
- Samples play on FM6. KIT on SAMPLE puts every sample on its own note from C-4 up.
- INSTR: the type (FM, PSG, SAMPLE...) is a field: only what the song's chips can play.
  Switching keeps the other types' settings. SAMPLE MAP gives every note its own
  sample and pitch. Wavetable types (Virtual Boy, Game Boy...) choose their wave there,
  or step by step in MACRO's WAV column.
- INSTR: numbers count up, 0 is the least (Joey, 2026-12-29). The chip counts TL, SL and
  the Game Boy's fade backwards: only the page turns them around, songs keep the chip's
  numbers. A new kind of instrument needs the same (`isBackwards` in `byteField`).
- WAVE works, but the Genesis chips don't use wavetables. FILES > NEW asks which
  console the song is for.
- FILES: SAVE AS and RENAME (gone from 2026-12-27 to 2027-01-01). DELETE is for songs only, and
  asks first (Joey, 2026-12-29). An open song that's deleted stays open, as not saved.

Good to know:

- ROCKNIX's quit shortcut (L1+Select+Start) force-closes a program 5 seconds
  after asking it to stop, so "save before quitting?" can't be relied on.
  Furnace backs up unsaved changes every 30 seconds to
  `/storage/.config/furnace/backups`: FILES > BACKUPS.
- OPTIONS are written to `furnace.cfg` when leaving the page, for the same reason.
- Exporting a WAV takes about half as long as the song.

## Not possible on the ARC-D yet

Furnace can do these, but no page has them:

- **Song:** chips other than the Genesis, Game Boy, NES and Virtual Boy ones, a chip's
  own settings, several songs in one file (subsongs), comments, compatibility flags
- **Mixing:** master volume and patchbay, channel names, order of single channels
- **Editing:** find/replace, pattern manager, interpolate/expand/collapse
- **Sound:** banks of instruments, instrument delete, macros made from an
  envelope or LFO, macros other than volume/arpeggio/pitch/noise, sample
  resize/resample/filter/draw
- **Export:** ROM, S98, text, command stream
- **Watching:** X-Y scope, spectrum, tuner
- **The program:** most settings, presets, debug, music player, command
  stream player, CV

**Added 2026-12-26, tested on the ARC-D with the pretend controller:**

- OPEN and SAVE on INSTR, SAMPLE and WAVE (`arcSoundFiles.cpp`). OPEN puts a file over
  the one you're on, so whatever uses its number gets the new sound. The list starts
  on the file opened or saved last, so B, B reloads it. SAVE writes to `instruments/`,
  `samples/` or `waves/` beside the songs, under the sound's own name, and asks before
  replacing a file. Waves have no undo, so OPEN asks there too.
- `install.sh --sounds` copies Furnace's Genesis instruments and its wavetables, and
  Joey's from Deflemask.
- B + D-pad skips what does nothing: effects and instruments that don't fit the
  channel (PHRASE), SSG 00-07 and DT 07 (INSTR).
- Layout: every page uses rows 2-27 and columns 1-32 (`pageX`, `pageWidth`,
  `pageBottom`), so the space above and below is the same.
- FM CHIP: YMFM is light, NUKED exact but heavy. Switching stops the song. WAV exports
  always use NUKED.
- Automatic backups wait for a pause in the button presses, and show a bar while they run.
- OTHER, OUTPUT, BT QUALITY and SOUND LOG in OPTIONS.

**Measured on the ARC-D** (tools in `test/`; buffer 4096, speaker, a song playing during
constant edits on INSTR): the sound took up to 23% of its time with YMFM and up to 91%
with NUKED, and the screen slowed to 25-75 ms an update with NUKED. Neither broke up.
A whole song (131 s) takes 10 s to work out with YMFM, 67 s with NUKED.

**Chips on PROJECT, 2026-12-26, tested on the ARC-D with the pretend controller:**

- Joey's idea: no page of its own, but squeezed into PROJECT. The settings became two
  columns; below them, a row per chip (up to 12) with volume and panning. Every chip
  starts at 100% (Joey).
- B on a chip: CHANGE, MOVE UP, MOVE DOWN, REMOVE. ADD: a console or a single chip.
  REMOVE beside it lists the chips (Joey wanted both in plain sight).
- There is no undo for chips, in Furnace either: what loses notes asks first, and older
  undo steps are dropped, because they'd land in the wrong channels.
- Furnace only renews its patchbay when a chip is added; `arcChipsChanged` does it always.
- INSTR: the Game Boy's envelope with a picture. MACRO: pulse width or noise for each
  console; VOL only shows for a Game Boy sound when VOLUME BY is MACRO.
- NEW on INSTR makes a SAMPLE instrument on the NES's sample channel.
- FM operators in Joey's order: TL, MUL, DT, then the envelope (AR, DR, SL, D2R, RR) on
  a shaded band, RS, AM, SSG.
- LEVELS shows the NES's triangle as loud even when it's silent.

**Not tested yet:** OUTPUT and BT QUALITY with real headphones, and the sound over Bluetooth
while editing (what Joey heard breaking up; that was with NUKED and a buffer of 2048).

**Added 2026-12-27, from Joey's first afternoon with it, tested on the ARC-D with the
pretend controller:**

- MACRO: copy, cut, paste and blocks; the loop fix above; a line that shows the loop.
- SAMPLE: a cursor in the waveform and a part for the tools (since 2026-12-29: tool first).
- Whole columns and everything can be marked on SONG, PHRASE and MACRO.
- FILES: SAVE AS instead of RENAME.

**Added 2026-12-29, tested on the ARC-D with the pretend controller:** deleting letters and marked text in
names; B, B on IN for a new instrument; values that count up; SAMPLE's tools before its
waveform; changing a whole block.

**Added 2027-01-01, tested on the Mac with the test suite, and tried on the ARC-D:**

- SONG: A + Start deletes the row. PHRASE: +FX behind the last effect adds a column. B only
  adds it when it's let go, because B + C there removes one.
- The bottom line scrolls when it's longer than 38 characters: 5 seconds wait, to the end,
  5 seconds wait, start over (Joey). Put the most important thing first.
- No secret presses (Joey): every page's bottom line lists all its buttons, its own first and
  then the ones that work everywhere. HELP's list of buttons scrolls, and has them all.
- FILES: RENAME is back, next to SAVE AS.
- PSG, from Joey's "preview doesn't work well", each measured by listening to the output:
  - The chip has one noise mode for everyone, and a sound without NOI steps keeps the last
    one. New instruments on NO start with NOI 3. Older ones need a step of their own.
  - NOI 0 and 1 only listen to C, C# and D; 2 and 3 have every pitch, and use S3's.
  - Changing a macro step plays the note again (if LISTEN is on): a short sound was over.
    Holding the D-pad there still goes at full speed on the ARC-D, with half a core.
  - INSTR and MACRO play a noise instrument on NO, wherever the cursor is, and with the note
    under PHRASE's cursor if that's one of its own. Else C-4.
  - B never puts in an instrument that doesn't fit the channel, if there's one that does.

**Next:** find logical places for the list above with Joey; delete
instruments. Joey's favorites for later
(2026-12-26): GENMDDJ's Live mode and Echo.
