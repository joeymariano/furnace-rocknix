# furnace-rocknix: Furnace for the RG ARC-D

Joey's fork of [Furnace](https://github.com/tildearrow/furnace), the chiptune tracker, for the **Anbernic RG ARC-D** running **ROCKNIX**. Started 2026-12-25 from an older project, furnace-pocketTerm35, after that device broke.

**Main goal: LSDJ-style note entry on the gamepad** (no keyboard on this device). **The ARC-D is a Sega control pad layout (A B C / X Y Z), so model the controls mostly on GENMDDJ**, the adaptation of LSDJ for a Sega pad (Joey, 2026-12-25). Where the two differ, GENMDDJ wins. Every button: `tools/rocknix/genmddj-controls.md`; keep it, the HELP page and the hints on screen in step.

- Work on branch **`rgarcd`**. Remotes: `pocketterm35` (the old project), `upstream` (tildearrow/furnace). The repo is called **furnace-rocknix** (Joey, 2026-12-25; the folder was `furnace-rgarcd` before). It isn't on GitHub yet: Joey has to create it there first. **Keep furnace-pocketTerm35**, that project stays.
- **Names say rocknix, not pocketterm** (Joey, 2026-12-25): files, code, settings and notes were renamed. The touch layouts carried over from the older project are "ROCKNIX mode" (`rocknixMode`, `src/gui/rocknix.cpp`, `-DROCKNIX=ON`). When merging from the older project, rename what comes in.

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

**Tests** (`tools/rocknix/test/`): `press.sh` presses buttons on the ARC-D and fetches pictures, `overload-test.sh` edits without a pause while a song plays, `fm-speed-test.sh` compares the FM chips, `watch-report.py` sums up the sound log.

## Status and next steps

The GENMDDJ-style interface has all twelve pages: see the Status section of `tools/rocknix/tracker-interface.md` for the screen map, the code, and what isn't possible on the ARC-D yet.

1. Joey to try the buttons and pages by hand.
2. Find logical places for what's still missing. Joey wants it all to work with buttons eventually. Furnace's normal screens and the old themes stay off the device (Joey, 2026-12-26).
3. Later: remove the other themes and the old touch screens here, and streamline (Joey, 2026-12-25).

## Design goal of the touch screens: comfy, space-filling UI

These are the older project's screens. Nothing on the ARC-D leads to them anymore, and their code is still to be removed. The button-driven pages have their own notes in `tools/rocknix/tracker-interface.md`.

The aim is for the UI to feel **comfy**: use the whole screen, with big, easy-to-hit controls and readable text, and no wasted empty space next to cramped controls.

- **Fill the available space.** Controls stretch to the edges of their area, not sit at their minimum size with empty space beside them.
- **Responsive over hard-coded.** Sizes come from the screen or the area they're in (e.g. a share of `canvasH`, or the available width split evenly), not fixed pixel counts. Named constants for the shares.
- **Nothing cut off.** Rows that don't fit wrap to a new line instead of running off the right edge.
- **Minimum tap size = a nav button.** No button may be smaller than a button in the left play strip (`mobileControlsButtonSize`, about 62×58px on the device): that's about the size of a finger. ImGui's own tiny controls (tab bar scroll arrows, combo arrows, `-`/`+` steppers) count too.
- **Consistent grid.** Related buttons share one size and line up: every toolbar (instrument/wave/sample lists, Orders, Song's file buttons) is 4 per row (`mobileMenuColumns`); the `>` menu's scene buttons are 3 per row and share the whole menu height (`mobileMenuSceneColumns`, `mobileMenuSceneTabHeight`).
- **The `>` menu is only buttons:** no lists or other information in it. Each list sits on top of its own screen (instruments on Ins, waves on Wave, samples on Sample): big toolbar, then every item underneath, the list as tall as its items, the editor below, the whole screen scrolls. Every scene tab closes the menu.
- **Scene button order** (ROCKNIX, `rocknixSceneButtons` in `rocknix.cpp`): Song, Channels, Chips / Orders, Pattern, Ins / Sample, Wave, Mixer / Other.
- **Text size:** pattern editor 26px (`patFontSize=26`, a device setting); mobile menu buttons 26px (in `rocknix.cpp`). Furnace's ImGui (1.92) renders any font size crisply via `ImGui::PushFont(NULL,size)`.
- Furnace's global "UI scaling" setting did **not** give a good result on the device; prefer targeted, responsive layout changes.

## Ground rules

- **Every change goes behind a setting** (e.g. "ROCKNIX mode") that is **off by default**. With it off, stock Furnace must behave exactly as before.
- **Keep the diff small and isolated** so upstream merges stay painless. Add code rather than rewriting existing code. Prefer new files or clearly fenced blocks.
- **Always write human-readable code**: clear names, simple control flow, short comments explaining *why*. Readable beats clever or terse, in C++ and scripts alike. Follow best practices, especially **DRY** (no copy-paste; factor out shared code) and **KISS** (simplest thing that works).
- Furnace uses **Dear ImGui**. Work with its layout system, don't fight it.
- Reuse the existing mobile/touch code paths where they fit (`mobileUI` flag in `src/gui/gui.h`, used mostly in `gui.cpp`, `pattern.cpp`, `piano.cpp`, `settings.cpp`, `dataList.cpp`).
- Furnace is GPL. Keep license headers intact; new files get the same header.
- **Before moving on to the next area, show Joey a screenshot or describe the change.** She judges it on the real device.

## Dev practices

- **Branches:** `master` mirrors upstream Furnace untouched. All our work goes on the **`rgarcd`** branch. To update: merge upstream into `master`, then `master` into `rgarcd`.
- **Small commits, one logical change each** (e.g. "Add ROCKNIX mode setting", then "Enlarge play/edit buttons in ROCKNIX mode"), so a bad change can be found and reverted alone.
- **Isolate our code:** put most of it in our own files (e.g. `src/gui/rocknix.cpp`). Upstream files get only a short hook like `if (rocknixMode) ...`.
- **Named constants, not magic numbers:** e.g. `rocknixButtonHeight` defined once, used everywhere.
- **Check every change both ways:** with ROCKNIX mode **off**, stock Furnace looks and behaves the same; with it **on**, check it on the device.
- **Comment the why:** e.g. `// 640px wide: 4 operators side by side don't fit`.
- **Back up songs from day one.**

## Where things live

- Play/edit controls: `src/gui/editControls.cpp` (`FurnaceGUI::drawEditControls`), layout chosen by `settings.controlLayout`
- Instrument editor: `src/gui/insEdit.cpp` is only the shell. The per-chip editors are in `src/gui/insEdit/`
  - FM editor (YM2612 and other FM chips): `src/gui/insEdit/insTabFM.cpp`, layout chosen by `settings.fmLayout`
  - Macro editor: `src/gui/insEdit/insMacroEdit.cpp`, layout chosen by `settings.macroLayout`
- Settings struct and defaults: `src/gui/gui.h` (search `controlLayout`). Settings UI: `src/gui/settings.cpp`
- Bundled third-party code lives in `extern/`. Don't modify it for this project.
