#!/usr/bin/env python3
"""Puts the music tools of each console in a "Creative" folder of its own, at the
top of that console's list in the ROCKNIX menu.

Runs on the ARC-D, with the menu (EmulationStation) stopped: it writes its
settings when it closes. Moves each tool with its saves; settings and save
states go by file name, so they still fit. Tools that aren't on the card are
skipped. Safe to run again, also after adding a tool to the console's folder.
"""
import glob
import os
import xml.etree.ElementTree as ET

ROMS = "/storage/roms"
FOLDER = "Creative"
ALL_SYSTEMS = "/usr/config/emulationstation/es_systems.cfg"
MENU_SETTINGS = "/storage/.config/emulationstation/es_settings.cfg"
SYSTEM_CFG = "/storage/.config/system/configs/system.cfg"

# file, name in the menu (None: keep the one it has), emulator core if not the
# usual one. Not Ports: that list is only Furnace and ChipNomad.
TOOLS = [
    ("genesis/genmddj-v0_29-5d2c07c.bin", None, None),
    ("genesis/genmddj-v0_29-5d2c07c-kitless.bin", None, None),
    ("genesis/genmddj-ym3438.bin", None, None),
    ("genesis/genmddj-timingfix.bin", None, None),
    ("genesis/genmddj-sched.bin", None, None),
    ("genesis/genmddj-sched-ym3438.bin", None, None),
    ("mastersystem/SMSGGDJ.sms", "SMSGGDJ", None),
    ("gamegear/SMSGGDJ.gg", "SMSGGDJ", None),
    ("snes/SNDJ.sfc", "SNDJ", None),
    ("snes/Mario Paint (Joystick Hack) [a1].smc", "Mario Paint", None),
    ("gb/LSDJ_1_4.GB", "LSDJ 1.4.0", None),
    ("gb/LSDJ_FULL.GB", "LSDJ 3.1.9", None),
    ("gb/LSDJ_3_6_8.gb", "LSDJ 3.6.8", None),
    ("gb/lsdj.gb", "LSDJ 3.9.2", None),
    ("gb/lsdj3_9_9.gb", "LSDJ 3.9.9", None),
    ("gb/LSDJ_4_0_4_patched.gb", "LSDJ 4.0.4 patched", None),
    ("gb/lsdj_4_4_0_patched_w_rapman.gb", "LSDJ 4.4.0 rapman", None),
    ("gb/lsdj_4_4_0_patched_w_rapman_alien3.gb", "LSDJ 4.4.0 rapman alien3", None),
    ("gb/lsdj (2).gb", "LSDJ 4.5.4", None),
    ("gb/lsdj9_2_L.gb", "LSDJ 9.2", None),
    ("gb/lsdj9_2_L (2).gb", "LSDJ 9.2 second copy", None),
    ("gb/lsdj-myKits.gb", "LSDJ 9.2 my kits", None),
    ("gb/Nanoloop Music Generator (E) (!).gb", "Nanoloop", None),
    ("gb/muddygb11.gb", "MuddyGB", None),
    ("gb/music box 1.3 tracker.gb", "Music Box 1.3", None),
    ("gb/nanosynth.gb", "Nanosynth", None),
    ("gbc/Pocket Music (Europe) (En,Fr,De,Es,It).gbc", "Pocket Music", None),
    ("gba/Pocket Music (Europe) (En,Fr,De,Es,It).gba", "Pocket Music", None),
    ("nes/neilBaldwin-pulsar(use-Nestopia).nes", "Pulsar", "nestopia"),
    ("nes/neilBaldwin-ntrq_NTSC.nes", "NTRQ", None),
    ("nes/neilBaldwin-ntrq_PAL.nes", "NTRQ (PAL)", None),
    ("nes/neilBaldwin-pr8.nes", "PR8 drums", None),
    ("nes/neilBaldwin-cajoNES+.nes", "cajoNES+", None),
    ("nes/neilBaldwin-neilBaldwin-cajoNES.nes", "cajoNES", None),
    ("nes/neilBaldwin-SMMM.nes", "SMMM", None),
    ("nes/RISA Tracker.nes", "RISA", "fceumm"),  # 64 KB of save memory
    ("nes/BNGR Groovebox.nes", "BNGR groovebox", None),
]
# An automatic save state could bring back an older song memory than the
# tracker's own save.
ROM_SETTINGS = {"autosave": "0", "rewind": "0", "runahead": "0"}

# RetroArch keeps Select for its own shortcuts (Select + Start even closes it),
# but trackers change pages and play with it. F still opens RetroArch's menu.
RETROARCH = "/storage/.config/retroarch/config"
CORE_FOLDERS = {
    "fceumm": "FCEUmm",
    "gambatte": "Gambatte",
    "gearsystem": "Gearsystem",
    "mgba": "mGBA",
    "nestopia": "Nestopia",
    "snes9x": "Snes9x",
}
NO_SHORTCUTS = {
    "input_enable_hotkey_btn": "nul",
    "input_menu_toggle_btn": "nul",
    "input_menu_toggle_gamepad_combo": "0",
    "input_exit_emulator_btn": "nul",
    "input_fps_toggle_btn": "nul",
    "input_save_state_btn": "nul",
    "input_load_state_btn": "nul",
}


def write(path, text):
    """In one step, so a power cut never leaves half a file."""
    with open(path + ".new", "w", encoding="utf-8") as file:
        file.write(text)
        file.flush()
        os.fsync(file.fileno())
    os.replace(path + ".new", path)


def usual_emulators():
    """For each console: the emulator and core that ROCKNIX uses."""
    usual = {}
    for system in ET.parse(ALL_SYSTEMS).getroot().iter("system"):
        for emulator in system.iter("emulator"):
            for core in emulator.iter("core"):
                if core.get("default") == "true":
                    usual[system.findtext("name")] = (emulator.get("name"), core.text)
    return usual


def set_emulators(tools):
    usual = usual_emulators()
    wanted = {}
    for file, _, core in tools:
        system, rom = file.split("/", 1)
        settings = dict(ROM_SETTINGS)
        settings["emulator"], usual_core = usual[system]
        settings["core"] = core or usual_core
        for key, value in settings.items():
            wanted[f'{system}["{rom}"].{key}'] = value
    with open(SYSTEM_CFG, encoding="utf-8") as file:
        lines = [line for line in file.read().splitlines() if line.split("=", 1)[0] not in wanted]
    write(SYSTEM_CFG, "\n".join(lines + [f"{key}={value}" for key, value in wanted.items()]) + "\n")


def free_select(tools):
    usual = usual_emulators()
    for file, _, core in tools:
        system, rom = file.split("/", 1)
        folder = CORE_FOLDERS.get(core or usual[system][1])
        if folder is None:
            continue  # not RetroArch, or GENMDDJ: no Select on a Sega pad
        os.makedirs(f"{RETROARCH}/{folder}", exist_ok=True)
        path = f"{RETROARCH}/{folder}/{os.path.splitext(rom)[0]}.cfg"
        lines = []
        if os.path.exists(path):
            with open(path, encoding="utf-8") as old:
                lines = [line for line in old.read().splitlines()
                         if line.split("=")[0].strip() not in NO_SHORTCUTS]
        lines += [f'{key} = "{value}"' for key, value in NO_SHORTCUTS.items()]
        write(path, "\n".join(lines) + "\n")


def move(file):
    """The tool and its saves (tool.srm, tool.sav...) go to its console's folder."""
    system, rom = file.split("/", 1)
    folder = f"{ROMS}/{system}/{FOLDER}"
    os.makedirs(folder, exist_ok=True)
    name = os.path.splitext(rom)[0]
    for path in [f"{ROMS}/{file}"] + glob.glob(f"{ROMS}/{system}/{glob.escape(name)}.s[ra][mv]"):
        new = f"{folder}/{os.path.basename(path)}"
        if not os.path.lexists(path):
            continue
        if os.path.lexists(new):
            print(f"left alone, there is already one in {FOLDER}: {path}")
            continue
        os.rename(path, new)


def write_xml(path, root):
    ET.indent(root, "\t")
    write(path, '<?xml version="1.0"?>\n' + ET.tostring(root, encoding="unicode") + "\n")


def name_tools(tools):
    for system in sorted({file.split("/")[0] for file, _, _ in tools}):
        path = f"{ROMS}/{system}/gamelist.xml"
        root = ET.parse(path).getroot() if os.path.exists(path) else ET.Element("gameList")
        games = {game.findtext("path"): game for game in root.iter("game")}
        for file, name, _ in tools:
            if file.split("/")[0] != system:
                continue
            rom = file.split("/", 1)[1]
            new = f"./{FOLDER}/{rom}"
            game = games.get(new)
            if game is None:
                game = games.get(f"./{rom}")
            if game is None:
                game = ET.SubElement(root, "game")
                ET.SubElement(game, "path")
            game.find("path").text = new
            if name:
                title = game.find("name")
                if title is None:
                    title = ET.SubElement(game, "name")
                title.text = name
        write_xml(path, root)


def show_folders_first():
    root = ET.parse(MENU_SETTINGS).getroot()
    wanted = {"ShowFoldersFirst": ("bool", "true"), "FolderViewMode": ("string", "always")}
    for item in list(root):
        if item.get("name") in wanted:
            root.remove(item)
    for name, (kind, value) in wanted.items():
        ET.SubElement(root, kind, name=name, value=value)
    write_xml(MENU_SETTINGS, root)


def is_here(file):
    system, rom = file.split("/", 1)
    return os.path.exists(f"{ROMS}/{file}") or os.path.exists(f"{ROMS}/{system}/{FOLDER}/{rom}")


here = [tool for tool in TOOLS if is_here(tool[0])]
for file, _, _ in here:
    move(file)
name_tools(here)
set_emulators(here)
free_select(here)
show_folders_first()
print(f"{len(here)} of {len(TOOLS)} tools are in a {FOLDER} folder")
