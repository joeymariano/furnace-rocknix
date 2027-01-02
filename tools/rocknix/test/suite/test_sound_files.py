"""Opening and saving instruments, samples and waves."""

import os
import shutil
import wave as wav_file

import numpy
import pytest

from arcd import SOURCE


@pytest.fixture
def sounds(arc):
    """Some files beside the songs, in the folders that OPEN looks in."""
    for kind in ["instruments", "samples", "waves"]:
        os.mkdir(f"{arc.songs_folder}/{kind}")
    bass = SOURCE + "/instruments/OPN/bass"
    shutil.copy(f"{bass}/{sorted(i for i in os.listdir(bass) if i.endswith('.fui'))[0]}", f"{arc.songs_folder}/instruments/0-bass.fui")
    with wav_file.open(f"{arc.songs_folder}/samples/0-beep.wav", "wb") as file:
        file.setnchannels(1)
        file.setsampwidth(2)
        file.setframerate(16000)
        beep = numpy.sin(numpy.arange(8000) * 2 * numpy.pi * 440 / 16000) * 20000
        file.writeframes(beep.astype("<i2").tobytes())
    return arc


def open_first(arc, page, button):
    """To the list, and the first file in it."""
    arc.go(page)
    arc.find(button)
    arc.press("B")
    assert arc.shows("0-")
    arc.find_choice(next(i for i in ("0-BASS.FUI", "0-BEEP.WAV") if arc.shows(i, 0.2)))


def made_by_furnace(arc, folder):
    """What's in one of the folders beside the songs."""
    return sorted(os.listdir(f"{arc.songs_folder}/{folder}"))


# --- instruments ---


def test_open_an_instrument_over_this_one(sounds):
    """The number stays, so everything that uses it gets the new sound. L2 takes it back."""
    arc = sounds
    arc.go("PHRASE")
    arc.go("INSTR")
    number, name, levels = arc.number(), arc.values("INST")[1], arc.values("TL")
    open_first(arc, "INSTR", "OPEN")
    assert f"OPEN OVER {number}" in arc.title()
    with arc.holding("B"):
        assert arc.hear(seconds=0.4)
    assert arc.number() == number
    assert arc.values("TL") != levels
    arc.press("L2")
    assert arc.values("TL") == levels and arc.values("INST")[1] == name


def test_go_back_without_opening(sounds):
    arc = sounds
    arc.go("INSTR")
    levels = arc.values("TL")
    arc.find("OPEN")
    arc.press("B C+B")
    assert arc.title().startswith("INSTR")
    assert arc.values("TL") == levels


def test_save_an_instrument_and_open_it_again(sounds):
    arc = sounds
    arc.go("PHRASE")
    arc.go("INSTR")
    levels, name = arc.values("TL"), arc.values("INST")[1]
    arc.find("SAVE")
    arc.press("B")
    assert arc.says("SAVED: ")
    assert len(made_by_furnace(arc, "instruments")) == 2
    # the same name again: asks
    arc.press("B")
    assert arc.says("REPLACE ")
    arc.press("L")
    # over a new one
    arc.find("NEW")
    arc.press("B")
    assert arc.values("TL") != levels
    arc.find("OPEN")
    arc.press("B")
    assert arc.picked().startswith(name[:8].upper())  # the one that was just saved
    arc.press("B")
    assert arc.values("TL") == levels


def test_opening_a_kit_again_adds_no_samples(sounds):
    """A kit's file has its samples in it. The song already has those."""

    def last_sample():
        """The number of the song's last sample."""
        arc.go("SAMPLE")
        arc.press("A+R*20")
        return arc.number()

    arc = sounds
    before = last_sample()
    arc.find("KIT")
    arc.press("B")
    arc.go("INSTR")
    arc.find("SAVE")
    arc.press("B")
    assert arc.says("SAVED: DRUM KIT")
    arc.find("OPEN")
    arc.press("B")
    assert arc.picked() == "DRUM KIT.FUI"
    arc.press("B")
    assert arc.says("OPENED")
    assert last_sample() == before


# --- samples ---


def test_add_a_sample(sounds):
    arc = sounds
    arc.go("SAMPLE")
    arc.press("A+R*20")
    last = int(arc.number(), 16)
    open_first(arc, "SAMPLE", "ADD")
    assert "ADD ONE" in arc.title()
    arc.press("B")
    assert arc.says("ADDED   B: LISTEN")
    assert int(arc.number(), 16) == last + 1
    assert arc.value("END") == "8000"
    assert arc.hear_b()


def test_open_a_sample_over_this_one(sounds):
    """L2 brings back the old sound, and its name."""
    arc = sounds
    arc.go("SAMPLE")
    name, end = arc.values("SMP")[1], arc.value("END")
    open_first(arc, "SAMPLE", "OPEN")
    arc.press("B")
    assert arc.says("OPENED   L2: UNDO")
    assert arc.value("END") == "8000" and arc.values("SMP")[:2] != ["00", name]
    assert arc.values("SMP")[0] == "00"
    arc.press("L2")
    assert arc.value("END") == end and arc.values("SMP")[1] == name


def test_save_a_sample(sounds):
    arc = sounds
    arc.go("SAMPLE")
    arc.find("SAVE")
    arc.press("B")
    assert arc.says("SAVED: ")
    new = next(i for i in made_by_furnace(arc, "samples") if i != "0-beep.wav")
    with wav_file.open(f"{arc.songs_folder}/samples/{new}") as file:
        assert file.getnframes() == int(arc.value("END"))


def test_a_broken_file(sounds):
    """Says so, and nothing changes."""
    arc = sounds
    open(f"{arc.songs_folder}/samples/0-beep.wav", "w").write("this isn't a sound")
    arc.go("SAMPLE")
    end = arc.value("END")
    open_first(arc, "SAMPLE", "OPEN")
    arc.press("B")
    assert arc.says("COULD NOT OPEN IT")
    arc.press("C+B")
    assert arc.value("END") == end


# --- waves ---


def test_save_and_open_a_wave(arc):
    """There's no undo for waves, so opening over one asks."""
    arc.new_song("GAME BOY")
    arc.go("WAVE")
    arc.press("B D*2 L*12 B+U*9")
    arc.find("SAVE")
    arc.press("B")
    assert arc.says("SAVED: WAVE-000")
    arc.press("D L*40 B+D*9")
    assert arc.number() == "0"
    arc.find("OPEN")
    arc.press("B")
    assert arc.picked() == "WAVE-000.FUW"
    arc.press("B")
    assert arc.says("REPLACE YOUR WAVE? B: SURE")
    arc.press("B")
    assert arc.says("OPENED")
    arc.press("D L*40")
    assert arc.number() == "9"
