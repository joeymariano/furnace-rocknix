# furnace-rocknix: Furnace for the RG ARC-D

Joey's fork of [Furnace](https://github.com/tildearrow/furnace), the chiptune tracker, for the **Anbernic RG ARC-D** running **ROCKNIX**. Started 2026-12-25 from an older project, furnace-pocketTerm35, after that device broke.

**Main goal: LSDJ-style note entry on the gamepad** (no keyboard on this device). **The ARC-D is a Sega control pad layout (A B C / X Y Z), so model the controls mostly on GENMDDJ**, the adaptation of LSDJ for a Sega pad (Joey, 2026-12-25). Where the two differ, GENMDDJ wins. Every button: `tools/rocknix/genmddj-controls.md`; keep it, the HELP page and the hints on screen in step.

- Work on branch **`main`** (called `rgarcd` until 2026-12-27). Remotes: `origin` (github.com/joeymariano/furnace-rocknix, **public**, a GitHub fork of Furnace; push only when Joey asks), `upstream` (tildearrow/furnace). The repo is called **furnace-rocknix** (Joey, 2026-12-25; the folder was `furnace-rgarcd` before). The GitHub repo is the old furnace-pocketTerm35, renamed on 2026-12-27; that project's last version is commit `a525fc11f` in this history.
- **Names say rocknix, not pocketterm** (Joey, 2026-12-25): files, code, settings and notes.
- **The old themes are gone** (Joey, 2026-12-26): the PocketTerm look, later called "ROCKNIX mode", was removed from the code, and nothing on the device leads to Furnace's normal or Android screens. Those are part of Furnace itself and stay in its files, untouched, so that updates merge easily. Deleted on 2026-12-27, because they're only about the normal Furnace: `android`, `doc`, `res/docpdf`, `res/releaseReadme`, `scripts/release-*.sh`, `.github`, `CONTRIBUTING.md`, `TODO.md`. If a merge brings them back or complains about them, delete them again. The old theme lives on in this repo's history up to `fd163c21b`.

## Device facts

- RK3566 (4x Cortex-A55, much slower than the Pi 5), 2 GB RAM, 4" 640 x 480 touchscreen (touch is dead, see below), D-pad, six face buttons, no analog sticks
- ROCKNIX: Linux with the Sway compositor. Runs from the SD card; no compiler on it. **Joey wants to keep ROCKNIX and the games on it.** Android was wiped, and no backup was found on the Mac
- Ports live in `/storage/roms/ports`
- SSH: `root@RK3566.local`, key auth works. The address changes (192.168.1.174 on 2026-12-26); `dns-sd -B _ssh._tcp` or `arp -an` finds it. **Never use `paste` there: on ROCKNIX it uploads its input to dpaste.com**
- Buttons: ROCKNIX's InputPlumber shows them to programs as a DualSense gamepad. The raw device is `rg_arc_joypad` in ROCKNIX's `gamecontrollerdb.txt` (face buttons C and Z are mapped to the stick clicks)
- **Touch is dead (2026-12-25), most likely hardware.** It worked earlier in Anbernic's own Linux. Now neither possible chip (Goodix 0x14, Hynitron 0x1a; i2c-2, reset gpio4-6, interrupt gpio4-9) answers in ROCKNIX, nor with Anbernic's own kernel and drivers started from a card, nor while squeezing the case. Power and signal voltages match Anbernic's setup. Left to check: the touch cable inside. **The buttons must be able to do everything:** see `tools/rocknix/tracker-interface.md`
- **Sound delay:** `audioRate=48000` (ROCKNIX's rate) with `audioBufSize=2048` plays clean, even `jazzFusion.fur` (2 chips, 24 channels). Set to 4096 (85 ms) on 2026-12-26 after Joey heard it break up over Bluetooth while editing FM. At Furnace's usual 44100, 2048 gives 51 gaps in 6 s and needs 4096. 1024 still slips a few times. `pw-top` does NOT show these dropouts; record the output and count silent gaps instead. The sound thread uses about half a core
- **Joey's headphones** (WF-C710N, Bluetooth): SBC-XQ has the shortest delay (155 ms as counted by PipeWire; SBC 168, AAC 204). Chosen with `pactl set-card-profile bluez_card.<address> a2dp-sink-sbc_xq`; ROCKNIX remembers it
- ROCKNIX has an on-screen touch keyboard (`wvkbd-mobintl`, setting `rocknix.touchscreen-keyboard.enabled`, off); not tried with Furnace
- Songs: `/storage/roms/furnace-songs` (copy of Joey's `~/Documents/Furnace`). Settings: `/storage/.config/furnace/furnace.cfg`, log: `/storage/roms/ports/furnace/run.log`
- **F button** (left of the volume) is the F1 key of the "InputPlumber Keyboard", not a gamepad button. Furnace asks about closing, RetroArch opens its menu (Close Content), the Music Player and PICO-8 close (`tools/rocknix/autostart/f-button-exits.sh`)
- **Startup scripts:** `tools/rocknix/autostart/` is copied to `/storage/.config/autostart/`, which ROCKNIX runs at every start. `fix-music-player.sh` corrects ROCKNIX's own `start_gmu.sh`, which can't open albums. Album lists for the Music Player need an `#EXTINF` line per song, or it skips them
- ROCKNIX's menu music plays everything in `roms/music`. Turned off (2026-12-25) with `audio.bgmusic` = false in `es_settings.cfg` (the one in `system.cfg` alone does nothing)
- **Creative**: a folder at the top of each console's list with that console's music tools (Joey, 2026-12-26: per console, not one folder for everything). Made by `tools/rocknix/creative/creative-folders.py`: its table lists the tools, how to run it is at the top. The trackers' saves are in there too. It also gives them the Select button, which RetroArch otherwise keeps. ChipNomad is in Ports
- **Second card** (ext4, "GAMES", `/storage/games-external`): PlayStation games, and a backup of every song (`tools/rocknix/backup-songs.sh`; Furnace runs it after each save through `FURNACE_AFTER_SAVE`, set in `Furnace.sh`. Joey, 2026-12-25: only when saving, no checking in between). ROCKNIX joins both cards into one game list with `system.automount=1`, `system.merged.storage=1`; keep `system.merged.device=internal`, so songs and saves stay on the first card
- **Touch lines to probe** (Joey solders): SDA GPIO4_B4, SCL GPIO4_B5, reset GPIO4_A6, interrupt GPIO4_B1, all 1.8 V (VCCIO6, `vcc1v8_dvp`). All four sit high; an i2c-2 scan finds nothing. ROCKNIX does see an ARC-D, not an ARC-S
- Bluetooth is ROCKNIX's own, switched on 2026-12-25 (`controllers.bluetooth.enabled=1`); sound moves to headphones when they connect

## Build

`tools/rocknix/build.sh` builds on the Mac in a Debian container (Docker through Colima, which needs this folder mounted writable: `colima start --cpu 6 --memory 4 --mount ~/Documents/code/furnace-rocknix:w`). The Mac has 8 GB RAM, so don't give Colima more than 4. Result: `build-rocknix/furnace`. Then `ARC_HOST=root@RK3566.local tools/rocknix/install.sh` copies it over (`--songs` for the songs too); it starts from Ports > Furnace.

**Test suite** (Joey, 2027-01-01): `tools/rocknix/test/test.sh` runs Furnace on the Mac with a pretend screen and buttons, silent: about 200 tests in two minutes. Run it after every build (building and testing on the Mac needs no permission; the ARC-D waits for Joey's "build"). The tests are in `tools/rocknix/test/suite/`, a file per page (`test_buttons.py` has what works everywhere); how to write one is at the top of `arcd.py`. Every note from Joey gets a test, which should fail on the version before (`PROGRAM=...`).

**Tests on the ARC-D** (`tools/rocknix/test/`): `press.sh` presses buttons on the ARC-D and fetches pictures, `overload-test.sh` edits without a pause while a song plays, `fm-speed-test.sh` compares the FM chips, `watch-report.py` sums up the sound log.

## Status and next steps

The GENMDDJ-style interface has all twelve pages: see the Status section of `tools/rocknix/tracker-interface.md` for the screen map, the code, and what isn't possible on the ARC-D yet.

1. Joey to try the buttons and pages by hand.
2. Find logical places for what's still missing. Joey wants it all to work with buttons eventually. Furnace's normal screens and the old themes stay off the device (Joey, 2026-12-26).

## Ground rules

- **Every change goes behind a setting** (`arcTracker`, on in builds with `-DARCD=ON`) that is **off by default**. With it off, stock Furnace must behave exactly as before.
- **Keep the diff small and isolated** so upstream merges stay painless. Add code rather than rewriting existing code. Prefer new files or clearly fenced blocks.
- **Always write human-readable code**: clear names, simple control flow, short comments explaining *why*. Readable beats clever or terse, in C++ and scripts alike. Follow best practices, especially **DRY** (no copy-paste; factor out shared code) and **KISS** (simplest thing that works).
- **Comment every function** (Joey, 2026-12-26: "neat, human readable and very commented"): what it's for or why, not what the code already says.
- **Comment often inside functions too** (Joey, 2026-12-27: "frequent comments are important"): one line above each step of a longer function, saying what the step is for.
- **No secret presses** (Joey, 2027-01-01): every button that does something is on HELP (`buttonHelp`), in the page's bottom line (`buttons` in `arcPageSpec`) and in README.md. The bottom line scrolls when it's longer than 38 characters, so put what matters most first. `test_screen.py` checks HELP: add new buttons there too.
- The pages draw on their own grid (`ArcCanvas` in `arcTracker.h`), not with Dear ImGui's widgets.
- Furnace is GPL. Keep license headers intact; new files get the same header.
- **Before moving on to the next area, show Joey a screenshot or describe the change.** Joey judges it on the real device.

## Dev practices

- **Branches:** All our work goes on the **`main`** branch. To update: `git fetch upstream`, then merge `upstream/master` into `main`.
- **Small commits, one logical change each** (e.g. "ARC-D: remove the old theme", then "ARC-D: comment every function"), so a bad change can be found and reverted alone.
- **Isolate our code:** it lives in our own files (`src/gui/arc*.cpp`, `gamepad.cpp`). Furnace's files get only short hooks: about 30 lines in `gui.cpp`, and declarations in `gui.h`. `git diff 13ca531e0 -- src` shows all of it (that's the Furnace version we're on).
- **Named constants, not magic numbers:** e.g. `arcNoteCount` defined once, used everywhere.
- **Check every change both ways:** with `arcTracker` **off**, Furnace looks and behaves as always; with it **on**, check it on the device.
- **Comment the why:** e.g. `// it would be hidden`.
- **Back up songs from day one.**
- **README.md is ours** (Joey, 2026-12-27), with a manual of all twelve screens. When a merge complains about it, keep ours. When a page changes, update it and its picture in `tools/rocknix/screenshots/`.

## Where things live

- What each `arc*.cpp` file does: the top of `src/gui/arcTracker.cpp`
- What Furnace knows about our pages: `src/gui/gui.h` (search "ARC-D pages"), grouped by file
- Its settings: `furnace.cfg` on the device; `arc...` ones are ours
- Bundled third-party code lives in `extern/`. Don't modify it for this project.
