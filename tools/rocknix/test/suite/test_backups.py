"""Nothing gets lost: Furnace's own backups, and the copy on the second card."""

import os
import shutil
import subprocess
import time

import pytest

from arcd import SOURCE

SONG = "holoDoppelganger.fur"


def backups(arc):
    """The names of Furnace's own backup files."""
    folder = os.path.dirname(arc.settings_file) + "/backups"
    return sorted(os.listdir(folder)) if os.path.exists(folder) else []


@pytest.mark.long
def test_unsaved_changes_are_backed_up(start):
    """By itself, once no button is down. The song's own file stays as it is."""
    arc = start(settings={"backupInterval": 10}).wait_for_start()  # seconds: the shortest there is
    before = open(f"{arc.songs_folder}/{SONG}", "rb").read()
    with arc.holding("B"):
        arc.press("R")
        time.sleep(11)
        assert backups(arc) == []  # it would be in the way
    changed = arc.row(0)
    assert arc.wait_for(lambda _: len(backups(arc)) == 1, 3)
    assert open(f"{arc.songs_folder}/{SONG}", "rb").read() == before

    # pull the plug, start again, and get it back
    time.sleep(0.5)
    arc.close()
    arc.run(f"{arc.songs_folder}/{SONG}").wait_for_start()
    assert arc.row(0) != changed
    arc.files("BACKUPS")
    assert arc.title().startswith("BACKUPS")
    arc.press("B A")  # A: Furnace warns not to count on backups
    assert "NOT SAVED YET" in arc.title()  # it never writes over the song by itself
    arc.go("SONG")
    assert arc.row(0) == changed


def test_list_of_backups(arc):
    """The newest first, with when it was made."""
    folder = os.path.dirname(arc.settings_file) + "/backups"
    os.makedirs(folder, exist_ok=True)
    for when in ["20261224-090000", "20261226-171400", "20261225-120000"]:
        shutil.copy(f"{arc.songs_folder}/{SONG}", f"{folder}/mysong-{when}.fur")
    arc.files("BACKUPS")
    arc.settle()
    shown = [line.split()[0] for line in arc.screen().lines() if "MYSONG" in line]
    assert shown == ["12-26", "12-25", "12-24"]
    assert arc.picked().startswith("12-26 17:14 MYSONG")


# --- backup-songs.sh ---


def run_backup_script(folder, has_second_card):
    """The real script, with another place for its folders, and a pretend check for the card."""
    tools = folder / "tools"
    tools.mkdir(exist_ok=True)
    (tools / "mountpoint").write_text("#!/bin/sh\nexit " + ("0" if has_second_card else "1"))
    (tools / "mountpoint").chmod(0o755)
    script = open(SOURCE + "/tools/rocknix/backup-songs.sh").read()
    script = script.replace("/storage", str(folder)).replace("/tmp/furnace-backup.lock", f"{folder}/lock")
    environment = dict(os.environ, HOME=str(folder), PATH=f"{tools}:{os.environ['PATH']}")
    subprocess.run(["bash", "-c", script], env=environment, check=True)


def test_copy_on_the_second_card(tmp_path):
    """Keeps the version before, and never deletes anything."""
    songs = tmp_path / "roms/furnace-songs"
    songs.mkdir(parents=True)
    (tmp_path / ".config/furnace/backups").mkdir(parents=True)
    (tmp_path / "games-external").mkdir()
    copies = tmp_path / "games-external/furnace-backup/songs"
    (songs / "one.fur").write_text("first")
    (songs / "two.fur").write_text("other")
    run_backup_script(tmp_path, has_second_card=True)
    assert (copies / "one.fur").read_text() == "first"

    (songs / "one.fur").write_text("second version")
    (songs / "two.fur").unlink()
    run_backup_script(tmp_path, has_second_card=True)
    assert (copies / "one.fur").read_text() == "second version"
    assert (copies / "one.fur.previous").read_text() == "first"
    assert (copies / "two.fur").read_text() == "other"


def test_without_a_second_card(tmp_path):
    (tmp_path / "games-external").mkdir()
    run_backup_script(tmp_path, has_second_card=False)
    assert os.listdir(tmp_path / "games-external") == []
