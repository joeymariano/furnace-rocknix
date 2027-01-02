"""Gives every test an ARC-D of its own, and shows what was on its screen if it fails."""

import os
import shutil
import subprocess
import tempfile
import time

import pytest

from arcd import SOURCE, Arc

DEMO_SONG = SOURCE + "/tools/rocknix/demo-song/holoDoppelganger.fur"  # Genesis: F1-F6, S1-S3, NO
PICTURES = os.environ.get("ARC_PICTURES", "/out")


@pytest.fixture(scope="session")
def screen(tmp_path_factory, worker_id):
    """A pretend screen for each group of tests that runs at the same time."""
    number = ":" + str(100 + int(worker_id.removeprefix("gw") or 0) if worker_id != "master" else 100)
    folder = tmp_path_factory.mktemp("screen")
    command = ["Xvfb", number, "-screen", "0", "640x480x24", "-fbdir", str(folder), "-nocursor"]
    program = subprocess.Popen(command, stderr=subprocess.DEVNULL)
    framebuffer = folder / "Xvfb_screen0"
    while not framebuffer.exists():
        time.sleep(0.05)
    time.sleep(0.3)
    yield number, str(framebuffer)
    program.kill()


@pytest.fixture
def start(screen, request):
    """For tests that want other settings: start(settings={...})"""
    running = []
    # not pytest's own folder: FILES shows its name, and that has words of the test in it
    folder = tempfile.mkdtemp(prefix="arc-")

    def start_one(song=DEMO_SONG, settings=(), environment=()):
        """Starts Furnace with a copy of a song."""
        os.mkdir(folder + "/songs")
        arc = Arc(folder, screen, shutil.copy(song, folder + "/songs"), settings, environment)
        running.append(arc)
        return arc

    yield start_one
    for arc in running:
        if getattr(request.node, "failed", False):
            _show(arc, request.node.name)
        arc.close()
    shutil.rmtree(folder)


@pytest.fixture
def arc(start):
    """Furnace on SONG, with a copy of the demo song open."""
    return start().wait_for_start()


def _show(arc, name):
    """The screen of a failed test: as text below the error, and as a picture."""
    print("\n--- on the screen ---")
    print("\n".join(arc.screen().lines()))
    print("running" if arc.is_running() else "Furnace isn't running anymore")
    picture = f"{PICTURES}/{name}.png".replace("[", "-").replace("]", "")
    command = ["import", "-display", arc.screen_number, "-window", "root", picture]
    subprocess.run(command, check=False)


def pytest_configure(config):
    """The marks that tests can have."""
    config.addinivalue_line("markers", "long: takes about half a minute")


def pytest_collection_modifyitems(items):
    """The long ones first, so the others fill the time beside them."""
    items.sort(key=lambda item: item.get_closest_marker("long") is None)


@pytest.hookimpl(hookwrapper=True)
def pytest_runtest_makereport(item):
    """Remembers that a test failed, for the cleanup above."""
    result = (yield).get_result()
    if result.when == "call" and result.failed:
        item.failed = True
