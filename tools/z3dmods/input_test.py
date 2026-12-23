"""Prove the windowed app's input path with real platform events, away from the player's desktop.

The app runs as `z3dmods play` runs it, on a fresh copy of the player's data, inside a headless
Gamescope session; the picker scenario runs the installed desktop shortcut's Exec line itself. Keys and the mouse go in as XTest events on that session's X server, the
gamepad is an SDL virtual pad inside the app alone, made and driven over its loopback channel
(app/src/test_pad.hpp), and frames come from Gamescope's screenshots. Output: scratch/input-test/<game>/.
"""

from __future__ import annotations

import contextlib
import json
import os
import shlex
import shutil
import signal
import statistics
import subprocess
import threading
import time
import urllib.parse
import urllib.request
from collections.abc import Callable
from dataclasses import replace
from pathlib import Path

from PIL import Image, ImageChops, ImageStat

from z3dmods import (
    app,
    config,
    ctr,
    desktop_container,
    games,
    harness,
    options,
    package,
    picture_shift,
    play,
    shortcut,
    steps,
    symbols,
)
from z3dmods.app_keys import AppKeys
from z3dmods.config import Config
from z3dmods.game_set import GameSet

WIDTH, HEIGHT = 1280, 720
# The scenarios run in a smaller window than WIDTH by HEIGHT.
SMALL = (854, 480)
# A phone held across: 890x412 density-independent points of two pixels each, which SDL takes the display for.
PHONE = (1780, 824)
PHONE_ENV = {"SDL_VIDEO_X11_SCALING_FACTOR": "2"}
# The key the shared setup screen (setup-ui) takes a folder question's answer on: its own, not
# one of the app's tables.
SETUP_UI_CONFIRM = "Return"
# The log channel the app names its touch buttons' places on (app/src/hud.cpp).
ZONES_CHANNEL = "touch-zones"
# The top screen, which the window fits whole.
TOP_SCREEN = (400, 240)
# Every button of an Xbox 360 pad by SDL's gamepad names, which the app's test pad takes.
PAD_BUTTONS = {"a": "a", "b": "b", "x": "x", "y": "y", "lb": "leftshoulder", "rb": "rightshoulder",
               "start": "start", "select": "back", "guide": "guide", "ls": "leftstick", "rs": "rightstick"}
PAD_DPAD = {"up": "dpup", "down": "dpdown", "left": "dpleft", "right": "dpright"}
# File select's second slot, which MM3D's patch has the game draw on the top screen.
MM3D_SLOT_2 = (200, 122)


class Session:
    def __init__(self, out: Path, args: list[str], keys: AppKeys, env: dict[str, str] | None = None,
                 program: str = "z3d", size: tuple[int, int] = (WIDTH, HEIGHT), unpaced: bool = False) -> None:
        """`program` is the one Gamescope starts whose environment names the display: the app,
        or what stands between Gamescope and it. `keys` are the app's bindings. An `unpaced` app
        runs with no frame limit or vsync."""
        self.out = out
        self._keys = keys
        self._size = size
        self._args = args
        self._program = program
        self._unpaced = unpaced
        self._extra_env = env or {}
        self._gamescope: subprocess.Popen | None = None
        self._env: dict[str, str] = {}
        self._shots = 0
        self._log_read = 0

    def __enter__(self) -> Session:
        args = self._args
        env = {k: v for k, v in os.environ.items() if k not in ("WAYLAND_DISPLAY", "DISPLAY")}
        env[config.TEST_PAD_ENV] = "1"
        # Where the touch buttons lie, which Fingers presses by name.
        env["LUCENT_DEBUG"] = ZONES_CHANNEL
        env[config.SILENT_ENV] = "1"
        if self._unpaced:
            env[config.UNPACED_ENV] = "1"
        env.update(self._extra_env)
        self.out.mkdir(parents=True, exist_ok=True)
        log = (self.out / "gamescope.log").open("wb")
        self._gamescope = subprocess.Popen(
            ["gamescope", "--backend", "headless", "-W", str(self._size[0]), "-H", str(self._size[1]), "--", *args],
            env=env, stdout=log, stderr=subprocess.STDOUT, start_new_session=True)
        self._env = self._wait_for_app()
        return self

    def __exit__(self, *exc: object) -> None:
        if self._gamescope and self._gamescope.poll() is None:
            os.killpg(self._gamescope.pid, signal.SIGTERM)
            try:
                self._gamescope.wait(timeout=20)
            except subprocess.TimeoutExpired:
                os.killpg(self._gamescope.pid, signal.SIGKILL)
                self._gamescope.wait()

    def _wait_for_app(self) -> dict[str, str]:
        assert self._gamescope
        deadline = time.monotonic() + 60
        while time.monotonic() < deadline:
            if self._gamescope.poll() is not None:
                raise RuntimeError(f"gamescope exited; see {self.out / 'gamescope.log'}")
            for entry in Path("/proc").iterdir():
                if not entry.name.isdigit():
                    continue
                try:
                    if os.getpgid(int(entry.name)) != self._gamescope.pid or (entry / "exe").resolve().name != self._program:
                        continue
                    items = (entry / "environ").read_bytes().split(b"\0")
                except (ProcessLookupError, FileNotFoundError, PermissionError):
                    continue
                found = dict(item.decode().split("=", 1) for item in items if b"=" in item)
                return {**os.environ, "DISPLAY": found["DISPLAY"],
                        "GAMESCOPE_WAYLAND_DISPLAY": found["GAMESCOPE_WAYLAND_DISPLAY"]}
            time.sleep(0.5)
        raise RuntimeError(f"{self._program} did not start inside gamescope")

    def wait(self, seconds: float) -> None:
        assert self._gamescope
        time.sleep(seconds)
        if self._gamescope.poll() is not None:
            raise RuntimeError(f"gamescope exited; see {self.out / 'gamescope.log'}")

    def expect(self, text: str, seconds: float = 30) -> str:
        """Waits for the app to log a line holding `text` after the last line expected, and
        returns it: the menus log what they are on (app/src/title_picker.cpp, options_menu.cpp)."""
        assert self._gamescope
        log = self.out / "gamescope.log"
        deadline = time.monotonic() + seconds
        while time.monotonic() < deadline:
            data = log.read_bytes()
            while (end := data.find(b"\n", self._log_read)) >= 0:
                line = data[self._log_read:end].decode(errors="replace")
                self._log_read = end + 1
                if text in line:
                    return line
            if self._gamescope.poll() is not None:
                raise RuntimeError(f"gamescope exited; see {log}")
            time.sleep(0.05)
        raise RuntimeError(f"the app did not log {text!r} within {seconds}s; see {log}")

    def logged(self, text: str, seconds: float, start: int = 0) -> tuple[str, int]:
        """Waits for a line holding `text` from byte `start` of the log on, apart from expect's
        place in it; returns the line and the byte after it."""
        assert self._gamescope
        log = self.out / "gamescope.log"
        deadline = time.monotonic() + seconds
        while time.monotonic() < deadline:
            data = log.read_bytes()
            at = data.find(text.encode(), start)
            if at >= 0 and (end := data.find(b"\n", at)) >= 0:
                return data[data.rfind(b"\n", 0, at) + 1:end].decode(errors="replace"), end + 1
            if self._gamescope.poll() is not None:
                raise RuntimeError(f"gamescope exited; see {log}")
            time.sleep(0.05)
        raise RuntimeError(f"the app did not log {text!r} within {seconds}s; see {log}")

    def quiet(self, text: str, seconds: float) -> None:
        """Lets `seconds` pass and refuses a line holding `text` logged in them."""
        self.wait(seconds)
        data = (self.out / "gamescope.log").read_bytes()[self._log_read:].decode(errors="replace")
        if text in data:
            raise RuntimeError(f"the app logged {text!r}; see {self.out / 'gamescope.log'}")

    def shot(self, label: str) -> Path:
        self._shots += 1
        path = self.out / f"{self._shots:02d}-{label}.png"
        subprocess.run(["gamescopectl", "screenshot", str(path)], env=self._env, check=True, timeout=20)
        deadline = time.monotonic() + 10
        while not path.exists() and time.monotonic() < deadline:
            time.sleep(0.2)
        return path

    def press(self, keysyms: list[str], seconds: float = 0.15) -> None:
        """X keys held together for `seconds`, pressed in order."""
        self._keys_down(keysyms, True)
        time.sleep(seconds)
        self._keys_down(list(reversed(keysyms)), False)

    def _keys_down(self, keysyms: list[str], down: bool) -> None:
        for keysym in keysyms:
            subprocess.run(["xdotool", "keydown" if down else "keyup", keysym], env=self._env, check=True)

    def key_held(self, table: str, name: str, down: bool) -> None:
        """The key the app binds to `name` of `table` put down or let go, for a hold that spans steps."""
        self._keys_down(self._keys.keysyms(table, name), down)

    def key(self, table: str, name: str, seconds: float = 0.15) -> None:
        """The key the app binds to `name` of `table` (app_keys.py): menu, name, play, slot, stick
        or window."""
        self.press(self._keys.keysyms(table, name), seconds)

    def type(self, text: str) -> None:
        """Types `text` as the keyboard would, one key event per character."""
        subprocess.run(["xdotool", "type", "--delay", "20", text], env=self._env, check=True)

    def mouse_button(self, verb: str, seconds: float = 0.15) -> None:
        """The mouse button the app binds to the play verb `verb`."""
        button = str(self._keys.mouse_button(verb))
        subprocess.run(["xdotool", "mousedown", button], env=self._env, check=True)
        time.sleep(seconds)
        subprocess.run(["xdotool", "mouseup", button], env=self._env, check=True)

    def mouse_held(self, verb: str, down: bool) -> None:
        """The mouse button the app binds to the play verb `verb` put down or let go."""
        button = str(self._keys.mouse_button(verb))
        subprocess.run(["xdotool", "mousedown" if down else "mouseup", button], env=self._env, check=True)

    def mouse(self, dx: int, dy: int) -> None:
        """The mouse moved by (dx, dy) counts, x right and y down."""
        subprocess.run(["xdotool", "mousemove_relative", "--", str(dx), str(dy)], env=self._env, check=True)

    def window(self) -> tuple[str, int, int]:
        window = subprocess.run(["xdotool", "getactivewindow"], env=self._env, check=True,
                                capture_output=True, text=True).stdout.strip()
        shell = subprocess.run(["xdotool", "getwindowgeometry", "--shell", window], env=self._env,
                               check=True, capture_output=True, text=True).stdout
        geometry = dict(line.split("=", 1) for line in shell.split())
        return window, int(geometry["WIDTH"]), int(geometry["HEIGHT"])

    def click_top(self, x: float, y: float) -> None:
        """A left click at a point of the top screen's 400x240, which the window fits in its
        middle."""
        self.click(*self.top_share(x, y))

    def top_share(self, x: float, y: float) -> tuple[float, float]:
        """The window's shares at a point of the top screen's 400x240."""
        _, width, height = self.window()
        scale = min(width / TOP_SCREEN[0], height / TOP_SCREEN[1])
        return (((width - TOP_SCREEN[0] * scale) / 2 + x * scale) / width,
                ((height - TOP_SCREEN[1] * scale) / 2 + y * scale) / height)

    def click(self, fx: float, fy: float) -> None:
        """A left click at fraction (fx, fy) of the app window."""
        window, width, height = self.window()
        x = round(width * fx)
        y = round(height * fy)
        # SDL reads root coordinates under Gamescope's X server, so the window sits at the origin.
        subprocess.run(["xdotool", "windowmove", window, "0", "0"], env=self._env, check=True)
        subprocess.run(["xdotool", "mousemove", str(x), str(y)], env=self._env, check=True)
        time.sleep(0.1)
        subprocess.run(["xdotool", "mousedown", "1"], env=self._env, check=True)
        time.sleep(0.15)
        subprocess.run(["xdotool", "mouseup", "1"], env=self._env, check=True)


class TestInput:
    """The app's channel for input no real device makes here (app/src/test_pad.hpp)."""

    def __init__(self, session: Session) -> None:
        self._session = session
        self._url = ""

    def _send(self, command: str, **query: str | int) -> None:
        if not self._url:
            line, _ = self._session.logged("test pad: listening on port", 60)
            self._url = f"http://127.0.0.1:{int(line.rsplit(' ', 1)[1])}/"
        url = self._url + command + ("?" + urllib.parse.urlencode(query) if query else "")
        with urllib.request.urlopen(urllib.request.Request(url, method="POST"), timeout=10) as reply:
            reply.read()


class Gamepad(TestInput):
    """The app's test pad, attached on first use: only the app sees it."""

    def __init__(self, session: Session) -> None:
        super().__init__(session)
        self._attached = False

    def _post(self, command: str, **query: str | int) -> None:
        if not self._attached:
            self._attached = True
            self._send("attach")
            _, attached = self._session.logged("test pad: attached", 10)
            self._session.logged("[pad] opened", 10, attached)
        self._send(command, **query)

    def hold(self, name: str, down: bool) -> None:
        self._post("button", name=PAD_BUTTONS[name], down=int(down))

    def button(self, name: str, seconds: float = 0.15) -> None:
        self.hold(name, True)
        time.sleep(seconds)
        self.hold(name, False)

    def dpad(self, direction: str, seconds: float = 0.15) -> None:
        self._post("button", name=PAD_DPAD[direction], down=1)
        time.sleep(seconds)
        self._post("button", name=PAD_DPAD[direction], down=0)

    def steer(self, x: int, y: int) -> None:
        """Left stick, -32768..32767 with y growing downward, left there."""
        self._post("axis", name="leftx", value=x)
        self._post("axis", name="lefty", value=y)

    def stick(self, x: int, y: int, seconds: float) -> None:
        """Left stick, -32768..32767 with y growing downward, held for `seconds`, then centred."""
        for value in ((x, y), (0, 0)):
            self._post("axis", name="leftx", value=value[0])
            self._post("axis", name="lefty", value=value[1])
            if value != (0, 0):
                time.sleep(seconds)

    def lean(self, side: str, x: int, y: int) -> None:
        """The stick of one side, "left" or "right", -32768..32767 with y growing downward, left there."""
        self._post("axis", name=f"{side}x", value=x)
        self._post("axis", name=f"{side}y", value=y)


class Fingers(TestInput):
    """Fingers on the app's window. Places are shares of the window; a touch button is pressed by
    the name the app gives it: a verb, slot<n>, a, b, start or options."""

    # How often a sliding finger reports, in seconds.
    EVERY = 0.016

    def _event(self, phase: str, x: float, y: float, finger: int) -> None:
        self._send("finger", id=finger, phase=phase, x=round(x * 100000), y=round(y * 100000))

    def down(self, x: float, y: float, finger: int = 1) -> None:
        self._event("down", x, y, finger)

    def up(self, x: float, y: float, finger: int = 1) -> None:
        self._event("up", x, y, finger)

    def slide(self, start: tuple[float, float], end: tuple[float, float], seconds: float, finger: int = 1) -> None:
        """A finger that is down moved from `start` to `end`, and left there."""
        steps = max(1, round(seconds / self.EVERY))
        for step in range(1, steps + 1):
            self._event("move", *(a + (b - a) * step / steps for a, b in zip(start, end, strict=True)), finger)
            time.sleep(self.EVERY)

    def drag(self, start: tuple[float, float], end: tuple[float, float], seconds: float = 0.4, finger: int = 1) -> None:
        self.down(*start, finger)
        self.slide(start, end, seconds, finger)
        self.up(*end, finger)

    def tap(self, x: float, y: float, seconds: float = 0.12, finger: int = 1) -> None:
        self.down(x, y, finger)
        time.sleep(seconds)
        self.up(x, y, finger)

    def tap_top(self, x: float, y: float) -> None:
        """A tap at a point of the top screen's 400x240."""
        self.tap(*self._session.top_share(x, y))

    def buttons(self) -> dict[str, tuple[float, float]]:
        """The touch buttons that are up now, and where."""
        log = (self._session.out / "gamescope.log").read_text(errors="replace")
        lines = [line for line in log.splitlines() if "touch zones:" in line]
        places = (entry.partition("=") for entry in (lines[-1].partition("zones:")[2].split() if lines else []))
        return {name: (float(at.split(",")[0]), float(at.split(",")[1])) for name, _, at in places if name}

    def place(self, name: str, seconds: float = 5) -> tuple[float, float]:
        """Where the button `name` is, waited for."""
        deadline = time.monotonic() + seconds
        while (at := self.buttons().get(name)) is None:
            if time.monotonic() > deadline:
                raise RuntimeError(f"no touch button {name}; up are {sorted(self.buttons())}")
            time.sleep(0.1)
        return at

    def press(self, name: str, seconds: float = 0.12, finger: int = 1) -> None:
        self.tap(*self.place(name), seconds, finger)

    def hold(self, name: str, down: bool, finger: int = 1) -> None:
        self._event("down" if down else "up", *self.place(name), finger)


def _oot3d(session: Session, pad: Gamepad) -> None:
    """Single screen: keys reach the file select and the player's File 1; keys, then the pad, move Link."""
    session.wait(20)
    session.shot("title")
    session.key("name", "start")
    session.wait(3)
    session.shot("files")
    session.key("name", "a")
    session.wait(2)
    session.key("name", "a")
    session.wait(10)
    session.shot("house")
    session.key("stick", "left", 1.2)
    session.wait(1)
    session.shot("keys-moved-link")
    pad.stick(32767, 0, 1.2)
    session.wait(1)
    session.shot("pad-moved-link")


OOT3D_BOOT = ["wait:20", "start", "wait:3", "a", "wait:2", "a", "wait:8"]
OOT3D_AMMO = 20
# Inventory.upgrades with a Bomb Bag and a Bullet Bag and room for the sticks and nuts: using ammo
# clamps its count to the bag (decomp/oot3d/docs/item_buttons.md).
OOT3D_BAGS = 0x8 | 0x4000 | 0x40000 | 0x100000
# The Kokiri Sword, Deku Shield, Tunic and Boots, as worn (ItemEquips.equipment) and as owned (Inventory.equipment).
OOT3D_EQUIPMENT = 0x1111
# Inside the Deku Tree: a file saved in a dungeon loads there, and the Slingshot is usable.
OOT3D_DEKU_TREE = 0x0
# What the slots file holds beside the ocarina, and the songs a child learns.
OOT3D_ITEMS = ("STICK", "NUT", "BOMB", "SLINGSHOT")
OOT3D_SONGS = ("LULLABY", "EPONA", "SARIA", "SUN", "TIME", "STORMS")


def _harness_file(cfg: Config, name: str, script: list[str], out: Path) -> Path:
    """Runs `script` on the harness and returns the save folder of its user folder."""
    game = GameSet.named(cfg.repo, name)
    run_name = f"input-test-{name}"
    with harness.HarnessSession(cfg, game, run_name, out / "file-harness.log") as session:
        steps.run(session, script, out, games.layout(cfg.repo, name))
    low = game.title_id[8:].lower()
    return next((cfg.repo / "scratch" / "harness" / run_name).rglob(f"title/*/{low}/data/00000001"))


def _copy_file(made: Path, user: Path) -> None:
    """Puts a save folder made on the harness, with the metadata beside it, into a test's user
    folder, whether or not the game has saved there before."""
    data = made.parent
    sd_card = next(folder for folder in data.parents if folder.name == "sdmc")
    shutil.copytree(data, next(user.rglob("sdmc")) / data.relative_to(sd_card), dirs_exist_ok=True)


def _oot3d_slots_file(cfg: Config, user: Path, out: Path, aimed_on_y: bool = False,
                      master_quest: bool = False) -> None:
    """File 1 inside the Deku Tree with sticks, nuts, bombs, a Slingshot, the ocarina and a
    child's six songs, written by the game's own save: the items and songs go into the
    inventory and autosave writes the file on a scene change. With `aimed_on_y` the Slingshot is
    on the game's Y and so on slot 1 (the patch's slots are made again from the game's buttons),
    the Kokiri Sword on B and the Deku Shield worn. With `master_quest` the file is a Master Quest one."""
    d = symbols.load(cfg.repo, "oot3d")
    inventory = symbols.global_(d, "gSaveContext") + symbols.offset(d, "SaveContext.inventory")
    items = inventory + symbols.offset(d, "Inventory.items")
    script = list(OOT3D_BOOT)
    for name in OOT3D_ITEMS:
        slot = d.define(f"SLOT_{name}")
        script += [f"poke:{items + slot:#x},{d.define(f'ITEM_{name}'):02x}",
                   f"poke:{inventory + symbols.offset(d, 'Inventory.ammo') + slot:#x},{OOT3D_AMMO:02x}"]
    songs = sum(1 << d.define(f"QUEST_SONG_{name}") for name in OOT3D_SONGS)
    script += [f"poke:{items + d.define('SLOT_OCARINA'):#x},{d.define('ITEM_OCARINA_FAIRY'):02x}",
               f"poke:{inventory + symbols.offset(d, 'Inventory.questItems'):#x},{songs.to_bytes(4, 'little').hex()}",
               f"poke:{inventory + symbols.offset(d, 'Inventory.upgrades'):#x},{OOT3D_BAGS.to_bytes(4, 'little').hex()}"]
    if aimed_on_y:
        save = symbols.global_(d, "gSaveContext")
        layout = save + symbols.offset(d, "SaveContext.itemMenuChild")
        equips = save + symbols.offset(d, "SaveContext.equips")
        script += [f"poke:{layout + d.define('ITEM_MENU_NODE_Y'):#x},{d.define('SLOT_SLINGSHOT'):02x}",
                   f"poke:{save + symbols.offset(d, 'SaveContext.unused_6C'):#x},00",
                   f"poke:{equips + symbols.offset(d, 'ItemEquips.buttonItems'):#x},{d.define('ITEM_SWORD_KOKIRI'):02x}",
                   f"poke:{equips + symbols.offset(d, 'ItemEquips.equipment'):#x},{OOT3D_EQUIPMENT.to_bytes(2, 'little').hex()}",
                   f"poke:{inventory + symbols.offset(d, 'Inventory.equipment'):#x},{OOT3D_EQUIPMENT.to_bytes(2, 'little').hex()}"]
    if master_quest:
        script.append(f"poke:{symbols.global_(d, 'gSaveContext') + symbols.offset(d, 'SaveContext.masterQuestFlag'):#x},01")
    script += ["wait:1", "option:autosave,1", f"warp:{OOT3D_DEKU_TREE:#x}", "wait:12"]
    _copy_file(_harness_file(cfg, "oot3d", script, out), user)


# A new file, out of the opening to South Clock Town's owl statue, past its first-visit cutscene.
MM3D_BOOT = ["wait:20", "start", "wait:4", "a", "wait:2", "a", "wait:2", "a", "wait:3", "start", "wait:2", "a",
             "wait:2", "a", "wait:3", "a", "wait:3", "a", "wait:8", "warp:0xD800", "wait:10", "warp:0xD890",
             "wait:10", "waitcs:60,a", "wait:3"]
# Up to the statue, "Check", then "Yes" to its save prompt.
MM3D_SAVE = ["stick:0,-32767,0.5", "wait:1", "a", "wait:3", "a", "wait:4"]
MM3D_AMMO = 20
# SaveData.upgrades of a new file with a Quiver and a Bomb Bag: using ammo clamps its count to the bag.
MM3D_BAGS = 0x00120000 | 0x1 | 0x8
# What the slots file holds beside the ocarina and an empty bottle.
MM3D_ITEMS = ("BOW", "BOMB")


def _mm3d_slots_file(cfg: Config, user: Path, out: Path, notebook: bool = False, maps: bool = False,
                     aimed_on_y: bool = False) -> None:
    """File 1 at South Clock Town's owl statue with the ocarina, a bow, bombs, an empty bottle,
    the Bunny Hood, every song, with `notebook` the Bombers' Notebook, with `maps` every
    region's and scene's map and with `aimed_on_y` the bow on the game's Y and so on slot 1 (the patch's
    slots are made again from the game's buttons), written by the game's own save there."""
    d = symbols.load(cfg.repo, "mm3d")
    save = symbols.global_(d, "gCommonData") + symbols.offset(d, "CommonData.save")
    items = save + symbols.offset(d, "SaveData.items")
    script = list(MM3D_BOOT)
    for name in MM3D_ITEMS:
        slot, item = d.define(f"SLOT_{name}"), d.define(f"ITEM_{name}")
        script += [f"poke:{items + slot:#x},{item:02x}",
                   f"poke:{save + symbols.offset(d, 'SaveData.ammo') + item:#x},{MM3D_AMMO:02x}"]
    first = d.define("QUEST_SONG_FIRST")
    songs = sum(1 << bit for bit in range(first, first + d.define("QUEST_SONG_COUNT"))) | 1 << d.define("QUEST_SONG_LULLABY_INTRO")
    songs |= notebook << d.define("QUEST_BOMBERS_NOTEBOOK")
    script += [f"poke:{items + d.define('SLOT_OCARINA'):#x},{d.define('ITEM_OCARINA'):02x}",
               f"poke:{items + d.define('BOTTLE_SLOTS_FIRST'):#x},{d.define('ITEM_BOTTLE'):02x}",
               f"poke:{items + d.define('SLOT_MASK_BUNNY'):#x},{d.define('ITEM_MASK_BUNNY'):02x}",
               f"poke:{save + symbols.offset(d, 'SaveData.questItems'):#x},{songs.to_bytes(4, 'little').hex()}",
               f"poke:{save + symbols.offset(d, 'SaveData.upgrades'):#x},{MM3D_BAGS.to_bytes(4, 'little').hex()}",
               "wait:1"]
    if maps:
        regions = save + symbols.offset(d, 'SaveData.weekEventReg') + d.define('WEEK_EVENT_REGION_MAPS')
        script.insert(-1, f"poke:{regions:#x},{(1 << d.define('REGION_MAP_COUNT')) - 1:02x}")
        # Every scene's map, as Tingle's maps show them: the minimap in play.
        scenes = save + symbols.offset(d, 'SaveData.scenesVisible')
        script.insert(-1, f"poke:{scenes:#x},{'ff' * 4 * d.define('SCENES_VISIBLE_WORDS')}")
    if aimed_on_y:
        equipment = save + symbols.offset(d, "SaveData.equipment")
        button_slots = equipment + symbols.offset(d, "EquipmentData.buttonSlots")
        y = d.define("EQUIP_BUTTON_Y")
        row = d.define("EQUIP_BUTTON_II") + 1
        # Row 1's Y holds the patch's marker: without it the slots are made again.
        script[-1:-1] = [f"poke:{equipment + symbols.offset(d, 'EquipmentData.buttonItems') + y:#x},{d.define('ITEM_BOW'):02x}",
                         f"poke:{button_slots + y:#x},{d.define('SLOT_BOW'):02x}",
                         f"poke:{button_slots + row + y:#x},00"]
    _copy_file(_harness_file(cfg, "mm3d", script + MM3D_SAVE, out), user)


# Termina Field from South Clock Town's owl statue: a scene change autosave writes the file at.
MM3D_FIELD = 0x5400
# Six full hearts, which a new file does not have: the loaded file shows them if it is the one saved.
MM3D_HEARTS = 0x60


def _mm3d_autosave_file(cfg: Config, user: Path, out: Path) -> None:
    """File 1 with six hearts, written by autosave on the scene change into Termina Field."""
    d = symbols.load(cfg.repo, "mm3d")
    save = symbols.global_(d, "gCommonData") + symbols.offset(d, "CommonData.save")
    hearts = MM3D_HEARTS.to_bytes(2, "little").hex()
    script = list(MM3D_BOOT) + [f"poke:{save + symbols.offset(d, 'SaveData.healthCapacity'):#x},{hearts}",
                                f"poke:{save + symbols.offset(d, 'SaveData.health'):#x},{hearts}",
                                "option:autosave,1", f"warp:{MM3D_FIELD:#x}", "wait:12"]
    _copy_file(_harness_file(cfg, "mm3d", script, out), user)


def _mm3d_reload(session: Session, pad: Gamepad) -> None:
    """File 1, as autosave wrote it, loaded in the window."""
    _mm3d_file_1(session)
    session.shot("loaded")


# The boot to File 1 gives up after this long, in seconds of the clock.
FILE_1_WITHIN = 120


def _to_file_1(session: Session, keys: list[str]) -> None:
    """From the boot to File 1 in play, on the keyboard: `keys` (Start, then the A presses that
    choose File 1) again and again until the app says play has started (`mouse captured`: the
    patch's pad mode is Play), so a run with the frame limiter off waits on the game, not on the
    clock (docs/issues/unpaced-input-tests-wait-on-time.md). Presses the game is not ready for are
    lost; pressed early on a screen that takes them, they only bring File 1 on sooner."""
    deadline = time.monotonic() + FILE_1_WITHIN
    while time.monotonic() < deadline:
        for key in keys:
            session.key("name", key)
            session.wait(1)
        try:
            session.expect("mouse captured", 3)
        except RuntimeError:
            continue
        # The scene's first frames: the room's fade and Navi's line.
        session.wait(3)
        return
    raise RuntimeError(f"File 1 did not start within {FILE_1_WITHIN}s")


def _oot3d_file_1(session: Session) -> None:
    """From the boot to File 1 in play, on the keyboard."""
    _to_file_1(session, ["start", "a", "a"])


def _mm3d_file_1(session: Session) -> None:
    """From the boot to File 1 in play, on the keyboard."""
    _to_file_1(session, ["start", "a", "a", "a"])


def _chorded(pad: Gamepad, button: str, seconds: float = 0.15) -> None:
    """A pad button pressed with the chord held."""
    pad.hold("lb", True)
    time.sleep(0.3)
    pad.button(button, seconds)
    time.sleep(0.1)
    pad.hold("lb", False)


def _slots(session: Session, pad: Gamepad) -> None:
    """OoT3D's item slots from a real pad and keyboard, in a file with items, the ocarina and
    songs and no slot set but the ocarina's: Menu opens the item screen, where Y, RB, the
    D-pad's Right and LB with A each take the item under the cursor; in play each uses its
    item, and 1 on the keyboard uses Y's with the HUD on key caps. The D-pad's Down brings
    the ocarina out, RB its song list, where the D-pad's Up takes Epona's Song, and Up in play
    plays it."""
    _oot3d_file_1(session)
    session.shot("play")
    pad.button("start")
    session.wait(2)
    session.shot("item-screen")
    for take in (lambda: pad.button("y"), lambda: pad.button("rb"), lambda: pad.dpad("right"),
                 lambda: _chorded(pad, "a")):
        take()
        session.wait(0.5)
        pad.stick(32767, 0, 0.2)
        session.wait(0.5)
    session.shot("assigned")
    # A key that assigns nothing: the panel turns to key caps.
    session.key("stick", "up")
    session.wait(0.5)
    session.shot("assigned-keys")
    pad.button("start")
    session.wait(2)
    session.shot("play-slots")
    # Into the room: the bomb's blast could carry Link out of the door behind him.
    pad.stick(0, -32768, 1.0)
    session.wait(1)
    for name, use in (("y", lambda: pad.button("y")), ("rb", lambda: pad.button("rb")),
                      ("d-right", lambda: pad.dpad("right")), ("chord-a", lambda: _chorded(pad, "a"))):
        use()
        session.wait(1.5)
        session.shot(f"used-{name}")
        # The sword's button puts the item away.
        pad.button("x")
        session.wait(2.5)
    pad.hold("lb", True)
    session.wait(0.5)
    session.shot("chord-held")
    pad.hold("lb", False)
    session.key("slot", "0")
    session.wait(1.5)
    session.shot("used-key-1")
    session.mouse_button("sword")
    session.wait(2.5)
    pad.dpad("down")
    session.wait(3)
    session.shot("ocarina")
    pad.button("rb")
    session.wait(1.5)
    # From Zelda's Lullaby down to Epona's Song.
    pad.stick(0, 32767, 0.2)
    session.wait(0.5)
    pad.dpad("up")
    session.wait(0.5)
    session.shot("song-list")
    pad.button("a")
    session.wait(2)
    pad.button("b")
    session.wait(2.5)
    session.shot("play-song-slot")
    pad.dpad("up")
    for shot in range(4):
        session.wait(2.5)
        session.shot(f"song-{shot}")


def _mm3d(session: Session, pad: Gamepad) -> None:
    """The single screen: keys reach file select, a tap on slot 2 makes a file, Start skips the opening."""
    session.wait(30)
    session.key("name", "start")
    session.wait(12)
    session.shot("title")
    session.key("name", "a")
    session.wait(5)
    session.shot("files")
    session.click_top(*MM3D_SLOT_2)
    session.wait(4)
    session.shot("tapped-slot-2")
    session.key("name", "a")
    session.wait(6)
    session.shot("narration")
    session.key("name", "start")
    session.wait(5)
    session.shot("skipped-to-woods")


# The ocarina screen's song list button on the touch screen, and the place and scale the patch has
# the game draw that screen at on the top one (patch/mm3d/ocarina_screen.cpp).
MM3D_SONG_LIST = (290, 215)
MM3D_OCARINA_FRAME = (4, 4, 0.55)


def _slots_mm3d(session: Session, pad: Gamepad) -> None:
    """MM3D's item slots from a real pad and keyboard, in a file with the ocarina, a bow, bombs,
    a bottle and songs and no slot set but the ocarina's: Menu opens the Items screen, where
    Y takes the bow, RB and the D-pad's Right the bombs and LB with A the bottle; in play each
    uses its item, and 1 on the keyboard the bow with the HUD on key caps. The D-pad's Down
    brings the ocarina out, a click its song list, where the D-pad's Up takes the Song of Time;
    in play a tap of Up does nothing and Up held plays it."""
    _mm3d_file_1(session)
    session.shot("play")
    pad.button("start")
    session.wait(2)
    session.shot("items-screen")
    pad.button("y")
    session.wait(0.5)
    for _ in range(4):
        pad.stick(32767, 0, 0.2)
        session.wait(0.5)
    pad.button("rb")
    session.wait(0.5)
    pad.dpad("right")
    session.wait(0.5)
    for x, y in ((0, 32767), (0, 32767), (-32767, 0)):
        pad.stick(x, y, 0.2)
        session.wait(0.5)
    _chorded(pad, "a")
    session.wait(0.5)
    session.shot("assigned")
    session.key("stick", "up")
    session.wait(0.5)
    session.shot("assigned-keys")
    pad.button("start")
    session.wait(2)
    session.shot("play-slots")
    for name, use in (("y", lambda: pad.button("y", 1.0)), ("rb", lambda: pad.button("rb")),
                      ("d-right", lambda: pad.dpad("right")), ("chord-a", lambda: _chorded(pad, "a"))):
        use()
        session.wait(1.5)
        session.shot(f"used-{name}")
        pad.button("x")
        session.wait(2.5)
    pad.hold("lb", True)
    session.wait(0.5)
    session.shot("chord-held")
    pad.hold("lb", False)
    session.key("slot", "0", 1.0)
    session.wait(1.5)
    session.shot("used-key-1")
    session.mouse_button("sword")
    session.wait(2.5)
    pad.dpad("down")
    session.wait(3)
    session.shot("ocarina")
    left, top, scale = MM3D_OCARINA_FRAME
    session.click_top(left + MM3D_SONG_LIST[0] * scale, top + MM3D_SONG_LIST[1] * scale)
    session.wait(1.5)
    pad.dpad("up")
    session.wait(0.5)
    session.shot("song-list")
    # The sword's button is the game's B there: it puts the ocarina away.
    pad.button("x")
    session.wait(2.5)
    session.shot("play-song-slot")
    pad.dpad("up")
    session.wait(3)
    session.shot("song-tapped")
    held = threading.Thread(target=pad.dpad, args=("up", 1.0))
    held.start()
    session.wait(0.3)
    session.shot("song-holding")
    held.join()
    for shot in range(6):
        session.wait(5)
        session.shot(f"song-{shot}")


# The Items screen's Masks tab on the top screen, first of the tabs down its left
# (patch/mm3d/item_screens.cpp).
MM3D_MASKS_TAB = (52, 59)


def _masks_mm3d(session: Session, pad: Gamepad) -> None:
    """MM3D's Masks screen from a real pad: Menu opens Items, a click its Masks tab, the stick
    goes to the Bunny Hood and the D-pad's Left takes it; in play Left puts it on and takes it
    off. The right stick's click is first person and again leaves it."""
    _mm3d_file_1(session)
    pad.button("start")
    session.wait(2)
    session.click_top(*MM3D_MASKS_TAB)
    session.wait(2)
    session.shot("masks-screen")
    for x, y in ((32767, 0), (32767, 0), (0, 32767)):
        pad.stick(x, y, 0.2)
        session.wait(0.5)
    pad.dpad("left")
    session.wait(0.5)
    session.shot("assigned")
    pad.button("start")
    session.wait(2)
    session.shot("play")
    pad.dpad("left")
    session.wait(3)
    session.shot("mask-on")
    pad.dpad("left")
    session.wait(3)
    session.shot("mask-off")
    pad.button("rs")
    session.wait(1.5)
    session.shot("first-person")
    pad.button("rs")
    session.wait(1.5)
    session.shot("third-person")


def _verbs_mm3d(session: Session, pad: Gamepad) -> None:
    """MM3D's screens from play: M and the pad's LB with View open the map, R brings the ocarina out,
    LB with Menu opens Gear; the sword's button leaves each."""
    _mm3d_file_1(session)
    for name, press in (("key-map", lambda: session.key("play", "map")), ("pad-view", lambda: _chorded(pad, "select")),
                        ("key-ocarina", lambda: session.key("play", "ocarina")),
                        ("pad-pause", lambda: _chorded(pad, "start")), ("key-pause", lambda: session.key("play", "pause"))):
        press()
        session.wait(3)
        session.shot(name)
        pad.button("b")
        session.wait(3)
    session.shot("play-again")


def _gaps(session: Session, pad: Gamepad) -> None:
    """OoT3D's inputs its text names: inside the Deku Tree the pad's LB with View opens the map and closes
    it, as M does; in the item screen the right mouse button turns to Gear and the middle one
    back; R brings the ocarina out and R again its song list."""
    _oot3d_file_1(session)
    session.shot("play")
    for name, press in (("pad-view", lambda: _chorded(pad, "select")), ("key-map", lambda: session.key("play", "map"))):
        press()
        session.wait(2)
        session.shot(name)
        press()
        session.wait(2)
        session.shot(f"{name}-closed")
    session.key("play", "item_screen")
    session.wait(2)
    session.shot("items")
    session.mouse_button("shield")
    session.wait(2)
    session.shot("gear")
    session.mouse_button("target")
    session.wait(2)
    session.shot("items-again")
    session.key("play", "item_screen")
    session.wait(2)
    session.shot("play-again")
    session.key("play", "ocarina")
    session.wait(3)
    session.shot("ocarina")
    session.key("name", "zr")
    session.wait(2)
    session.shot("song-list")


def _notebook_mm3d(session: Session, pad: Gamepad) -> None:
    """MM3D with the Bombers' Notebook: the pad's LB with View opens the map and again the notebook,
    B goes back to play; the same with M."""
    _mm3d_file_1(session)
    for name, press in (("pad-view", lambda: _chorded(pad, "select")), ("key-map", lambda: session.key("play", "map"))):
        press()
        session.wait(3)
        session.shot(f"{name}-map")
        press()
        session.wait(3)
        session.shot(f"{name}-notebook")
        pad.button("b")
        session.wait(3)
        session.shot(f"{name}-play")


def _map_zoom_mm3d(session: Session, pad: Gamepad) -> None:
    """MM3D with every region's map: the minimap in play at the top screen's bottom right; on the
    Map screen the pad's X zooms in at the loupe and out
    again, the left stick moves the loupe; the same with the keyboard's X by name and its stick
    keys, the prompts shown as caps."""
    _mm3d_file_1(session)
    session.shot("play-minimap")
    _chorded(pad, "select")
    session.wait(3)
    session.shot("pad-map")
    pad.stick(0, -20000, 0.4)
    session.wait(1)
    session.shot("pad-loupe-up")
    pad.button("x")
    session.wait(3)
    session.shot("pad-zoom-in")
    pad.button("x")
    session.wait(3)
    session.shot("pad-zoom-out")
    pad.button("b")
    session.wait(3)
    session.key("play", "map")
    session.wait(3)
    session.shot("key-map")
    session.key("stick", "down", 0.4)
    session.wait(1)
    session.shot("key-loupe-down")
    session.key("name", "x")
    session.wait(3)
    session.shot("key-zoom-in")
    session.key("name", "x")
    session.wait(3)
    session.shot("key-zoom-out")


SETUP_GAME = "mm3d"
# The game whose base mod the downloads hold as an archive this setup opens (The One Screen's .tar.gz).
ARCHIVE_GAME = "oot3d"


def _without_set(cfg: Config, user: Path, out: Path, name: str = SETUP_GAME) -> None:
    """The test's user folder with a load/ of its own that lacks `name`'s set: the other
    games' folders are links to the installed ones."""
    load = user / "Azahar" / "load"
    load.unlink()
    missing = GameSet.named(cfg.repo, name).title_id
    for kind in ("mods", "textures"):
        (load / kind).mkdir(parents=True)
        for folder in (cfg.azahar_data / "load" / kind).iterdir():
            if folder.name != missing:
                (load / kind / folder.name).symlink_to(folder, target_is_directory=True)


def _setup(session: Session, pad: Gamepad) -> None:
    """A game whose set is missing: the picker says so, A runs the setup on the
    player's dump with its stages on screen, and the game boots with the set it made."""
    session.expect("picker: on")
    session.wait(2)
    pad.stick(32767, 0, 0.3)
    session.expect("picker: on Majora")
    session.wait(1)
    session.shot("not-set-up")
    pad.button("a")
    session.expect("picker: setting up")
    session.wait(4)
    session.shot("setting-up")
    session.expect("the set is in place", 1200)
    session.expect("booting")
    session.wait(40)
    session.key("name", "start")
    session.wait(12)
    session.shot("booted")


AIM_MOVES = (("right-400", 400, 0), ("left-800", -800, 0), ("down-300", 400, 300), ("back", 0, -300))


def _aim_turns(session: Session, moves: tuple[tuple[str, int, int], ...] = AIM_MOVES) -> None:
    """Mouse aim once the look is first person: the app takes the mouse, each move turns the
    view by 0.05 degrees a count at a sensitivity of 1 (app/src/mouse_aim.hpp), and the last one
    comes back to the start."""
    session.expect("mouse aim:")
    session.wait(1)
    session.shot("first-person")
    for name, dx, dy in moves:
        session.mouse(dx, dy)
        session.wait(1)
        session.shot(name)


def _aim_released(session: Session, moves: tuple[tuple[str, int, int], ...] = AIM_MOVES) -> None:
    """The app's own count of the mouse's travel while it aimed is what the test sent."""
    travel = (sum(abs(dx) for _, dx, _ in moves), sum(abs(dy) for _, _, dy in moves))
    line = session.expect(": aim took")
    if not line.endswith(f"aim took {travel[0]} by {travel[1]} counts"):
        raise RuntimeError(f"the app counted another travel than {travel}: {line}")
    session.wait(1)
    session.shot("released")


def _aim(session: Session, pad: Gamepad) -> None:
    """OoT3D: a file saved inside the Deku Tree (Link's house has no first person), the
    first-person key, the mouse turns the view, and the sword's button gives the mouse back."""
    session.wait(20)
    session.key("name", "start")
    session.wait(3)
    session.key("name", "a")
    session.wait(2)
    session.key("name", "a")
    session.wait(10)
    session.shot("deku-tree")
    session.key("play", "first_person")
    session.wait(1)
    session.shot("first-person")
    _aim_turns(session)
    session.mouse_button("sword")
    _aim_released(session)


def _deku_tree(session: Session) -> None:
    """OoT3D from boot to the file saved inside the Deku Tree, in play."""
    session.wait(20)
    session.key("name", "start")
    session.wait(3)
    session.key("name", "a")
    session.wait(2)
    session.key("name", "a")
    session.wait(10)
    session.shot("deku-tree")


def _shield_key(session: Session, pad: Gamepad) -> None:
    """OoT3D: the shield's key (C) held in the Deku Tree does what the shield's mouse button does,
    and letting go ends it."""
    _deku_tree(session)
    session.mouse_held("shield", True)
    session.wait(0.5)
    session.shot("mouse-held")
    session.mouse_held("shield", False)
    session.wait(1)
    session.shot("mouse-released")
    session.key_held("play", "shield", True)
    session.wait(0.5)
    session.shot("key-held")
    session.key_held("play", "shield", False)
    session.wait(1)
    session.shot("key-released")


def _view_hold(session: Session, pad: Gamepad) -> None:
    """OoT3D: the first-person key held in the Deku Tree keeps the view for as long as it is held,
    and stays the first-person key: Link does not crouch behind his shield (the game's R)."""
    _deku_tree(session)
    session.key_held("play", "first_person", True)
    session.wait(0.5)
    session.shot("held")
    session.wait(1.5)
    session.shot("held-long")
    session.key_held("play", "first_person", False)
    session.wait(1)
    session.shot("released")


def _aim_mm3d(session: Session, pad: Gamepad) -> None:
    """MM3D: the file at South Clock Town's owl statue, the first-person key, the mouse turns
    the view, and the key again gives the mouse back."""
    session.wait(30)
    session.key("name", "start")
    session.wait(12)
    session.key("name", "a")
    session.wait(5)
    session.key("name", "a")
    session.wait(4)
    session.key("name", "a")
    session.wait(15)
    session.shot("statue")
    session.key("play", "first_person")
    session.wait(1)
    session.shot("first-person")
    _aim_turns(session)
    session.key("play", "first_person")
    _aim_released(session)


CAMERA_MOVES = (("right-400", 400, 0), ("left-400", -400, 0), ("up-200", 0, -200), ("down-200", 0, 200))


# A turn moves the picture at least this many times as much as the same wait with the mouse still.
TURN_OVER_STILL = 3


def _picture_change(before: Path, after: Path) -> float:
    """The mean change of a pixel's brightness, 0 to 255, from one shot to the other."""
    with Image.open(before) as a, Image.open(after) as b:
        return ImageStat.Stat(ImageChops.difference(a.convert("L"), b.convert("L"))).mean[0]


def _camera_turns(session: Session, moves: tuple[tuple[str, int, int], ...] = CAMERA_MOVES) -> None:
    """In play the mouse is the camera (app/src/mouse_aim.hpp): each move turns the view, moving the
    picture far more than a second with the mouse still does after them (the scene's title card is
    gone by then), and the first-person key then ends the camera's turn with the app's own count of
    its travel, which is what the test sent."""
    shot = session.shot("play")
    changes: list[tuple[str, float]] = []
    for name, dx, dy in moves:
        last = shot
        session.mouse(dx, dy)
        session.wait(1)
        shot = session.shot(name)
        changes.append((name, _picture_change(last, shot)))
    session.wait(1)
    still = _picture_change(shot, session.shot("still"))
    (session.out / "camera.txt").write_text("".join(f"{name} {change:.2f}\n" for name, change in changes)
                                            + f"still {still:.2f}\n")
    for name, change in changes:
        if change <= TURN_OVER_STILL * still:
            raise RuntimeError(f"the view did not turn on {name}: the picture changed {change:.2f}, "
                               f"{still:.2f} with the mouse still")
    travel = (sum(abs(dx) for _, dx, _ in moves), sum(abs(dy) for _, _, dy in moves))
    session.key("play", "first_person")
    line = session.expect(": camera took")
    if not line.endswith(f"camera took {travel[0]} by {travel[1]} counts"):
        raise RuntimeError(f"the camera did not take the travel {travel}: {line}")


def _camera(session: Session, pad: Gamepad) -> None:
    """OoT3D: the free camera inside the Deku Tree turned by real mouse motion."""
    _oot3d_file_1(session)
    _camera_turns(session)


def _camera_mm3d(session: Session, pad: Gamepad) -> None:
    """MM3D: the game's own C-stick camera at South Clock Town's owl statue turned by real mouse motion."""
    _mm3d_file_1(session)
    _camera_turns(session)


# The mouse sensitivity the fast scenarios choose, and the travel that turns the view as far as
# AIM_MOVES and CAMERA_MOVES at 1.
FAST = 2.0


def _store_options(cfg: Config, user: Path, game: str, choices: dict[str, int]) -> None:
    """The player's `choices` (option id: choice index) for `game`, kept where the options menu
    keeps them (app/src/main.cpp, storedOptions)."""
    stored = user / "options" / f"{cfg.rom(GameSet.named(cfg.repo, game).title_id).stem}.json"
    stored.parent.mkdir(parents=True, exist_ok=True)
    stored.write_text(json.dumps(choices) + "\n")


def _fast_option(cfg: Config, user: Path, game: str) -> None:
    """The player's choice of FAST for `game`."""
    scales = next(o.scales for o in options.load(cfg.repo, game) if o.id == "mouse_sensitivity")
    _store_options(cfg, user, game, {"mouse_sensitivity": scales.index(FAST)})


def _fast_moves(moves: tuple[tuple[str, int, int], ...]) -> tuple[tuple[str, int, int], ...]:
    return tuple((name, round(dx / FAST), round(dy / FAST)) for name, dx, dy in moves)


def _aim_fast(session: Session, pad: Gamepad) -> None:
    """OoT3D at twice the mouse sensitivity: half of `aim`'s travel turns the first-person view
    as far, frame for frame."""
    _oot3d_file_1(session)
    session.key("play", "first_person")
    _aim_turns(session, _fast_moves(AIM_MOVES))
    session.mouse_button("sword")
    _aim_released(session, _fast_moves(AIM_MOVES))


def _camera_fast(session: Session, pad: Gamepad) -> None:
    """OoT3D at twice the mouse sensitivity: half of `camera`'s travel turns the free camera as far."""
    _oot3d_file_1(session)
    _camera_turns(session, _fast_moves(CAMERA_MOVES))


def _fire(session: Session, pad: Gamepad) -> None:
    """OoT3D: the left mouse button swings the sword in play; slot 1 aims the Slingshot, and
    the left button then fires a seed (the count falls by one); E puts it away and the left
    button is the sword again."""
    _oot3d_file_1(session)
    session.shot("play")
    session.mouse_button("sword")
    session.wait(0.3)
    session.shot("sword")
    session.wait(1.5)
    session.key("slot", "0")
    session.expect("mouse aim:")
    session.wait(1.5)
    session.shot("aimed")
    session.mouse_button("sword")
    session.wait(1)
    session.shot("fired")
    session.mouse_button("sword")
    session.wait(1)
    session.shot("fired-again")
    session.key("play", "action")
    session.expect("mouse camera:")
    session.wait(1.5)
    session.mouse_button("sword")
    session.wait(0.3)
    session.shot("sword-again")


def _fire_mm3d(session: Session, pad: Gamepad) -> None:
    """MM3D: the left mouse button swings the sword in play; slot 1 aims the bow, the left button
    held draws it and let go fires an arrow (the count falls by one); E puts it away."""
    _mm3d_file_1(session)
    session.shot("play")
    session.mouse_button("sword")
    session.wait(0.3)
    session.shot("sword")
    session.wait(1.5)
    session.key("slot", "0")
    session.expect("mouse aim:")
    session.wait(1.5)
    session.shot("aimed")
    session.mouse_button("sword", 1.0)
    session.wait(1)
    session.shot("fired")
    session.mouse_button("sword", 1.0)
    session.wait(1)
    session.shot("fired-again")
    session.key("play", "action")
    session.expect("mouse camera:")
    session.wait(1.5)
    session.mouse_button("sword")
    session.wait(0.3)
    session.shot("sword-again")


def _setup_refused(session: Session, pad: Gamepad) -> None:
    """A dump the setup refuses: the picker shows why, and A goes back to the tiles."""
    session.expect("picker: on")
    session.wait(2)
    pad.stick(32767, 0, 0.3)
    session.expect("picker: on Majora")
    pad.button("a")
    session.expect("refused:", 300)
    session.wait(1)
    session.shot("refused")
    pad.button("a")
    session.expect("picker: on Majora")
    session.wait(1)
    session.shot("back")


def _setup_download(session: Session, pad: Gamepad) -> None:
    """A game whose base mod the mods folder has no right copy of: the setup downloads it, shows
    so, and the game boots on the set it made."""
    session.expect("picker: on")
    session.wait(2)
    pad.stick(32767, 0, 0.3)
    session.expect("picker: on Majora")
    pad.button("a")
    session.expect("Downloading", 120)
    session.wait(1)
    session.shot("downloading")
    session.expect("the set is in place", 1200)
    session.expect("booting")
    session.wait(40)
    session.key("name", "start")
    session.wait(12)
    session.shot("booted")


def _wrong_dump(cfg: Config, out: Path) -> Config:
    """SETUP_GAME's dump with nothing after its ExeFS and one byte of its code changed: the
    game's title and icon, not the revision the set is made for."""
    title_id = GameSet.named(cfg.repo, SETUP_GAME).title_id
    dump = ctr.open_cci(cfg.rom(title_id))
    with cfg.rom(title_id).open("rb") as stream:
        data = bytearray(stream.read(dump.offset + dump.exefs_offset + dump.exefs_size))
    data[dump.offset + dump.exefs_offset + 0x1200] ^= 0xFF
    wrong = out / "dumps" / f"{games.TITLES[SETUP_GAME]} (another revision).3ds"
    wrong.parent.mkdir(parents=True)
    wrong.write_bytes(data)
    # The core reads the icon only from an image of the whole size; the rest is a hole.
    os.truncate(wrong, cfg.rom(title_id).stat().st_size)
    for other, rom in cfg.roms.items():
        if other != title_id:
            (wrong.parent / rom.name).symlink_to(rom)
    return replace(cfg, roms={tid: wrong if tid == title_id else wrong.parent / rom.name for tid, rom in cfg.roms.items()})


def _base_mod(cfg: Config, name: str = SETUP_GAME) -> Path:
    """The folder of a game's base mod among the downloads."""
    base = GameSet.named(cfg.repo, name).base
    return next(p for p in cfg.mod_sources.rglob(base["code_patch"]) if p.is_file()).parent


def _missing_mod(cfg: Config, out: Path) -> Config:
    """A mods folder with nothing in it: no texture pack, the base mod to be downloaded."""
    (out / "mods").mkdir(parents=True)
    return replace(cfg, mod_sources=out / "mods")


def _different_mod(cfg: Config, out: Path) -> Config:
    """A mods folder whose copy of SETUP_GAME's base mod has one file that is not the set's."""
    base = GameSet.named(cfg.repo, SETUP_GAME).base
    shutil.copytree(_base_mod(cfg), out / "mods" / "base")
    with (out / "mods" / "base" / base["exheader"]).open("ab") as stream:
        stream.write(b"changed")
    return replace(cfg, mod_sources=out / "mods")


def _without_archive_set(cfg: Config, user: Path, out: Path) -> None:
    _without_set(cfg, user, out, ARCHIVE_GAME)


def _archived_mod(cfg: Config, out: Path) -> Config:
    """A mods folder as a player has it after downloading: ARCHIVE_GAME's base mod still the
    archive its site gives, its texture pack unpacked. Both are links to the checkout's copies."""
    game = GameSet.named(cfg.repo, ARCHIVE_GAME)
    mods = out / "mods"
    mods.mkdir(parents=True)
    unpacked = _base_mod(cfg, ARCHIVE_GAME)
    download = next(p for p in cfg.mod_sources.iterdir() if unpacked.is_relative_to(p))
    (archive,) = (p for p in download.iterdir() if p.is_file() and p.name.endswith((".zip", ".tar", ".tar.gz", ".7z")))
    os.link(archive, mods / archive.name)
    pack = next(p for p in cfg.mod_sources.rglob(Path(game.textures["folder"]).name) if p.is_dir())
    shutil.copytree(pack, mods / "textures" / pack.name, copy_function=os.link)
    return replace(cfg, mod_sources=mods)


def _setup_archive(session: Session, pad: Gamepad) -> None:
    """A base mod left as its downloaded archive: the setup unpacks it and the game boots on it."""
    session.expect("picker: on Ocarina")
    session.wait(2)
    session.shot("not-set-up")
    pad.button("a")
    session.expect("Unpacking", 60)
    session.expect("the set is in place", 1200)
    session.expect("booting")
    session.wait(30)
    session.key("name", "start")
    session.wait(10)
    session.shot("booted")


# The home folder the first run's browser opens in (_first_run_home), by row.
FIRST_RUN_FOLDERS = ("Empty", "Mods", "ROM")


def _first_run_home(cfg: Config, out: Path) -> Path:
    """A home folder for the first run: an empty folder, the mod downloads and ROM/3DS with the
    player's dumps beside a file that is none."""
    home = out / "home"
    (home / "Empty").mkdir(parents=True)
    (home / "Mods").symlink_to(cfg.mod_sources, target_is_directory=True)
    dumps = home / "ROM" / "3DS"
    dumps.mkdir(parents=True)
    for rom in cfg.roms.values():
        (dumps / rom.name).symlink_to(rom)
    (dumps / "notes.txt").write_text("not a dump\n")
    return home


def _browse_to(session: Session, pad: Gamepad, *names: str) -> None:
    """Walks the folder browser, just opened, down into each of `names` with the pad: the stick
    down to its row, then A."""
    for name in names:
        session.expect("folders: row Use this folder")
        for _ in range(64):
            pad.stick(0, 32767, 0.12)
            # Long enough centred for the app to see the stick let go.
            session.wait(0.1)
            if f"folders: row {name}" in session.expect("folders: row"):
                break
        pad.button("a")
        # The separator before the name is the system's own.
        session.expect(f"{name} (")


def _first_run(session: Session, pad: Gamepad) -> None:
    """A package started with nothing known: the window asks for the dump folder alone, chosen in
    its folder browser, and the picker opens over the dumps found. A folder without a dump is
    refused on the screen. The options then ask for it and the mods folder."""
    session.expect("folders: asking --roms")
    session.wait(2)
    session.shot("ask-roms")
    pad.button("a")
    session.expect("folders: in")
    session.wait(1)
    session.shot("browser-home")
    _browse_to(session, pad, "Empty")
    pad.button("x")
    session.expect("folders: refused --roms")
    session.wait(1)
    session.shot("roms-refused")
    pad.button("a")
    session.expect("folders: in")
    _browse_to(session, pad, "ROM", "3DS")
    session.wait(1)
    session.shot("browser-dumps")
    pad.button("a")
    session.expect("folders: took --roms")
    session.expect("picker: on")
    session.wait(2)
    session.shot("picker")
    pad.stick(32767, 0, 0.3)
    session.expect("picker: on Majora")
    session.wait(1)
    session.shot("picker-second")
    # The options' System row asks again: the dump folder is kept, the mods folder chosen.
    pad.button("x")
    def stick(way: str) -> None:
        pad.stick(*_STICK_WAYS[way], 0.12)
        session.wait(0.1)

    _option_category(session, "folders", stick)
    session.wait(1)
    session.shot("options-folders")
    pad.button("a")
    session.expect("folders: asking --roms")
    session.wait(2)
    session.shot("ask-roms-again")
    pad.button("b")
    session.expect("folders: kept --roms")
    session.expect("folders: asking --mods")
    session.wait(1)
    session.shot("ask-mods")
    session.press([SETUP_UI_CONFIRM])
    session.expect("folders: in")
    _browse_to(session, pad, "Mods")
    session.wait(1)
    session.shot("browser-mods")
    # The first row, "Use this folder", with the mouse.
    session.click(0.5, 0.255)
    session.expect("folders: took --mods")
    session.expect("picker: on")
    session.wait(2)
    session.shot("picker-after-folders")


def _older_desktop(session: Session, pad: Gamepad) -> None:
    """The AppImage on a desktop of the oldest distribution it runs on (desktop_container.py),
    told the dump folder: it unpacks, starts and opens the picker over the dumps."""
    session.expect("picker: on Ocarina", 180)
    session.wait(2)
    session.shot("picker")
    session.key("menu", "right")
    session.expect("picker: on Majora")
    session.wait(1)
    session.shot("picker-second")


def _menu_pad(session: Session, pad: Gamepad) -> None:
    """The menus read the pad by its own button names whatever game was played last: after
    OoT3D, whose set trades X and Y on their way to the game, X still opens the options and
    closes them, and Y does neither."""
    session.expect("picker: on Ocarina")
    session.wait(2)
    pad.button("a")
    session.expect("booting")
    session.wait(15)
    pad.button("guide")
    session.expect("picker: on Ocarina")
    session.wait(2)
    pad.button("y")
    session.quiet("options: open", 2)
    pad.button("x")
    session.expect("options: open", 5)
    session.wait(1)
    session.shot("options-by-x")
    pad.button("y")
    session.quiet("options: closed", 2)
    pad.button("x")
    session.expect("options: closed", 5)
    session.wait(1)
    session.shot("picker-by-x")


def _hotswap(session: Session, pad: Gamepad) -> None:
    """MM3D's mods swapped while it runs: F7 turns the textures off and on, F6 takes the patch out
    and puts it back, F5 reads it again; the game runs on (the log names each swap)."""
    _mm3d(session, pad)
    session.wait(25)
    session.shot("woods")
    for key in ("toggle_textures", "toggle_textures", "toggle_patch", "toggle_patch", "reload_patch"):
        session.key("window", key)
        session.wait(3)
        session.shot(key)


def _picker(session: Session, pad: Gamepad) -> None:
    """The shortcut's picker: keys boot OoT3D and the menu key returns; the pad boots MM3D and Guide
    returns; a click boots OoT3D again."""
    session.wait(8)
    session.shot("picker")
    session.key("menu", "a")
    session.wait(20)
    session.shot("oot3d")
    session.key("window", "menu")
    session.wait(4)
    session.shot("picker-after-oot3d")
    pad.stick(32767, 0, 0.3)
    session.wait(1)
    session.shot("picker-mm3d-selected")
    pad.button("a")
    session.wait(30)
    session.shot("mm3d")
    pad.button("guide")
    session.wait(4)
    session.shot("picker-after-mm3d")
    session.click(0.3, 0.5)
    session.wait(20)
    session.shot("oot3d-from-click")


def _stage(session: Session, pad: Gamepad) -> None:
    """The picker's items (docs/plans/title-stage.md) by keys: the ocarina turns, Right greys it and
    turns the mask, Left goes back, Right and A pick MM3D, which starts then."""
    session.expect("picker: on Ocarina")
    session.wait(1)
    session.shot("ocarina")
    session.wait(1.5)
    session.shot("ocarina-turned")
    session.key("menu", "right")
    session.expect("picker: on Majora")
    session.wait(1)
    session.shot("mask")
    session.wait(1.5)
    session.shot("mask-turned")
    session.key("menu", "left")
    session.expect("picker: on Ocarina")
    session.wait(1)
    session.shot("ocarina-again")
    session.key("menu", "right")
    session.expect("picker: on Majora")
    session.key("menu", "a")
    session.expect("picker: picked Majora")
    session.expect("booting")
    session.wait(20)
    session.shot("mm3d-playing")


# How long the picker takes to read its items before it reads keys.
PICKER_LOADED = 3


def _options(session: Session, pad: Gamepad) -> None:
    """The picker's options: X on MM3D opens them, A turns the cutscene skip off, Up scrolls to the
    Fullscreen row and A and the fullscreen key flip it, and Start then leaves the opening narration
    running."""
    game = session.expect("picker: on ")
    # The stage takes keys once both games are loaded.
    session.wait(PICKER_LOADED)
    while "Majora" not in game:
        session.key("menu", "right")
        game = session.expect("picker: on ")
    session.key("menu", "x")
    def menu(way: str) -> None:
        session.wait(0.2)
        session.key("menu", way)

    _option_category(session, "cutscene_skip", menu, "options")
    session.key("menu", "a")
    session.expect("options: cutscene_skip = Off")
    session.shot("skip-off")
    _option_tabs(session)
    _option_category(session, "fullscreen", menu)
    session.shot("fullscreen-row")
    session.key("menu", "a")
    session.expect("fullscreen off")
    session.shot("fullscreen-off")
    session.key("window", "fullscreen")
    session.expect("fullscreen on")
    menu("b")
    session.expect("options: page closed")
    menu("b")
    session.expect("picker: on ")
    session.shot("picker")
    session.key("menu", "a")
    session.wait(30)
    session.key("name", "start")
    session.wait(12)
    session.key("name", "a")
    session.wait(5)
    session.click_top(*MM3D_SLOT_2)
    session.wait(4)
    session.key("name", "a")
    session.wait(6)
    session.shot("narration")
    session.key("name", "start")
    session.wait(5)
    session.shot("narration-after-start")


def _options_oot3d(session: Session, pad: Gamepad) -> None:
    """The picker's options for OoT3D: X opens them, Down and A turn Quick Text off, the Frame
    interpolation row is there and on, and File 1 then boots with the option written and the
    in-betweens on. Each step waits on the menu's own log line."""
    game = session.expect("picker: on ")
    session.wait(PICKER_LOADED)
    while "Ocarina" not in game:
        session.key("menu", "right")
        game = session.expect("picker: on ")
    session.key("menu", "x")
    def menu(way: str) -> None:
        session.wait(0.2)
        session.key("menu", way)

    _option_category(session, "quick_text", menu, "options")
    session.key("menu", "a")
    session.expect("options: quick_text = Off")
    session.shot("quick-text-off")
    _option_tabs(session)
    _option_category(session, "frame_interpolation", menu)
    session.shot("frame-interpolation-row")
    menu("b")
    session.expect("options: page closed")
    menu("b")
    session.expect("picker: on ")
    session.key("menu", "a")
    session.wait(20)
    session.key("name", "start")
    session.wait(3)
    session.key("name", "a")
    session.wait(2)
    session.key("name", "a")
    session.wait(10)
    session.shot("house")
    session.expect("frame interpolation on")


# Direct launches of one game, and the installed shortcut's picker.
# The interpolation scenarios turn the camera through this many of the app's pacing reports
# (app/src/player.hpp, kPacingReport), wholly in play.
INTERP_REPORTS = 2
INTERP_REPORT_SECONDS = 10
INTERP_TURN = (40, 0)
INTERP_TURN_EVERY = 0.25


def _interp(session: Session, expected: str, file_1: Callable[[Session], None]) -> None:
    """A game's File 1 with the camera turning; the app's pacing reports made wholly in play
    (flips, the in-betweens among them and ticks a second) are kept in pacing.txt."""
    session.expect(f"frame interpolation {expected}", 60)
    file_1(session)
    session.shot("play")
    # The report under way when play starts covers the boot too.
    session.expect("pacing ", INTERP_REPORT_SECONDS + 5)
    turns = round((INTERP_REPORTS * INTERP_REPORT_SECONDS + 1) / INTERP_TURN_EVERY)
    for _ in range(turns):
        session.mouse(*INTERP_TURN)
        session.wait(INTERP_TURN_EVERY)
    session.shot("turned")
    reports = [session.expect("pacing ", INTERP_REPORT_SECONDS) for _ in range(INTERP_REPORTS)]
    (session.out / "pacing.txt").write_text("\n".join(reports) + "\n")


# How long the texture scenarios record play after Link's walk.
INTERP_TEXTURES_SECONDS = 10


def _interp_textures(session: Session, file_1: Callable[[Session], None], walk: float) -> None:
    """A game's File 1 loaded from the title screen with every present recorded (--record), then
    Link walked toward the camera for `walk` seconds: the scene's custom textures decode while it
    plays, and each in-between sits beside the real frames it was made between (presents/)."""
    session.expect("frame interpolation on", 60)
    file_1(session)
    session.key("stick", "down", walk)
    session.wait(INTERP_TEXTURES_SECONDS)


# How far and how often the turning scenarios swing the camera, and for how long they walk.
FAST_TURN = (400, 0)
FAST_TURN_EVERY = 0.2
FAST_TURN_SECONDS = 12


def _interp_turn(session: Session, file_1: Callable[[Session], None]) -> None:
    """A game's File 1 with every present recorded (--record), then the camera swung fast with the
    mouse while Link runs: views the scene's custom textures were not yet drawn in come into the
    in-betweens as the real frames bring them (presents/)."""
    session.expect("frame interpolation on", 60)
    file_1(session)
    for turn in range(round(FAST_TURN_SECONDS / FAST_TURN_EVERY)):
        if turn % 10 == 0:
            session.key("stick", "up", FAST_TURN_EVERY * 5)
        session.mouse(*FAST_TURN)
        session.wait(FAST_TURN_EVERY)


def _file_fade(session: Session, pad: Gamepad) -> None:
    """OoT3D's file select on the widened top screen: A on File 1's Start fades the whole screen,
    its sides and BACK with the middle."""
    session.wait(20)
    session.key("name", "start")
    session.wait(3)
    session.key("name", "a")
    session.wait(2)
    session.shot("file")
    session.key("name", "a")
    session.wait(0.4)
    session.shot("fading")
    session.wait(0.3)
    session.shot("faded")


def _pause_wide(session: Session, pad: Gamepad) -> None:
    """OoT3D's pause screens on the widened top screen: the save prompt's book fills it and BACK
    sits in its corner; B closes it; the item screen is as wide, our inventory above the tabs
    along the bottom and left of the slot column: a click on a cell moves the cursor there, a click
    on BACK in the corner closes it, a click on the Map tab opens the map, and there a click on its
    own Gear tab opens the gear screen."""
    _oot3d_file_1(session)
    session.key("play", "pause")
    session.wait(2)
    session.shot("prompt")
    session.key("name", "b")
    session.wait(1)
    session.shot("closed")
    session.key("play", "item_screen")
    session.wait(2)
    session.shot("items")
    session.click_top(216, 124)
    session.wait(1)
    session.shot("cell")
    session.click_top(30, 222)
    session.wait(2)
    session.shot("back")
    session.key("play", "item_screen")
    session.wait(2)
    session.click_top(215, 224)
    session.wait(2)
    session.shot("map")
    session.click_top(157, 225)
    session.wait(2)
    session.shot("gear")


def _menus_keys(session: Session, pad: Gamepad) -> None:
    """OoT3D's single-screen menus from the keyboard and the pad (issues 0055, 0058, 0059, 0061,
    0062): Tab opens the Items tab, its slots the keyboard's eight; E and Q step to Gear and
    back; Space takes the cursor's item and 8 assigns it to its slot; Backspace closes. On the pad X leaves the menus
    open and B closes them."""
    _oot3d_file_1(session)
    session.key("play", "item_screen")
    session.wait(2)
    session.shot("items")
    session.key("pause", "r")
    session.wait(1)
    session.shot("gear")
    session.key("pause", "l")
    session.wait(1)
    session.shot("items-again")
    session.key("pause", "a")
    session.wait(0.5)
    session.shot("taken")
    session.key("slot", "7")
    session.wait(0.5)
    session.shot("assigned")
    session.key("pause", "r")
    session.wait(1)
    session.key("pause", "r")
    session.wait(1)
    session.key("pause", "r")
    session.wait(1)
    session.shot("songs")
    session.key("pause", "b")
    session.wait(1.5)
    session.shot("closed")
    pad.button("start")
    session.wait(2)
    pad.button("x")
    session.wait(1)
    session.shot("pad-x")
    pad.button("b")
    session.wait(1.5)
    session.shot("pad-b")


def _menus_keys_file(cfg: Config, user: Path, out: Path) -> None:
    _oot3d_slots_file(cfg, user, out)
    _store_options(cfg, user, "oot3d", {"menu_layout": 1})


def _files_mm3d(session: Session, pad: Gamepad) -> None:
    """MM3D's title and file select on the single screen, the game's touch menus drawn on the top
    screen: PRESS START under the logo, the list in the middle; a click on File 1 opens its Start
    page, a click on Options past the touch screen's 320 columns opens the app's options over the
    game, the game's own L-Targeting among their Controls, B twice goes back to the Start page, and
    a click on Return in the corner goes back to the list."""
    session.wait(30)
    session.key("name", "a")
    session.wait(6)
    session.shot("title")
    session.key("name", "start")
    session.wait(8)
    session.shot("files")
    session.click_top(200, 66)
    session.wait(2)
    session.shot("file-1")
    session.click_top(355, 221)
    session.expect("options: open for", 10)

    def menu(way: str) -> None:
        session.wait(0.2)
        session.key("menu", way)

    _option_category(session, "target_hold", menu, "options")
    session.wait(0.5)
    session.shot("options-controls")
    menu("b")
    session.expect("options: closed", 5)
    session.wait(2)
    session.shot("start-page")
    session.click_top(29, 221)
    session.wait(2)
    session.shot("returned")


def _options_mm3d(session: Session, pad: Gamepad) -> None:
    """MM3D's options over its title: the tabs, Warp's page and an area's rows past the foot of the
    screen, Back out of both pages, a tab and a row picked with the mouse and the row changed by a
    second click, and the pad's Back closing them."""
    session.wait(20)
    session.key("window", "settings")
    session.expect("options: open for", 10)

    def arrow(way: str) -> None:
        session.press([way.capitalize()])
        session.wait(0.2)

    _option_category(session, "warp", arrow, "gameplay")
    session.shot("debug")
    session.key("menu", "a")
    session.expect("options: page Warp", 5)
    session.wait(0.5)
    session.shot("warp")
    session.key("menu", "a")
    session.expect("options: page ", 5)
    session.press(["Up"])
    session.wait(0.5)
    session.shot("places-end")
    session.key("menu", "b")
    session.expect("options: page closed", 5)
    session.wait(0.2)
    session.key("menu", "b")
    session.expect("options: page closed", 5)
    # Points of the 426 by 240 window: the first tab, the second row.
    session.click(50 / 426, 16 / 240)
    session.expect("options: category Gameplay", 5)
    session.click(0.5, 65 / 240)
    session.expect("options: row autosave", 5)
    session.click(0.5, 65 / 240)
    session.expect("options: autosave = ", 5)
    session.shot("clicked")
    pad.button("rb")
    session.expect("options: category ", 5)
    session.wait(0.5)
    session.shot("pad")
    pad.button("b")
    session.expect("options: closed", 5)


def _name_mm3d(session: Session, pad: Gamepad) -> None:
    """A new MM3D file: the game's name request opens the app's keyboard screen, a typed name is
    taken, and the file starts with it. In play the item screen opens and Escape closes it, without
    the app's options."""
    session.wait(30)
    session.key("name", "a")
    session.wait(6)
    session.key("name", "start")
    session.wait(8)
    session.key("name", "start")
    session.wait(6)
    session.shot("files")
    session.key("name", "a")
    session.expect("keyboard: open", 15)
    session.wait(1)
    session.shot("keyboard")
    session.type("Mira")
    session.wait(0.5)
    session.shot("typed")
    session.press(["Return"])
    session.expect("keyboard: closed", 5)
    session.wait(5)
    session.shot("named")
    session.key("name", "a")
    # Its opening scenes, skipped; in play the free camera takes the mouse.
    for _ in range(2):
        session.wait(5)
        session.key("name", "start")
    session.expect("mouse captured", 20)
    session.wait(3)
    session.key("name", "start")
    session.wait(5)
    session.shot("play")
    session.key("play", "item_screen")
    session.wait(2)
    session.shot("items")
    session.key("window", "settings")
    session.quiet("options: open", 2)
    session.shot("closed")


_STICK_WAYS = {"up": (0, -32767), "down": (0, 32767), "right": (32767, 0)}


def _option_category(session: Session, row: str, press: Callable[[str], object],
                     shot: str | None = None) -> None:
    """From the open options, goes tab by tab to the category that lists `row`, opens its submenu
    when it is in one, and presses "down" (with `press`) to the row, each step waiting on the menu's log line."""
    def step(way: str) -> None:
        # A press right after a release would read as held.
        session.wait(0.2)
        press(way)

    line = session.expect("options: category ", 5)
    if shot is not None:
        session.wait(0.5)
        session.shot(shot)
    for _ in range(8):
        listed = line.split("options: category ", 1)[1].split(":", 1)[1].split()
        submenu = next((entry.split("/")[0] for entry in listed if row in entry.split("/")[1:]), None)
        if row in listed or submenu:
            break
        session.wait(0.2)
        session.key("menu", "next")
        line = session.expect("options: category ", 5)
    else:
        raise RuntimeError(f"the options have no category with {row}")
    if submenu:
        while not session.expect("options: row ", 5).endswith(f"options: row {submenu}"):
            step("down")
        session.wait(0.2)
        session.key("menu", "a")
        session.expect("options: page ", 5)
    while not session.expect("options: row ", 5).endswith(f"options: row {row}"):
        step("down")


def _option_tabs(session: Session) -> None:
    """The options' next tab, for a row of another category than the last one looked for."""
    session.wait(0.2)
    session.key("menu", "next")


def _settings(session: Session, pad: Gamepad) -> None:
    """OoT3D in play: Esc holds the game for its options; a bigger HUD and another resolution take
    effect when Esc closes them, on the same game; the pad's View opens them and B closes them;
    Enter is the game's Start (its save prompt) and Tab its item screen, as before."""
    _oot3d_file_1(session)
    session.shot("play")
    session.key("window", "settings")
    session.expect("options: open for", 10)
    def arrow(way: str) -> None:
        session.press([way.capitalize()])
        session.wait(0.2)

    _option_category(session, "hud_size", arrow, "options")
    session.press(["Right"])
    session.expect("options: hud_size = ", 5)
    _option_tabs(session)
    _option_category(session, "resolution", arrow)
    session.wait(0.5)
    session.shot("picture")
    session.press(["Right"])
    session.expect("options: resolution = ", 5)
    session.wait(0.5)
    session.shot("options-changed")
    session.key("window", "settings")
    session.expect("options: closed", 5)
    session.wait(2)
    session.shot("play-changed")
    pad.button("select")
    session.expect("options: open for", 10)
    session.wait(0.5)
    session.shot("pad-options")
    pad.button("b")
    session.expect("options: closed", 5)
    session.wait(2)
    session.shot("pad-play")
    session.key("play", "pause")
    session.wait(2)
    session.shot("save-prompt")
    session.key("name", "b")
    session.wait(2)
    session.key("play", "item_screen")
    session.wait(2)
    session.shot("item-screen")


def _report(session: Session, pad: Gamepad) -> None:
    """OoT3D in play: the report key holds the game for the bug report form and frees the mouse
    from the camera, so its cursor shows over the pictures; Escape cancels and leaves nothing; a
    second report typed (Backspace taking back a letter, not leaving) and saved with Ctrl+Enter is a
    folder with the report, both screens, the state and the core's log, and the game plays on with
    the mouse the camera's again."""
    _oot3d_file_1(session)
    session.key("window", "report")
    session.expect("[report] open", 10)
    session.expect("mouse released", 5)
    session.shot("form")
    session.press(["Escape"])
    session.expect("[report] cancelled", 10)
    session.expect("mouse captured", 5)
    session.wait(1)
    session.key("window", "report")
    session.expect("[report] open", 10)
    session.type("Link walks into the wallx")
    session.press(["BackSpace"])
    session.wait(0.5)
    session.shot("typed")
    session.press(["Control_L", "Return"])
    line = session.expect("[report] saved", 10)
    folder = Path(line.split("[report] saved ", 1)[1].strip())
    session.shot("saved")
    names = sorted(p.name for p in folder.iterdir())
    if names != ["README.md", "report.json", "screens.png", "state.state", "z3d_core.log"]:
        raise RuntimeError(f"the report holds {names}")
    report = json.loads((folder / "report.json").read_text())
    # The form has one field, what happened; it is the report's summary.
    if report["summary"] != "Link walks into the wall":
        raise RuntimeError(f"the report says {report['summary']!r}")
    if any(p.name.endswith(".draft") for p in folder.parent.iterdir()):
        raise RuntimeError("a draft was left behind")
    session.wait(2)
    session.shot("playing")


# A mouse at its polling rate: small moves, often.
SMOOTH_AIM = (4, 0)
SMOOTH_AIM_EVERY = 0.008
SMOOTH_AIM_SECONDS = 3


def _aim_smooth(session: Session, file_1: Callable[[Session], None]) -> None:
    """OoT3D with every present recorded (--record): the mouse turns the free camera right at a
    steady rate, as a mouse's polling sends it, then slot 1 aims the Slingshot and it turns the
    aim the same way: the view should turn as steadily from present to present both times
    (presents/)."""
    session.expect("frame interpolation on", 60)
    file_1(session)
    _smooth_turn(session)
    session.key("slot", "0")
    session.expect("mouse aim:")
    session.wait(1.5)
    _smooth_turn(session)


def _smooth_turn(session: Session) -> None:
    end = time.monotonic() + SMOOTH_AIM_SECONDS
    while time.monotonic() < end:
        session.mouse(*SMOOTH_AIM)
        time.sleep(SMOOTH_AIM_EVERY)
    session.wait(1)


# A stick held this far turns the aim about 37 degrees a second (app/src/stick_aim.cpp), and for this
# long, of which the presents after the first quarter are judged.
STICK_AIM = 20000
STICK_AIM_SECONDS = 1.2
# The parts of the picture that show the turn: the plain look's background, and with an item aimed
# the background beside it and the item in hand.
LOOK_VIEW = (0.25, 0.05, 0.75, 0.45)
AIMED_PARTS = {"oot3d": ((0.03, 0.24, 0.40, 0.66), (0.60, 0.52, 0.84, 0.80)),
               "mm3d": ((0.36, 0.08, 0.72, 0.40), (0.17, 0.32, 0.40, 0.56))}
# A turning view's step from present to present is within this share of the middle one, and the item
# in hand moves less than this many pixels, for all but one present in ten: a busy machine drops some.
EVEN_STEP = 0.25
STILL_ITEM = 0.5
STEADY_PRESENTS = 0.9
# The newest presents, which the app's writers may still be at.
IN_WRITING = 3


def _presents(session: Session) -> list[Path]:
    return sorted((session.out / "presents").glob("*.png"))


def _stick_turn(session: Session, pad: Gamepad, side: str, x: int, y: int) -> list[Path]:
    """The presents of a turn by one stick, which then turns the aim back."""
    first = len(_presents(session))
    pad.lean(side, x, y)
    session.wait(STICK_AIM_SECONDS)
    shown = _presents(session)[first:]
    pad.lean(side, -x, -y)
    session.wait(STICK_AIM_SECONDS)
    pad.lean(side, 0, 0)
    session.wait(1)
    return shown[len(shown) // 4:-IN_WRITING]


def _steady(session: Session, name: str, steps: list[float], turns: bool) -> None:
    """The view's steps are even and go the way of the stick, or the item in hand is still."""
    middle = statistics.median(steps)
    with (session.out / "steps.txt").open("a") as kept:
        kept.write(f"{name}: middle {middle:.2f}: {' '.join(f'{step:.2f}' for step in steps)}\n")
    if turns and middle < 1:
        raise RuntimeError(f"{name}: the view did not turn with the stick: {middle:.2f} pixels a present")
    near = [abs(step - middle) <= EVEN_STEP * middle if turns else abs(step) <= STILL_ITEM for step in steps]
    if sum(near) < STEADY_PRESENTS * len(near):
        raise RuntimeError(f"{name}: {len(near) - sum(near)} of {len(near)} presents are uneven (steps.txt)")


def _aim_stick(session: Session, pad: Gamepad, game: str, file_1: Callable[[Session], None]) -> None:
    """Every present recorded (--record): each stick turns the first-person view right and then the
    aimed item's up, evenly from present to present, while the item in hand stays where it is."""
    session.expect("frame interpolation on", 60)
    file_1(session)
    session.key("play", "first_person")
    session.expect("mouse aim:")
    session.wait(1.5)
    for side in ("left", "right"):
        shown = _stick_turn(session, pad, side, STICK_AIM, 0)
        _steady(session, f"look, {side} stick right", [x for x, _ in picture_shift.shifts(shown, LOOK_VIEW)], True)
    session.key("play", "action")
    session.expect("mouse camera:")
    session.wait(1.5)
    session.key("slot", "0")
    session.expect("mouse aim:")
    session.wait(1.5)
    view, item = AIMED_PARTS[game]
    for side in ("left", "right"):
        shown = _stick_turn(session, pad, side, 0, -STICK_AIM)
        _steady(session, f"aimed, {side} stick up", [-y for _, y in picture_shift.shifts(shown, view)], True)
        _steady(session, f"item in hand, {side} stick up", [y for _, y in picture_shift.shifts(shown, item)], False)


# Routes through several scenes (tools/z3dmods/routes/): the circle pad a harness walk held from the
# scenario's File 1, [x, y, seconds] each ([0, 0, s] a wait), and ["mouse", dx, seconds] turns.
ROUTES = Path(__file__).parent / "routes"
INTERP_SCENES_SETTLE_SECONDS = 10


def _interp_scenes(session: Session, pad: Gamepad, file_1: Callable[[Session], None], route: str) -> None:
    """A game's File 1 with every present recorded (--record), then a route through several scenes,
    the camera swung fast and back after each load: the in-betweens beside each load show whether
    the next scene's custom textures came in later than its real frames' (presents/). The holds
    play open-loop on wall-clock time, so the window can leave the route after a few loads."""
    session.expect("frame interpolation on", 60)
    # Attached before the route: attaching takes seconds the recorded holds do not wait for.
    pad.steer(0, 0)
    file_1(session)
    # The routes start from Link standing after the scene's title card, which a window reaches later.
    session.wait(INTERP_SCENES_SETTLE_SECONDS)
    for x, y, seconds in json.loads((ROUTES / route).read_text())["route"]:
        if x == "mouse":
            session.mouse(y, 0)
        else:
            pad.steer(x, y)
        session.wait(seconds)
    pad.steer(0, 0)
    session.wait(INTERP_TEXTURES_SECONDS)


# The Debug scenarios' warps, (area, place) as the menu lists them: the first is filmed, the
# second is asked while the scene still changes and refused, then asked again once it is up.
DEBUG_WARPS = {"oot3d": (("Towns", "Kakariko Village"), ("Overworld", "Lake Hylia")),
               "mm3d": (("Overworld", "Termina Field"), ("Towns", "West Clock Town"))}
# The Time row's choice each Debug scenario sets: how many Rights from the first.
DEBUG_TIMES = {"oot3d": 1, "mm3d": 2}
# How long the arrival is filmed, in shots one after another.
DEBUG_CLIP_SECONDS = 8
# Refill asked again after a refusal (an arrival cutscene still holding Link), each a few seconds on.
DEBUG_REFILL_TRIES = 5


def _debug_open(session: Session, row: str) -> None:
    """Esc's options over the game, the Debug category's `row` selected."""
    session.key("window", "settings")
    session.expect("options: open for", 10)

    def arrow(way: str) -> None:
        session.press([way.capitalize()])
        session.wait(0.2)

    _option_category(session, row, arrow)


def _debug_pick(session: Session, kind: str, name: str) -> None:
    """Down through an open page's rows until the `kind`:`name` row is selected."""
    line = session.expect("options: row ", 5)
    while not line.endswith(f"options: row {kind}:{name}"):
        session.press(["Down"])
        line = session.expect("options: row ", 5)
        session.wait(0.15)


def _debug_warp(session: Session, area: str, place: str, shots: bool) -> None:
    """From Debug's Warp row: the area's page, the place, A. Each A waits a moment after the
    press before it: one right after a release would read as held."""
    session.wait(0.25)
    session.key("menu", "a")
    session.expect("options: page Warp:", 5)
    if shots:
        session.wait(0.4)
        session.shot("warp-areas")
    _debug_pick(session, "area", area)
    session.wait(0.25)
    session.key("menu", "a")
    session.expect(f"options: page {area}:", 5)
    _debug_pick(session, "place", place)
    if shots:
        session.wait(0.4)
        session.shot("warp-places")
    session.wait(0.25)
    session.key("menu", "a")


def _debug_save_file(session: Session, game: str) -> str:
    """File 1's save as the game last wrote it: when, and the entrance it holds (OoT3D's
    SaveContext.entranceIndex at its start, MM3D's statue entrance, decomp docs/save.md)."""
    low = GameSet.named(config.REPO, game).title_id[8:].lower()
    folder = next((session.out / "user").rglob(f"title/*/{low}/data/00000001"))
    path = folder / ("save00.bin" if game == "oot3d" else "save0.bin")
    data = path.read_bytes()
    entrance = int.from_bytes(data[0:4] if game == "oot3d" else data[0x351C:0x351E], "little")
    return f"{path.name} written {time.ctime(path.stat().st_mtime)} entrance 0x{entrance:04X}"


def _debug(session: Session, pad: Gamepad, game: str, file_1: Callable[[Session], None]) -> None:
    """A game's File 1 in play, autosave on: Esc's options, Debug, Warp, an area, a place: the
    menu closes and the game's own scene change takes Link there, filmed shot after shot
    (clip-*). In the scene: the HUD, a walk, Refill and the Time row; the second warp asked
    while the first's scene change still runs is refused with the reason under the rows, then
    asked again; the state slot saves, Link walks off, and it loads back. save.txt is File 1's
    save as autosave wrote it after each warp."""
    (first_area, first_place), (second_area, second_place) = DEBUG_WARPS[game]
    file_1(session)
    session.shot("play")
    _debug_open(session, "warp")
    session.wait(0.4)
    session.shot("debug")
    _debug_warp(session, first_area, first_place, True)
    session.expect(f"debug: warp to {first_place}", 5)
    session.expect("options: closed", 5)
    end = time.monotonic() + DEBUG_CLIP_SECONDS
    while time.monotonic() < end:
        session.shot("clip")
    session.wait(4)
    session.shot("arrived")
    saves = [f"after {first_place}: {_debug_save_file(session, game)}"]
    session.key("stick", "up", 1.0)
    session.wait(1)
    session.shot("walked")
    # The place's arrival cutscene (Termina Field's) can still hold Link on a slow host: Refill is
    # then refused with its reason, and asked again once the game is back in plain play.
    for attempt in range(DEBUG_REFILL_TRIES):
        _debug_open(session, "refill")
        session.key("menu", "a")
        line = session.expect("debug: ", 5)
        if "debug: refill" in line:
            break
        if "refused: " not in line or attempt == DEBUG_REFILL_TRIES - 1:
            raise RuntimeError(f"Refill: {line}")
        session.key("window", "settings")
        session.expect("options: closed", 5)
        session.wait(3)
    session.expect("options: closed", 5)
    session.wait(1)
    session.shot("refilled")
    _debug_open(session, "time")
    for _ in range(DEBUG_TIMES[game]):
        session.press(["Right"])
        session.expect("options: time = ", 5)
        session.wait(0.2)
    session.wait(0.4)
    session.shot("time-row")
    session.key("menu", "a")
    session.expect("debug: time ", 5)
    session.expect("options: closed", 5)
    # A warp asked while the Time row's scene change runs: refused, the reason under the rows,
    # then asked again once it is over. The menu's steps can outlast the scene change, and the
    # warp then goes the first time; refused.txt says which.
    _debug_open(session, "warp")
    session.wait(0.4)
    session.shot("refusing")
    _debug_warp(session, second_area, second_place, False)
    first = session.expect("debug: ", 5)
    (session.out / "refused.txt").write_text(first.split("[menu", 1)[-1] + "\n")
    if "refused: " in first:
        session.wait(0.4)
        session.shot("refused")
        session.key("window", "settings")
        session.expect("options: closed", 5)
        # MM3D's new night shows the game's own day card, which holds Link (Busy) for a while.
        session.wait(14)
        session.shot("time-set")
        _debug_open(session, "warp")
        _debug_warp(session, second_area, second_place, False)
        session.expect(f"debug: warp to {second_place}", 5)
    session.expect("options: closed", 5)
    session.wait(10)
    session.shot("second-warp")
    saves.append(f"after {second_place}: {_debug_save_file(session, game)}")
    _debug_open(session, "save_state")
    session.key("menu", "a")
    session.expect("debug: state saved", 30)
    session.expect("options: closed", 5)
    session.key("stick", "down", 1.5)
    session.wait(1)
    session.shot("walked-off")
    _debug_open(session, "load_state")
    session.wait(0.4)
    session.shot("load-row")
    session.key("menu", "a")
    loaded = session.expect("debug: ", 30)
    # A core built without its revision (GIT_REV UNKNOWN) refuses every state it made.
    saves.append(loaded.split("[menu", 1)[-1])
    (session.out / "save.txt").write_text("\n".join(saves) + "\n")
    if "state loaded" not in loaded:
        session.key("window", "settings")
    session.expect("options: closed", 5)
    session.wait(2)
    session.shot("state-loaded")


# File select by touch: File 1 in the list, then its Start.
TOUCH_FILE_1 = (200, 71)
TOUCH_START = {"oot3d": (198, 132), "mm3d": (131, 222)}
# The menus' Back, in their bottom left corner.
TOUCH_BACK = (28, 220)
# What a finger finds in play whatever Link holds.
TOUCH_PLAY = {"sword", "action", "shield", "target", "item_screen", "map", "first_person", "options"}
# The free side of the screen a drag turns the view on, and where the stick's thumb lands.
TOUCH_FREE = (0.62, 0.35)
TOUCH_THUMB = (0.2, 0.72)
# The bow and the bombs on MM3D's item screen.
TOUCH_ITEMS_MM3D = ((127, 52), (271, 52))
TOUCH_ITEMS_OOT3D = ((127, 60),)
# A menu's opening, whose images load the first time, and an item's flight to its slot.
TOUCH_MENU_OPENS = 4
TOUCH_ITEM_LANDS = 1.5
# How little two pictures half a second apart differ once the camera has settled, and how often to look.
TOUCH_SETTLED = 5
TOUCH_SETTLE_LOOKS = 10


def _touch_files(session: Session, fingers: Fingers) -> None:
    """From the boot to file select by touch: the title's Start button."""
    deadline = time.monotonic() + FILE_1_WITHIN
    started = False
    while not (started and "start" not in fingers.buttons()):
        if time.monotonic() > deadline:
            raise RuntimeError(f"file select did not open within {FILE_1_WITHIN}s")
        if "start" in fingers.buttons():
            started = True
            fingers.press("start")
        else:
            fingers.tap(0.5, 0.5)
        session.wait(2)
    session.wait(2)
    session.shot("files")


def _touch_file_1(session: Session, fingers: Fingers, game: str) -> None:
    """From the boot to File 1 in play by touch: File 1 and its Start where the game draws them."""
    _touch_files(session, fingers)
    fingers.tap_top(*TOUCH_FILE_1)
    session.wait(3)
    session.shot("file-1")
    fingers.tap_top(*TOUCH_START[game])
    session.expect("the screen is for play", 60)
    fingers.place("sword", 30)
    session.wait(4)


def _touch_only(fingers: Fingers, wanted: set[str]) -> None:
    missing = wanted - fingers.buttons().keys()
    if missing:
        raise RuntimeError(f"no touch button {sorted(missing)}; up are {sorted(fingers.buttons())}")


def _touch_play(session: Session, pad: Gamepad, fingers: Fingers, way: float) -> None:
    """Play's moves by finger: the stick, the camera, the sword, a target held under it, the
    shield, a roll on the action, the first person, and the pad taking over and giving back. `way` is
    where the stick leans, as a share of the window's height: -0.12 ahead, 0.12 back, to a free floor."""
    _touch_only(fingers, TOUCH_PLAY)
    session.shot("play")
    x, y = TOUCH_THUMB
    fingers.down(x, y)
    fingers.slide((x, y), (x, y + way), 0.15)
    session.wait(0.5)
    session.shot("walking")
    fingers.press("action", finger=2)
    session.wait(0.2)
    session.shot("roll")
    fingers.up(x, y + way)
    # The camera settles behind Link after the roll.
    session.wait(4)
    last = session.shot("camera-before")
    for _ in range(TOUCH_SETTLE_LOOKS):
        before = last
        session.wait(0.5)
        still = _picture_change(before, last := session.shot("camera-still"))
        if still <= TOUCH_SETTLED:
            break
    fingers.drag(TOUCH_FREE, (TOUCH_FREE[0] + 0.15, TOUCH_FREE[1]))
    session.wait(0.5)
    turned = _picture_change(last, session.shot("camera-turned"))
    if turned <= TURN_OVER_STILL * still:
        raise RuntimeError(f"the view did not turn: the picture changed {turned:.2f}, {still:.2f} without a finger")
    fingers.press("sword")
    session.wait(0.15)
    session.shot("sword")
    session.wait(1.5)
    fingers.hold("target", True)
    session.wait(0.6)
    session.shot("target-held")
    fingers.press("sword", finger=2)
    session.wait(0.15)
    session.shot("target-held-sword")
    fingers.hold("target", False)
    session.wait(1.5)
    session.shot("target-let-go")
    fingers.hold("shield", True)
    session.wait(0.6)
    session.shot("shield-held")
    fingers.hold("shield", False)
    session.wait(1)
    fingers.press("first_person")
    session.wait(1)
    session.shot("first-person")
    fingers.drag(TOUCH_FREE, (TOUCH_FREE[0] + 0.1, TOUCH_FREE[1]))
    session.wait(0.5)
    session.shot("first-person-turned")
    # The stick turns the look too, right, and no further once it is let go.
    fingers.down(x, y)
    fingers.slide((x, y), (x + 0.06, y), 0.15)
    session.wait(0.5)
    fingers.up(x + 0.06, y)
    session.wait(0.5)
    session.shot("first-person-by-stick")
    session.wait(0.5)
    session.shot("first-person-still")
    fingers.press("first_person")
    session.wait(1.5)
    # A stick still held when the pad takes over is let go: Link stands.
    fingers.down(x, y)
    fingers.slide((x, y), (x, y + 0.12), 0.15)
    session.wait(0.4)
    pad.button("rs")
    session.wait(1)
    session.shot("pad-took-over")
    if fingers.buttons():
        raise RuntimeError(f"the pad left touch buttons up: {sorted(fingers.buttons())}")
    session.wait(0.5)
    session.shot("pad-stands")
    fingers.up(x, y + 0.12)
    pad.button("rs")
    session.wait(1)
    fingers.tap(0.5, 0.5)
    session.wait(1)
    _touch_only(fingers, TOUCH_PLAY)
    session.shot("touch-again")


def _touch_menus(session: Session, fingers: Fingers, items: tuple[tuple[int, int], ...]) -> None:
    """The item screen opened, an item tapped and put on a slot for each of `items`, Back; the
    first is used in play; the map and the options opened and closed."""
    fingers.press("item_screen")
    fingers.place("slot0", 15)
    session.wait(1)
    session.shot("item-screen")
    for slot, item in enumerate(items):
        fingers.tap_top(*item)
        session.wait(1)
        session.shot(f"item-{slot}-tapped")
        fingers.press(f"slot{slot}")
        session.wait(TOUCH_ITEM_LANDS)
        session.shot(f"item-{slot}-on-slot")
    fingers.tap_top(*TOUCH_BACK)
    fingers.place("sword", 10)
    session.wait(1)
    session.shot("play-slots")
    _touch_only(fingers, {f"slot{slot}" for slot in range(len(items))})
    fingers.press("slot0")
    session.wait(1.5)
    session.shot("used-slot-0")
    fingers.press("sword", 0.8)
    session.wait(0.6)
    session.shot("used-then-sword")
    fingers.press("action")
    session.wait(2)
    fingers.press("map")
    session.wait(TOUCH_MENU_OPENS)
    session.shot("map")
    fingers.tap_top(*TOUCH_BACK)
    fingers.place("sword", 10)
    session.wait(1)
    fingers.press("options")
    session.expect("options: open for", 10)
    session.wait(1)
    session.shot("options")


def _touch(session: Session, pad: Gamepad) -> None:
    """OoT3D by touch, from the title to play and back out of its menus."""
    fingers = Fingers(session)
    _touch_file_1(session, fingers, "oot3d")
    _touch_play(session, pad, fingers, -0.12)
    _touch_menus(session, fingers, TOUCH_ITEMS_OOT3D)


def _touch_mm3d(session: Session, pad: Gamepad) -> None:
    """MM3D by touch, as _touch."""
    fingers = Fingers(session)
    _touch_file_1(session, fingers, "mm3d")
    _touch_play(session, pad, fingers, 0.12)
    _touch_menus(session, fingers, TOUCH_ITEMS_MM3D)


def _touch_statue_mm3d(session: Session, fingers: Fingers) -> None:
    """The owl statue File 1 stands before: the action reads it, and taps anywhere go on until its
    text is over."""
    # Up to where the action reads it.
    fingers.drag(TOUCH_THUMB, (TOUCH_THUMB[0], TOUCH_THUMB[1] - 0.12), 0.6)
    session.wait(1)
    fingers.press("action")
    session.expect("the screen is for text", 5)
    session.wait(1.5)
    session.shot("text")
    for _ in range(12):
        fingers.tap(0.7, 0.5)
        try:
            session.expect("the screen is for play", 1.5)
        except RuntimeError:
            continue
        session.wait(1)
        session.shot("text-over")
        return
    raise RuntimeError("taps did not end the statue's text")


# The ocarina's slot in both games' slots files.
TOUCH_OCARINA = "slot5"
# Where the ocarina's screen draws its notes (X, Y and B's), its song list's button and what puts it away.
TOUCH_NOTES = {"oot3d": ((318, 67), (336, 48), (353, 67)), "mm3d": ((92, 68), (63, 98), (121, 98))}
TOUCH_SONG_LIST = {"oot3d": (381, 85), "mm3d": (164, 126)}
# The notes, twice over, of Zelda's Lullaby and of Epona's Song, which a town takes without a cutscene.
TOUCH_SONG = {"oot3d": (0, 2, 1), "mm3d": (2, 0, 1)}
TOUCH_OCARINA_AWAY = {"oot3d": (299, 87), "mm3d": TOUCH_BACK}


def _touch_ocarina(session: Session, pad: Gamepad, game: str) -> None:
    """The ocarina taken out by its slot and played by taps on its notes, its song list opened and
    left by its Back, and the ocarina put away by a tap where it says so."""
    fingers = Fingers(session)
    _touch_file_1(session, fingers, game)
    if game == "mm3d":
        _touch_statue_mm3d(session, fingers)
        # Away from the statue, which the ocarina would wake.
        fingers.drag(TOUCH_THUMB, (TOUCH_THUMB[0], TOUCH_THUMB[1] + 0.14), 0.8)
        session.wait(1)
    fingers.press(TOUCH_OCARINA)
    session.wait(3)
    session.shot("ocarina")
    for shot, place in enumerate(TOUCH_NOTES[game]):
        fingers.tap_top(*place)
        session.wait(0.3)
        session.shot(f"note-{shot}")
    # A tune of no song is over by now.
    session.wait(4)
    fingers.tap_top(*TOUCH_SONG_LIST[game])
    fingers.place("slot0", 10)
    session.wait(1)
    session.shot("song-list")
    fingers.press("slot0")
    session.wait(1)
    session.shot("song-on-slot")
    fingers.tap_top(*TOUCH_BACK)
    session.wait(2)
    session.shot("song-list-left")
    # The list left has put the ocarina away.
    fingers.press(TOUCH_OCARINA)
    session.wait(3)
    fingers.tap_top(*TOUCH_OCARINA_AWAY[game])
    fingers.place("sword", 10)
    session.wait(1)
    session.shot("put-away")
    fingers.press(TOUCH_OCARINA)
    session.wait(3)
    for note in TOUCH_SONG[game] * 2:
        fingers.tap_top(*TOUCH_NOTES[game][note])
        session.wait(0.35)
    session.shot("song-notes")
    session.wait(2.5)
    session.shot("song-played")


def _touch_name_key(fingers: Fingers, session: Session, row: int, column: float) -> None:
    """A key of the app's keyboard screen (app/src/keyboard_screen.cpp): its rows are a tenth of the
    window's height apart, and so are its ten columns."""
    _, width, height = session.window()
    fingers.tap(0.5 + (column - 4.5) * 0.1 * height / width, 0.38 + (row + 0.5) * 0.1)
    session.wait(0.2)


def _touch_name_mm3d(session: Session, pad: Gamepad) -> None:
    """A new MM3D file by touch: its name on the app's keyboard screen, then its opening, skipped
    and tapped through to play."""
    fingers = Fingers(session)
    _touch_files(session, fingers)
    fingers.tap_top(*TOUCH_FILE_1)
    session.expect("keyboard: open", 15)
    session.wait(1)
    session.shot("keyboard")
    for row, column in ((3, 6), (1, 7), (1, 3), (2, 0)):
        _touch_name_key(fingers, session, row, column)
    session.shot("typed")
    _touch_name_key(fingers, session, 4, 8.5)
    session.expect("keyboard: closed", 5)
    session.wait(5)
    session.shot("named")
    fingers.tap_top(*TOUCH_FILE_1)
    session.wait(3)
    session.shot("file-1")
    fingers.tap_top(*TOUCH_START["mm3d"])
    for step in range(20):
        session.wait(3)
        up = fingers.buttons()
        if "sword" in up:
            session.shot("play")
            return
        if step in (1, 3, 6, 10):
            session.shot(f"opening-{step}")
        if "start" in up:
            fingers.tap(*up["start"])
        else:
            fingers.tap(0.7, 0.5)
    raise RuntimeError("the new file did not reach play")


def _touch_picker(session: Session, pad: Gamepad) -> None:
    """The title picker by touch: a tap on the other game moves to it, a tap on the game that is
    selected plays it, and its options open from its own hint."""
    fingers = Fingers(session)
    session.expect("picker: on Ocarina")
    session.wait(PICKER_LOADED)
    fingers.tap(0.8, 0.5)
    session.expect("picker: on Majora", 5)
    session.wait(1.5)
    session.shot("mm3d-selected")
    fingers.tap(0.7, 0.5)
    session.expect("picker: picked Majora", 5)
    session.expect("booting", 20)
    session.wait(5)
    session.shot("mm3d")


# An item's cell on the single-screen menus and their first slot; the header's tabs.
TOUCH_TAB_ITEM = {"oot3d": ((119, 50), (212, 172)), "mm3d": ((146, 50), (215, 164))}
TOUCH_TAB_FIRST = 48
TOUCH_TAB_PITCH = 56


def _touch_tabs(session: Session, pad: Gamepad, game: str) -> None:
    """The single-screen menus by touch: an item tapped, put on the first slot by a tap there, and
    the other tabs along the header tapped."""
    fingers = Fingers(session)
    _touch_file_1(session, fingers, game)
    fingers.press("item_screen")
    session.wait(TOUCH_MENU_OPENS)
    session.shot("items")
    item, slot = TOUCH_TAB_ITEM[game]
    fingers.tap_top(*item)
    session.wait(1)
    session.shot("item-tapped")
    fingers.tap_top(*slot)
    session.wait(1)
    session.shot("on-slot")
    for tab in range(1, 5):
        fingers.tap_top(TOUCH_TAB_FIRST + tab * TOUCH_TAB_PITCH, 16)
        session.wait(1.5)
        session.shot(f"tab-{tab}")


DIRECT = {"touch-ocarina": lambda session, pad: _touch_ocarina(session, pad, "oot3d"),
          "touch-ocarina-mm3d": lambda session, pad: _touch_ocarina(session, pad, "mm3d"),
          "touch-tabs": lambda session, pad: _touch_tabs(session, pad, "oot3d"),
          "touch-tabs-mm3d": lambda session, pad: _touch_tabs(session, pad, "mm3d"),
          "touch-name-mm3d": _touch_name_mm3d, "touch": _touch, "touch-mm3d": _touch_mm3d, "touch-phone": _touch, "touch-phone-mm3d": _touch_mm3d, "options-mm3d": _options_mm3d, "name-mm3d": _name_mm3d, "oot3d": _oot3d, "mm3d": _mm3d, "verbs-mm3d": _verbs_mm3d, "gaps": _gaps, "notebook-mm3d": _notebook_mm3d, "map-zoom-mm3d": _map_zoom_mm3d, "masks-mm3d": _masks_mm3d, "autosave-mm3d": _mm3d_reload, "camera": _camera, "camera-mm3d": _camera_mm3d, "hotswap": _hotswap, "slots": _slots, "slots-small": _slots,
          "slots-mm3d": _slots_mm3d, "slots-mm3d-small": _slots_mm3d, "aim": _aim, "view-hold": _view_hold, "shield-key": _shield_key, "aim-mm3d": _aim_mm3d,
          "aim-fast": _aim_fast, "camera-fast": _camera_fast, "camera-mq": _camera, "fire": _fire,
          "fire-mm3d": _fire_mm3d, "interp": lambda session, pad: _interp(session, "on", _oot3d_file_1),
          "interp-off": lambda session, pad: _interp(session, "off", _oot3d_file_1),
          "interp-mm3d": lambda session, pad: _interp(session, "on", _mm3d_file_1),
          "interp-textures": lambda session, pad: _interp_textures(session, _oot3d_file_1, 4),
          "interp-textures-mm3d": lambda session, pad: _interp_textures(session, _mm3d_file_1, 6),
          "interp-turn": lambda session, pad: _interp_turn(session, _oot3d_file_1),
          "aim-smooth": lambda session, pad: _aim_smooth(session, _oot3d_file_1),
          "aim-stick": lambda session, pad: _aim_stick(session, pad, "oot3d", _oot3d_file_1),
          "aim-stick-mm3d": lambda session, pad: _aim_stick(session, pad, "mm3d", _mm3d_file_1),
          "report": _report,
          "settings": _settings,
          "file-fade": _file_fade,
          "pause-wide": _pause_wide,
          "menus-keys": _menus_keys,
          "files-mm3d": _files_mm3d,
          "interp-turn-mm3d": lambda session, pad: _interp_turn(session, _mm3d_file_1),
          "debug": lambda session, pad: _debug(session, pad, "oot3d", _oot3d_file_1),
          "debug-mm3d": lambda session, pad: _debug(session, pad, "mm3d", _mm3d_file_1),
          "interp-scenes": lambda session, pad: _interp_scenes(session, pad, _oot3d_file_1, "oot3d-kokiri.json"),
          "interp-scenes-mm3d": lambda session, pad: _interp_scenes(session, pad, _mm3d_file_1,
                                                                    "mm3d-clock-town.json")}
# The game a direct scenario launches, when it is not the scenario's name.
DIRECT_GAME = {"touch-ocarina": "oot3d", "touch-ocarina-mm3d": "mm3d", "touch-tabs": "oot3d", "touch-tabs-mm3d": "mm3d", "touch-name-mm3d": "mm3d", "touch": "oot3d", "touch-mm3d": "mm3d", "touch-phone": "oot3d", "touch-phone-mm3d": "mm3d", "options-mm3d": "mm3d", "name-mm3d": "mm3d", "hotswap": "mm3d", "slots": "oot3d", "slots-small": "oot3d", "slots-mm3d": "mm3d", "slots-mm3d-small": "mm3d",
               "aim": "oot3d", "view-hold": "oot3d", "shield-key": "oot3d", "aim-mm3d": "mm3d", "verbs-mm3d": "mm3d", "gaps": "oot3d", "notebook-mm3d": "mm3d", "map-zoom-mm3d": "mm3d", "masks-mm3d": "mm3d",
               "autosave-mm3d": "mm3d", "camera": "oot3d", "camera-mm3d": "mm3d", "aim-fast": "oot3d",
               "camera-fast": "oot3d", "camera-mq": "oot3d", "fire": "oot3d", "fire-mm3d": "mm3d",
               "interp": "oot3d", "interp-off": "oot3d", "interp-mm3d": "mm3d", "interp-textures": "oot3d",
               "interp-textures-mm3d": "mm3d", "interp-turn": "oot3d", "interp-turn-mm3d": "mm3d", "aim-smooth": "oot3d", "aim-stick": "oot3d", "aim-stick-mm3d": "mm3d", "report": "oot3d", "settings": "oot3d", "file-fade": "oot3d", "pause-wide": "oot3d", "files-mm3d": "mm3d",
               "menus-keys": "oot3d", "interp-scenes": "oot3d", "interp-scenes-mm3d": "mm3d", "debug": "oot3d", "debug-mm3d": "mm3d"}
# The direct scenarios that record every present into presents/ (app --record).
# Scenarios that judge states by log lines and shots alone, not by how far the game ran in a time:
# the app runs them as fast as it can.
UNPACED = ("report", "settings", "options", "options-oot3d", "menu-pad", "picker", "setup", "setup-archive",
           "setup-different-mod", "setup-missing-mod", "setup-wrong-dump", "first-run", "hotswap",
           "oot3d", "mm3d", "pause-wide", "menus-keys", "masks-mm3d", "notebook-mm3d")
RECORDED = ("interp-textures", "interp-textures-mm3d", "interp-turn", "interp-turn-mm3d", "aim-smooth", "aim-stick", "aim-stick-mm3d", "interp-scenes",
            "interp-scenes-mm3d")
# The window of a scenario that is not WIDTH by HEIGHT.
SIZES = {"touch-phone": PHONE, "touch-phone-mm3d": PHONE, "slots-small": SMALL, "slots-mm3d-small": SMALL}


def _oot3d_sword_file(cfg: Config, user: Path, out: Path) -> None:
    """The slots file with a sword to swing and a shield to raise."""
    _oot3d_slots_file(cfg, user, out, aimed_on_y=True)


# What a scenario puts in its user folder before the app starts.
PREPARE = {"touch-ocarina": _oot3d_slots_file, "touch-ocarina-mm3d": _mm3d_slots_file, "touch-tabs": _menus_keys_file,
           "touch-tabs-mm3d": lambda cfg, user, out: (_mm3d_slots_file(cfg, user, out),
                                                      _store_options(cfg, user, "mm3d", {"menu_layout": 1})),
           "touch": _oot3d_sword_file, "touch-mm3d": _mm3d_slots_file, "touch-phone": _oot3d_sword_file, "touch-phone-mm3d": _mm3d_slots_file, "slots": _oot3d_slots_file, "menus-keys": _menus_keys_file, "slots-small": _oot3d_slots_file, "slots-mm3d": _mm3d_slots_file,
           "slots-mm3d-small": _mm3d_slots_file, "aim": _oot3d_slots_file, "view-hold": _oot3d_slots_file, "shield-key": lambda cfg, user, out: _oot3d_slots_file(cfg, user, out, aimed_on_y=True), "aim-mm3d": _mm3d_slots_file, "verbs-mm3d": _mm3d_slots_file, "masks-mm3d": _mm3d_slots_file, "gaps": _oot3d_slots_file,
           "notebook-mm3d": lambda cfg, user, out: _mm3d_slots_file(cfg, user, out, notebook=True),
           "map-zoom-mm3d": lambda cfg, user, out: _mm3d_slots_file(cfg, user, out, maps=True),
           "autosave-mm3d": _mm3d_autosave_file, "files-mm3d": _mm3d_autosave_file, "camera": _oot3d_slots_file, "camera-mm3d": _mm3d_slots_file,
           "aim-fast": lambda cfg, user, out: (_oot3d_slots_file(cfg, user, out), _fast_option(cfg, user, "oot3d")),
           "camera-fast": lambda cfg, user, out: (_oot3d_slots_file(cfg, user, out), _fast_option(cfg, user, "oot3d")),
           "camera-mq": lambda cfg, user, out: _oot3d_slots_file(cfg, user, out, master_quest=True),
           "fire": lambda cfg, user, out: _oot3d_slots_file(cfg, user, out, aimed_on_y=True),
           "fire-mm3d": lambda cfg, user, out: _mm3d_slots_file(cfg, user, out, aimed_on_y=True),
           "interp-off": lambda cfg, user, out: _store_options(cfg, user, "oot3d", {"frame_interpolation": 0}),
           "interp-mm3d": _mm3d_slots_file, "interp-textures-mm3d": _mm3d_slots_file, "interp-turn-mm3d": _mm3d_slots_file,
           "aim-smooth": lambda cfg, user, out: _oot3d_slots_file(cfg, user, out, aimed_on_y=True),
           "aim-stick": lambda cfg, user, out: _oot3d_slots_file(cfg, user, out, aimed_on_y=True),
           "aim-stick-mm3d": lambda cfg, user, out: _mm3d_slots_file(cfg, user, out, aimed_on_y=True),
           "interp-scenes-mm3d": _mm3d_slots_file,
           "debug": lambda cfg, user, out: (_oot3d_slots_file(cfg, user, out),
                                            _store_options(cfg, user, "oot3d", {"autosave": 1})),
           "debug-mm3d": lambda cfg, user, out: (_mm3d_slots_file(cfg, user, out),
                                                 _store_options(cfg, user, "mm3d", {"autosave": 1})),
           "setup": _without_set,
           "setup-wrong-dump": _without_set, "setup-missing-mod": _without_set, "setup-different-mod": _without_set,
           "setup-archive": _without_archive_set}
# Scenarios on the picker as `z3dmods play` starts it, on the test's own user folder.
PICKER = {"touch-picker": _touch_picker, "menu-pad": _menu_pad, "setup": _setup, "setup-wrong-dump": _setup_refused, "setup-missing-mod": _setup_download,
          "setup-different-mod": _setup_download, "setup-archive": _setup_archive}
# The player's files a picker scenario runs on, when they are not the config's.
FILES = {"setup-wrong-dump": _wrong_dump, "setup-missing-mod": _missing_mod, "setup-different-mod": _different_mod,
         "setup-archive": _archived_mod}
# Scenarios on the package `z3dmods package` built, started with nothing known: by the folder's
# launcher, and as the AppImage.
PACKAGE = {"first-run": _first_run, "first-run-appimage": _first_run, "appimage-older-desktop": _older_desktop}
PACKAGE_PROGRAM = {"first-run": lambda cfg: package.folder(cfg) / config.PRODUCT,
                   "first-run-appimage": lambda cfg: package.folder(cfg).with_name(package.APPIMAGE),
                   "appimage-older-desktop": lambda cfg: package.folder(cfg).with_name(package.APPIMAGE)}
# The package scenarios that run in the older desktop's container.
OLDER_DESKTOP = ("appimage-older-desktop",)
SCENARIOS = {**DIRECT, **PICKER, **PACKAGE, "picker": _picker, "stage": _stage, "options": _options, "options-oot3d": _options_oot3d}


def _session(cfg: Config, scenario: str, out: Path) -> Session:
    user = out / "user"
    keys = AppKeys(cfg)
    if scenario in PACKAGE:
        launcher = PACKAGE_PROGRAM[scenario](cfg)
        if not launcher.exists():
            raise RuntimeError(f"{launcher} is missing; run z3dmods package")
        user.mkdir(parents=True)
        home = _first_run_home(cfg, out)
        if scenario in OLDER_DESKTOP:
            # The dumps are links: the container sees their folders too.
            dumps = sorted({rom.parent for rom in cfg.roms.values()})
            program = [str(launcher), "--roms", str(home / "ROM" / "3DS"), "--mods", str(home / "Empty")]
            return Session(out, desktop_container.command(cfg, out, [launcher, *dumps],
                                                          {config.APP_DATA_ENV: str(user)}, program), keys,
                           program=desktop_container.PROGRAM, unpaced=scenario in UNPACED)
        return Session(out, [str(launcher)], keys, {config.APP_DATA_ENV: str(user), "HOME": str(home)}, unpaced=scenario in UNPACED)
    app.seed_user(cfg, user, fresh=True)
    if scenario in PREPARE:
        PREPARE[scenario](cfg, user, out)
    if scenario in DIRECT:
        args = play.launch_args(cfg, DIRECT_GAME.get(scenario, scenario), user)
        if scenario in RECORDED:
            # At the 3DS's own scale, so that each present is saved as fast as the window shows it.
            name = DIRECT_GAME[scenario]
            (out / "presents").mkdir(parents=True)
            args = app.launch_args(cfg, GameSet.named(cfg.repo, name), user, 1) + [
                "--title", games.TITLES[name], "--app-id", play.DESKTOP_ID, "--record", str(out / "presents")]
        return Session(out, args, keys, PHONE_ENV if SIZES.get(scenario) == PHONE else None,
                       size=SIZES.get(scenario, (WIDTH, HEIGHT)), unpaced=scenario in UNPACED)
    if scenario in PICKER:
        files = FILES[scenario](cfg, out) if scenario in FILES else cfg
        return Session(out, play.launch_args(files, None, user), keys, unpaced=scenario in UNPACED)
    entry = Path.home() / ".local/share/applications" / f"{play.DESKTOP_ID}.desktop"
    if not entry.exists():
        raise RuntimeError(f"{entry} is missing; run z3dmods shortcut")
    return Session(out, shlex.split(shortcut.desktop_exec(entry)), keys, {config.APP_DATA_ENV: str(user)}, unpaced=scenario in UNPACED)


def run(cfg: Config, scenario: str) -> Path:
    out = cfg.repo / "scratch" / "input-test" / scenario
    if out.exists():
        shutil.rmtree(out)
    with _session(cfg, scenario, out) as session:
        try:
            SCENARIOS[scenario](session, Gamepad(session))
        except RuntimeError:
            # What was on screen when it failed; the failure itself is what is reported.
            with contextlib.suppress(RuntimeError, subprocess.SubprocessError):
                session.shot("failed")
            raise
    return out
