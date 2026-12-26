#!/usr/bin/env python3
"""Makes the "Creative" folder in the ROCKNIX menu: every music tool in one list.

Runs on the ARC-D, with the menu (EmulationStation) stopped: it writes its
settings when it closes. The tools stay in their console's folder, so their
saves stay where they are; Creative only holds links to them, and .launch.sh
opens each one with its own console's emulator. (ROCKNIX's own collections
can't do this: they always come last in the menu.) Tools that aren't on the card
are skipped. Safe to run again.
"""
import os
import xml.etree.ElementTree as ET

ROMS = "/storage/roms"
CREATIVE = f"{ROMS}/creative"
ALL_SYSTEMS = "/usr/config/emulationstation/es_systems.cfg"
OWN_SYSTEMS = "/storage/.config/emulationstation/es_systems_creative.cfg"  # added to ROCKNIX's own list
SYSTEM_CFG = "/storage/.config/system/configs/system.cfg"

# file, name in the menu, emulator core if not the usual one
TOOLS = [
    ("ports/Furnace.sh", "Furnace", None),
    ("ports/ChipNomad.sh", "ChipNomad (AY)", None),
    ("genesis/genmddj-v0_29-5d2c07c.bin", "GENMDDJ 0.29", None),
    ("genesis/genmddj-ym3438.bin", "GENMDDJ YM3438", None),
    ("genesis/genmddj-timingfix.bin", "GENMDDJ timing fix", None),
    ("genesis/genmddj-sched.bin", "GENMDDJ sched", None),
    ("genesis/genmddj-sched-ym3438.bin", "GENMDDJ sched YM3438", None),
    ("mastersystem/SMSGGDJ.sms", "SMSGGDJ (Master System)", None),
    ("gamegear/SMSGGDJ.gg", "SMSGGDJ (Game Gear)", None),
    ("snes/SNDJ.sfc", "SNDJ (Super Nintendo)", None),
    ("snes/Mario Paint (Joystick Hack) [a1].smc", "Mario Paint", None),
    ("gb/lsdj9_2_L.gb", "LSDJ 9.2", None),
    ("gb/lsdj-myKits.gb", "LSDJ 9.2 my kits", None),
    ("gb/Nanoloop Music Generator (E) (!).gb", "Nanoloop", None),
    ("gb/muddygb11.gb", "MuddyGB", None),
    ("gb/music box 1.3 tracker.gb", "Music Box 1.3", None),
    ("gb/nanosynth.gb", "Nanosynth", None),
    ("gbc/Pocket Music (Europe) (En,Fr,De,Es,It).gbc", "Pocket Music (GBC)", None),
    ("gba/Pocket Music (Europe) (En,Fr,De,Es,It).gba", "Pocket Music (GBA)", None),
    ("nes/neilBaldwin-pulsar(use-Nestopia).nes", "Pulsar (NES)", "nestopia"),
    ("nes/neilBaldwin-ntrq_NTSC.nes", "NTRQ (NES)", None),
    ("nes/neilBaldwin-pr8.nes", "PR8 drums (NES)", None),
    ("nes/neilBaldwin-cajoNES+.nes", "cajoNES+ (NES)", None),
    ("nes/RISA Tracker.nes", "RISA (NES)", "fceumm"),  # 64 KB of save memory
    ("nes/BNGR Groovebox.nes", "BNGR groovebox (NES)", None),
]
FIRST_IN_MENU = "0"  # the menu is sorted by manufacturer

# An automatic save state could bring back an older song memory than the
# tracker's own save.
ROM_SETTINGS = {"autosave": "0", "rewind": "0", "runahead": "0"}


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
        settings = {} if system == "ports" else dict(ROM_SETTINGS)
        settings["emulator"], usual_core = usual[system]
        settings["core"] = core or usual_core
        for key, value in settings.items():
            wanted[f'{system}["{rom}"].{key}'] = value
    with open(SYSTEM_CFG, encoding="utf-8") as file:
        lines = [line for line in file.read().splitlines() if line.split("=", 1)[0] not in wanted]
    write(SYSTEM_CFG, "\n".join(lines + [f"{key}={value}" for key, value in wanted.items()]) + "\n")


def link_tools(tools):
    os.makedirs(CREATIVE, exist_ok=True)
    for name in os.listdir(CREATIVE):
        if os.path.islink(f"{CREATIVE}/{name}"):
            os.remove(f"{CREATIVE}/{name}")
    for file, name, _ in tools:
        os.symlink(f"../{file}", f"{CREATIVE}/{name}{os.path.splitext(file)[1]}")


def add_to_menu(tools):
    endings = sorted({os.path.splitext(file)[1] for file, _, _ in tools})
    system = {
        "name": "creative",
        "fullname": "Creative",
        "manufacturer": FIRST_IN_MENU,
        "release": "2026",
        "hardware": "system",
        "path": CREATIVE,
        "extension": " ".join(endings),
        "command": f'{CREATIVE}/.launch.sh %ROM% --controllers="%CONTROLLERSCONFIG%"',
        "platform": "creative",
        "theme": "creative",
    }
    root = ET.Element("systemList")
    entry = ET.SubElement(root, "system")
    for key, value in system.items():
        ET.SubElement(entry, key).text = value
    ET.indent(root, "\t")
    write(OWN_SYSTEMS, '<?xml version="1.0"?>\n' + ET.tostring(root, encoding="unicode") + "\n")


here = [tool for tool in TOOLS if os.path.exists(f"{ROMS}/{tool[0]}")]
set_emulators(here)
link_tools(here)
add_to_menu(here)
print(f"{len(here)} of {len(TOOLS)} tools are in Creative")
