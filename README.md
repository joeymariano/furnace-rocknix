# furnace-rocknix

> [!IMPORTANT]
> **This is still in development, and the code is still being reviewed.** Expect bugs and changes, and keep backups of your songs.
>
> Most of the code for this version was written with Claude, an AI assistant, directed and tested by Joey. Joey is reviewing the code now.

**Furnace, the chiptune tracker, rebuilt to work with nothing but buttons on the Anbernic RG ARC-D.**

![the SONG screen, playing](tools/rocknix/screenshots/song.png)

The RG ARC-D is a small game handheld with a Sega-style pad: a D-pad, six face buttons (A B C / X Y Z) and Start. This version of Furnace replaces the whole mouse-and-keyboard interface with twelve full-screen pages made for that pad. You can write a Genesis song on it from the first note to the exported file without touching a computer.

This is a personal project. It's not made or supported by the Furnace team, so please don't report its bugs to them.

- [What it's built on](#what-its-built-on)
- [What's different from Furnace](#whats-different-from-furnace)
- [Manual](#manual)
- [Building and installing](#building-and-installing)
- [Still to do and clean up](#still-to-do-and-clean-up)
- [License and credits](#license-and-credits)

---

## What it's built on

| | What comes from it |
|---|---|
| [Furnace](https://github.com/tildearrow/furnace) by tildearrow and contributors (dev260) | Everything under the hood: the sound chips, playback, song files, undo and export |
| [GENMDDJ](https://github.com/little-scale/genmddj) by Sebastian Tomczak (little-scale) | The model for the buttons and the look, and the font. It's an LSDJ-style tracker for the real Sega Genesis |
| [LSDJ](https://www.littlesounddj.com) by Johan Kotlinski | The ideas behind the polish: quick keys, a side strip that's always there, help on the bottom line. No code: LSDJ is closed source |
| [ROCKNIX](https://rocknix.org) | The Linux system on the handheld |

## What's different from Furnace

- **A new interface.** Twelve pages on a grid of 40 x 30 characters take the place of Furnace's windows.
- **Buttons do everything.** No mouse, keyboard or touchscreen needed.
- **One channel at a time.** SONG shows all channels; PHRASE shows one channel's pattern, large enough to read on a 4-inch screen.
- **Only what works.** Changing an effect skips the numbers that do nothing on that channel, and the instrument list skips what the channel can't play.
- **Four consoles to start from:** Genesis, Game Boy, NES and Virtual Boy, and you can mix their chips in one song. Furnace itself has many more; songs that use them still open and play.
- **Set up for a small, slow device:** a lighter FM emulation to choose, a sound buffer that suits it, and backups that wait until you're not pressing anything.
- **Bluetooth earbuds** and their sound quality can be chosen inside the tracker.

Songs are ordinary Furnace `.fur` files. They open in this version and in Furnace on a computer, both ways, as long as that Furnace is recent enough.

---

## Manual

### The idea

The button you're **already holding** decides what the next one does:

- **B** is the thing under the cursor: put it in, change it, hear it
- **A** moves within a page: channels, instruments, blocks
- **C** is the project: other pages, paste, play from here
- **Start** plays and stops

The bottom line always says what you can do where the cursor is.

### Moving between pages

Hold **C** and press the D-pad. The small map at the bottom right shows where you are:

```
PROJECT   GROOVE   HELP     OPTIONS
SONG      PHRASE   INSTR    MACRO
FILES     SCOPE    SAMPLE   WAVE
```

### Buttons that work everywhere

"Hold B, tap C" means just that: B first, and keep it down.

| Buttons | What they do |
|---|---|
| D-pad | Move the cursor |
| B | Put in the last value, hear a note or instrument, press a button on the page |
| Hold B + left/right | Change by 1 (a note: one semitone) |
| Hold B + up/down | Change by 16 (a note: one octave) |
| Hold C + D-pad | Go to another page |
| Start | Play or stop. On SONG, from the row you're on |
| Hold C, tap B | Play from here. On FILES: the menu |
| X / Y / Z | Mute / solo / everything on |
| L2 / R2 | Undo / redo, on SONG, PHRASE, INSTR, MACRO and SAMPLE |
| In a name | Hold B: left/right picks a letter, up/down changes it, and tapping C deletes it. To delete more: hold A and tap B, mark with left/right (B again with A held: all of it), then A |
| F (left of the volume) | Close Furnace: save first, don't save, or keep working |
| L1 + Select + Start | ROCKNIX's own: forces Furnace to close, without saving |

There are no secret presses: the line at the bottom of every page lists all its buttons. If it doesn't fit, it waits 5 seconds and scrolls. HELP has them all in one list.

### Your first notes

1. On SONG, hold **C** and press **right** to go to PHRASE.
2. Hold **C** and press **right** again for INSTR. Move to **NEW** and press **B** to make an instrument. Go back with **C + left**.
3. Press **B** on an empty row to put in a note. Hold **B** and use the D-pad to change its pitch.
4. Press **Start** to hear it.
5. Go to FILES (from PHRASE: **C + left**, then **C + down**). Hold **C** and tap **B** for the menu, then choose **SAVE**.

---

### SONG

![SONG](tools/rocknix/screenshots/song.png)

The whole song. Each column is a channel (F1-F6 are FM, S1-S3 are the square waves, NO is noise). Each row is a step in the song, and the number says which pattern that channel plays there.

| Buttons | What they do |
|---|---|
| Hold A + left/right, up/down | Next channel, 16 rows |
| Hold B, tap C | A new, empty pattern here |
| B, B | Clone this pattern, to change the copy |
| Hold B, tap A | Copy |
| C, C | Paste |
| Hold A, tap B | Mark a block: the D-pad stretches it, B copies, C cancels |
| Hold A, tap B, B | Mark the whole column, then left/right adds more. B once more: everything |
| Hold B in a block | The D-pad changes every number in it: left/right by 1, up/down by 16 |
| Hold A, tap Start | Delete this row in every channel. With a block marked: only that, and close the gap in those channels |
| Hold C, tap Start | Insert what you copied and move the rest down |

### PHRASE

![PHRASE](tools/rocknix/screenshots/phrase.png)

One channel's pattern: note, instrument (IN), volume (VO) and effects (FX). An effect is two numbers: which effect, and how much. HELP lists them.

| Buttons | What they do |
|---|---|
| Hold A + left/right | The same row in the next channel |
| Hold A + up/down | The pattern before or after this one in the song |
| Hold B, tap C | Cut. On a note, tap C twice: OFF, which ends the note |
| Hold B, tap A / C, C | Copy / paste |
| B on +FX, right of the last effect | Add another FX column to this channel, up to 8. Hold B and tap C there to remove the last one |
| B, B on an instrument (IN) | A new instrument of the kind this channel plays, and go to INSTR to shape it |
| Hold A, tap B | Mark a block. B copies it, A cuts it, C cancels |
| Hold B in a block | The D-pad changes everything in its first column. With a whole phrase marked, that transposes the notes: left/right a semitone, up/down an octave |
| Hold A, tap B, B | Mark the whole column, then left/right adds more. B once more: everything |

### INSTR

![INSTR](tools/rocknix/screenshots/instr.png)

The instrument. What's on this page depends on its type, which you can change below the number.

For **FM**: ALG is how the four operators are connected, with a drawing of it, and FB is how much operator 1 feeds back into itself. The pink operators are the ones you hear; the others shape their sound. Then a column for each operator:

| | |
|---|---|
| TL | Level: 00 is silent, 7F is loudest |
| MUL, DT | Multiply the pitch, detune it |
| AR, DR, SL, D2R, RR | The envelope, on the shaded band: attack, decay, sustain level, fade while held, release. The drawings show the result |
| RS, AM, SSG | Faster envelopes on high notes, let the LFO change the level, repeating envelope shapes |

Numbers on this page always count up: 0 is the least. The chip itself counts TL and SL the other way around, and so do effects 12 to 15 and 51 in PHRASE, and most lists of FM sounds.

- **Game Boy** instruments have their own envelope here. Other simple sounds are shaped on MACRO.
- **SAMPLE** instruments play a sample, or a different one on every note (SAMPLE MAP).
- **OPEN** puts an instrument file over the one you're on, so everything that uses it gets the new sound. **CLONE** first to keep both.

### MACRO

![MACRO](tools/rocknix/screenshots/macro.png)

What an instrument does by itself while a note plays, step by step: volume (VOL), arpeggio in semitones (ARP), pitch in tiny steps (PIT), and depending on the chip, noise (NOI), pulse width (DUT) or wave (WAV).

| Buttons | What they do |
|---|---|
| B | Add steps |
| B, B | Loop from here, or no loop. On the last step: loop all of it |
| Hold B, tap C | End before this step |
| Hold B, tap A / C, C | Copy / paste, also into another column or instrument |
| Hold A, tap B | Mark a block, as in PHRASE. Cutting takes the steps out |
| Hold B in a block | The D-pad changes every step in its first column |

The green arrow is where the loop starts, and the line below it shows how far it goes.

**ARP or PIT?** Both change the pitch. ARP goes in whole semitones, so 12 is an octave: for chords and jumps. PIT is the fine one, where 128 is one semitone: for vibrato, slides and drums that drop.

**NOI** on the Genesis (and other consoles with the same PSG chip) is which noise the NO channel makes:

| | |
|---|---|
| 0, 1 | Buzz, noise. Only three pitches, on the notes C, C# and D |
| 2, 3 | Buzz, noise. Every pitch, from a rumble to a hiss. They take over the pitch of S3, so keep that one silent meanwhile |

Without any NOI step, a sound keeps the noise of the one before it. New instruments made on NO start with a 3; give older ones a step of their own if their noise keeps changing.

### PROJECT

![PROJECT](tools/rocknix/screenshots/project.png)

The song's name and author, its speed (ticks per row: lower is faster) and tempo, how many rows a pattern has, and how many make a beat.

**CHIPS** are the sound chips in the song. ADD puts in a whole console or a single chip, REMOVE takes one out, and B on a chip lets you change or move it. Each has its own volume and panning. Chip changes can't be undone, so anything that would lose notes asks first.

### GROOVE

![GROOVE](tools/rocknix/screenshots/groove.png)

Rows that aren't all the same length. Each number is how many ticks a row lasts, over and over: 8 and 4 swing, 6 and 6 don't. The first column is the song's own speed. Others can be switched to in the middle of a song with effect 09.

### HELP

![HELP](tools/rocknix/screenshots/help.png)

Every effect that works on the channel you came from. Press **B** to put one in your pattern. Hold **A** and press **right** for a list of the buttons; up and down go through it.

### FILES

![FILES](tools/rocknix/screenshots/files.png)

Your songs. Hold **C** and tap **B** for the menu:

| | |
|---|---|
| OPEN, SAVE, SAVE AS | SAVE AS keeps the file you have, and goes on in a new one with another name |
| RENAME | Change the file's name. The song's own name is on PROJECT |
| NEW | An empty song. It asks for which console |
| WAV | Export to listen to |
| VGM | Export for real chips and VGM players |
| BACKUPS | Find lost work: unsaved changes are backed up by themselves |
| DELETE | Delete the song under the cursor. It asks first, because L2 can't bring it back. With a second card, the copy in its `furnace-backup` folder stays |

### SCOPE

![SCOPE](tools/rocknix/screenshots/scope.png)

What every channel sounds like, live. X mutes the channel with the frame, Y solos it, Z turns everything back on.

### SAMPLE

![SAMPLE](tools/rocknix/screenshots/sample.png)

Recorded sounds, such as drums. ADD brings in a file as a new sample; OPEN puts a file over this one.

TRIM keeps only a part of the sample; LOUDER, REVERSE, FADE IN and FADE OUT change a part, or all of it:

1. Press **B** on the tool. The cursor goes into the waveform.
2. Left/right to where it starts (faster with **A** held), then **B**.
3. Left/right to where it ends, then **B**: done. **L2** undoes it.

**Start** plays the part you have so far, and **C** backs out at any point. Pressing **B** straight through does the whole sample.

To play it in a song: **INSTR** makes an instrument from this sample, and **KIT** makes a drum kit from all of them, one on each note from C-4 up. On the Genesis, samples play on channel F6.

### WAVE

![WAVE](tools/rocknix/screenshots/wave.png)

Draw one cycle of a sound, for chips that play waves, such as the Game Boy and the Virtual Boy (the Genesis doesn't). Hold **B** and use the D-pad to draw. Hold **B** and tap **C** for ready-made shapes, another one each time.

### OPTIONS

![OPTIONS](tools/rocknix/screenshots/options.png)

| | |
|---|---|
| COLORS | Dracula, or one of GENMDDJ's palettes |
| KEY DELAY, KEY REPEAT | How soon and how fast a held D-pad repeats |
| LISTEN | Hear notes while putting them in |
| FM CHIP | YMFM is light on the ARC-D, NUKED is exact but heavy. WAV exports always use NUKED |
| OUTPUT, BT QUALITY | Speaker or paired earbuds, and their sound quality |
| SOUND LOG | Writes down how well the ARC-D keeps up, for finding crackles |
| PANIC | Silence a stuck note |
| OTHER | Levels, chip registers, sample memory, stats and Furnace's messages |

---

## Building and installing

There's no ready-made download yet. ROCKNIX has no compiler, so it's built on a computer, inside a container. You need Docker (on a Mac, Colima works) and an RG ARC-D with ROCKNIX and SSH switched on.

```sh
git clone --recursive https://github.com/joeymariano/furnace-rocknix.git
cd furnace-rocknix
tools/rocknix/build.sh
ARC_HOST=root@<address of your ARC-D> tools/rocknix/install.sh
```

Refresh the game list on the ARC-D, then open **Ports > Furnace**.

`tools/rocknix/test/test.sh` tests the build on your computer, with a pretend screen and pretend buttons. It presses its way through every page, reads the words on the screen and listens to the sound.

To build ordinary Furnace for a computer, see [Furnace's own README](https://github.com/tildearrow/furnace#developer-info).

For the code, start with [CLAUDE.md](CLAUDE.md) (the project's notes), [the interface](tools/rocknix/tracker-interface.md) and [the buttons](tools/rocknix/genmddj-controls.md). Nearly all of it is in `src/gui/arc*.cpp` and `src/gui/gamepad.cpp`.

## Still to do and clean up

**Leftovers from Furnace.** Its desktop and phone screens are still in the code, but nothing on the device leads to them. They stay so that new Furnace versions can be merged in easily. Its manual is [in Furnace's own repo](https://github.com/tildearrow/furnace/tree/master/doc), and explains the effects and sound chips in depth.

**Small things that aren't right yet**

- Long effect names are cut off in HELP's list (the whole name is below it), and a long author name on PROJECT runs up to the side strip.
- OPTIONS > OTHER > LEVELS shows the NES's triangle channel as loud even when it's silent.
- Crackles over Bluetooth while editing haven't been tested since the last changes.

**In Furnace, but not on a page yet**

- Starting songs with other chips, and a chip's own settings
- Master volume, patchbay, channel names
- Find and replace, stretching and shrinking patterns
- Deleting instruments
- Macros for single FM operators
- Several songs in one file, comments

**Ideas for later:** GENMDDJ's Live mode and Echo, and changing every value in a block at once.

## License and credits

copyright (C) 2021-2026 tildearrow and contributors.

This is a **changed version** of Furnace, changed since December 2026 (first for another device, then for the RG ARC-D). The changes are under the same license. The history of this repo shows every one of them with its date.

This program is free software; you can redistribute it and/or modify it under the terms of the GNU General Public License as published by the Free Software Foundation; either version 2 of the License, or (at your option) any later version.

This program is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the GNU General Public License for more details.

The full text is in [LICENSE.GPLv2](LICENSE.GPLv2) and [LICENSE.GPLv3](LICENSE.GPLv3). Some parts have licenses of their own: see [LICENSE](LICENSE). The songs in [demos](demos) are not under the GPL: all rights are reserved to their authors, [listed here](demos/README.md).

- **Furnace:** tildearrow and [contributors](https://github.com/tildearrow/furnace/graphs/contributors)
- **Font:** from GENMDDJ, MIT License, © 2026 Sebastian Tomczak (little-scale)
- **This version:** Joey Mariano (nmlstyl)
- **The song in the pictures:** "holo doppelganger" by nmlstyl. It's in [tools/rocknix/demo-song](tools/rocknix/demo-song) to open in Furnace. It is not under the GPL: all rights reserved.
