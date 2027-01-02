"""Prove the windowed app's input path with real platform events, away from the player's desktop.

The app runs as `z3dmods play` runs it, on a fresh copy of the player's data, inside a headless
Gamescope session; the picker scenario runs the installed desktop shortcut's Exec line itself. Keys and the mouse go in as XTest events on that session's X server, the
gamepad is an SDL virtual pad inside the app alone, made and driven over its loopback channel
(app/src/test_pad.hpp), and frames come from Gamescope's screenshots. Output: scratch/input-test/<game>/.
"""

from __future__ import annotations

import contextlib
import json
import math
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

import numpy as np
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
    silent_run,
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
                 program: str = "z3d", size: tuple[int, int] = (WIDTH, HEIGHT), unpaced: bool = False,
                 wayland: bool = False, screen: tuple[str, ...] = ()) -> None:
        """`program` is the one Gamescope starts whose environment names the display: the app,
        or what stands between Gamescope and it. `keys` are the app's bindings. An `unpaced` app
        runs with no frame limit or vsync; a `wayland` one opens its window on Gamescope's Wayland
        socket, not its Xwayland. `screen` is Gamescope's own arguments for the screen's rate."""
        self.out = out
        self._keys = keys
        self._size = size
        self._args = args
        self._program = program
        self._unpaced = unpaced
        self._wayland = wayland
        self._screen = screen
        self._extra_env = env or {}
        self._gamescope: subprocess.Popen | None = None
        self._app: int | None = None
        self._env: dict[str, str] = {}
        self._shots = 0
        self._log_read = 0

    def __enter__(self) -> Session:
        args = self._args
        # LUCENT_DEBUG: where the touch buttons lie, which Fingers presses by name.
        # No folder window of the system's: it would open on the desktop, not in here. The setup screen lists the folders then.
        env = silent_run.environment({"LUCENT_DEBUG": ZONES_CHANNEL, "SDL_FILE_DIALOG_DRIVER": "none",
                                      **({config.UNPACED_ENV: "1"} if self._unpaced else {}), **self._extra_env})
        self.out.mkdir(parents=True, exist_ok=True)
        log = (self.out / "gamescope.log").open("wb")
        self._gamescope = subprocess.Popen(
            [*silent_run.GAMESCOPE, *self._screen, "-W", str(self._size[0]), "-H", str(self._size[1]),
             # Gamescope gives what it starts SDL settings of its own, for its Xwayland, and a Vulkan layer that
             # stands in for the driver's own Wayland code, which other compositors get (0138).
             *(["--expose-wayland", "--", "env", "SDL_VIDEO_DRIVER=wayland", "DISABLE_GAMESCOPE_WSI=1"] if self._wayland else ["--"]), *args],
            env=env, stdout=log, stderr=subprocess.STDOUT, start_new_session=True)
        try:
            self._env = self._wait_for_app()
        except BaseException:
            self.__exit__()
            raise
        return self

    def __exit__(self, *exc: object) -> None:
        if self._gamescope and self._gamescope.poll() is None:
            # The app goes first, while it still has a display to close its window on.
            if self._app is not None:
                try:
                    os.kill(self._app, signal.SIGTERM)
                    self._gamescope.wait(timeout=20)
                except (ProcessLookupError, subprocess.TimeoutExpired):
                    pass
            try:
                os.killpg(self._gamescope.pid, signal.SIGTERM)
            except ProcessLookupError:
                pass
            try:
                self._gamescope.wait(timeout=20)
            except subprocess.TimeoutExpired:
                os.killpg(self._gamescope.pid, signal.SIGKILL)
                self._gamescope.wait()

    def crash(self, number: signal.Signals) -> None:
        """Sends the app a signal that ends it, and waits for its end."""
        assert self._gamescope and self._app is not None
        os.kill(self._app, number)
        self._gamescope.wait(timeout=30)

    def again(self, folder: str) -> Session:
        """The same app started anew on the same files, its output in a folder of its own."""
        return Session(self.out / folder, self._args, self._keys, self._extra_env, self._program, self._size,
                       self._unpaced, self._wayland, self._screen)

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
                if "DISPLAY" not in found:  # Read as the process was being started.
                    continue
                self._own_display(found["DISPLAY"])
                self._app = int(entry.name)
                return {**os.environ, "DISPLAY": found["DISPLAY"],
                        "GAMESCOPE_WAYLAND_DISPLAY": found["GAMESCOPE_WAYLAND_DISPLAY"]}
            time.sleep(0.5)
        raise RuntimeError(f"{self._program} did not start inside gamescope")

    def _own_display(self, display: str) -> None:
        """Refuses a display that is not this Gamescope's own X server: the keys sent to it would reach other programs."""
        assert self._gamescope
        for entry in Path("/proc").iterdir():
            if not entry.name.isdigit():
                continue
            try:
                words = (entry / "cmdline").read_bytes().decode(errors="replace").split("\0")
                if (Path(words[0]).name == "Xwayland" and display in words
                        and os.getpgid(int(entry.name)) == self._gamescope.pid):
                    return
            except (ProcessLookupError, FileNotFoundError, PermissionError):
                continue
        raise RuntimeError(f"display {display} is not this run's own: no key is sent")

    def wait(self, seconds: float) -> None:
        assert self._gamescope
        time.sleep(seconds)
        if self._gamescope.poll() is not None:
            raise RuntimeError(f"gamescope exited; see {self.out / 'gamescope.log'}")

    def lose_display(self, seconds: float = 15) -> str:
        """Ends Gamescope alone, at once, and returns what the app logs from then on, once it has
        ended by itself: Gamescope's reaper, which would end the app too, goes with it."""
        assert self._gamescope and self._app is not None
        log = self.out / "gamescope.log"
        start = log.stat().st_size
        reaper = self._reaper(self._app)
        os.kill(reaper, signal.SIGSTOP)
        self._gamescope.kill()
        self._gamescope.wait()
        os.kill(reaper, signal.SIGKILL)
        running = Path(f"/proc/{self._app}")
        deadline = time.monotonic() + seconds
        while running.exists() and time.monotonic() < deadline:
            time.sleep(0.1)
        if running.exists():
            os.kill(self._app, signal.SIGKILL)
            raise RuntimeError(f"the app went on for {seconds}s with its display gone; see {log}")
        return log.read_bytes()[start:].decode(errors="replace")

    @staticmethod
    def _reaper(pid: int) -> int:
        """The gamescopereaper the process was started under."""
        while pid > 1:
            status = dict(line.split(":", 1) for line in Path(f"/proc/{pid}/status").read_text().splitlines())
            # The kernel keeps 15 characters of a name.
            if status["Name"].strip() == "gamescopereaper"[:15]:
                return pid
            pid = int(status["PPid"])
        raise RuntimeError("the app was not started by Gamescope's reaper")

    def expect(self, text: str, seconds: float = 30) -> str:
        """Waits for the app to log a line holding `text` after the last line expected, and
        returns it: the menus log what they are on (app/src/title_picker.cpp, options_menu.cpp)."""
        assert self._gamescope
        log = self.out / "gamescope.log"
        deadline = time.monotonic() + seconds
        while time.monotonic() < deadline:
            data = log.read_bytes()
            while (end := data.find(b"\n", self._log_read)) >= 0:
                line = data[self._log_read:end].decode(errors="replace").rstrip("\r")  # as Windows ends a line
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

    def settles(self, text: str, end: str, seconds: float) -> None:
        """Waits for the last line of the log that holds `text` to end in `end`, and to stay the last for two
        seconds."""
        log = self.out / "gamescope.log"
        deadline = time.monotonic() + seconds
        since: float | None = None
        while time.monotonic() < deadline:
            self.wait(0.2)
            lines = [line for line in log.read_text(errors="replace").splitlines() if text in line]
            if not lines or not lines[-1].endswith(end):
                since = None
            elif since is None:
                since = time.monotonic()
            elif time.monotonic() - since > 2:
                return
        raise RuntimeError(f"{text!r} did not come to {end!r} within {seconds}s; see {log}")

    def shot(self, label: str) -> Path:
        self._shots += 1
        path = self.out / f"{self._shots:02d}-{label}.png"
        subprocess.run(["gamescopectl", "screenshot", str(path)], env=self._env, check=True, timeout=20)
        deadline = time.monotonic() + 10
        # Gamescope writes it after it has answered: whole once its last chunk is there.
        while not (path.exists() and b"IEND" in path.read_bytes()[-12:]) and time.monotonic() < deadline:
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

    def _reach(self) -> str:
        if not self._url:
            line, _ = self._session.logged("test pad: listening on port", 60)
            self._url = f"http://127.0.0.1:{int(line.rsplit(' ', 1)[1])}/"
        return self._url

    def _send(self, command: str, **query: str | int) -> None:
        # The answer comes once the app has read the change; on a loaded machine its loop can stall for long.
        url = self._reach() + command + ("?" + urllib.parse.urlencode(query) if query else "")
        with urllib.request.urlopen(urllib.request.Request(url, method="POST"), timeout=120) as reply:
            reply.read()


class Phone(TestInput):
    """The app left and come back to as Android tells of it, on the test's channel."""

    def leave(self) -> None:
        """Answered once the app has dealt with it: what it keeps is on the disk."""
        self._send("app", away=1)

    def come_back(self) -> None:
        self._send("app", away=0)


class Gamepad(TestInput):
    """The app's test pad, attached on first use: only the app sees it."""

    def __init__(self, session: Session) -> None:
        super().__init__(session)
        self._attached = False

    def attach(self, held: str = "", gyro: bool = False, playstation: bool = False) -> str:
        """Connects the pad, with a button already down where one is `held` and with motion sensors for
        `gyro`, an Xbox pad or a `playstation` one; the app's line on opening it."""
        self._attached = True
        self._send("attach", **({"held": PAD_BUTTONS[held]} if held else {}), **({"gyro": 1} if gyro else {}),
                   **({"playstation": 1} if playstation else {}))
        _, attached = self._session.logged("test pad: attached", 10)
        return self._session.logged("[pad] opened", 10, attached)[0]

    def _post(self, command: str, **query: str | int) -> None:
        if not self._attached:
            self.attach()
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

    def trigger(self, name: str, seconds: float = 0.15) -> None:
        """A trigger by SDL's axis name, pressed right in."""
        self._post("axis", name=name, value=32767)
        time.sleep(seconds)
        self._post("axis", name=name, value=0)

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

    def turn(self, rate: tuple[float, float, float], seconds: float, lean: int = 0) -> None:
        """The gyroscope of a pad attached with one reads `rate` for `seconds`: degrees a second about x
        right, y up and z to the player, the pad held with its far edge raised by `lean` degrees."""
        x, y, z = (round(axis * 1000) for axis in rate)
        self._post("turn", x=x, y=y, z=z, lean=lean, ms=round(seconds * 1000))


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

    def tap_corner(self, x: float, y: float) -> None:
        """A tap at a point of the top screen's height from the window's left edge, which a wide picture reaches."""
        _, width, height = self._session.window()
        self.tap(x * height / TOP_SCREEN[1] / width, y / TOP_SCREEN[1])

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


def _name_oot3d(session: Session, _pad: Gamepad) -> None:
    """A new OoT3D file beside File 1: the game's own keyboard offers Lonk beside a Link, Escape leaves the file
    empty, and a typed name is written and starts."""
    session.wait(20)
    session.key("name", "start")
    session.wait(3)
    session.key("name", "down")
    session.wait(0.5)
    session.key("name", "a")
    session.expect("the game's keyboard: takes letters", 5)
    session.wait(0.5)
    session.shot("offered-lonk")
    session.key("window", "settings")
    session.expect("the game's keyboard: done", 5)
    session.wait(1)
    session.shot("cancelled")
    session.key("name", "down")
    session.wait(0.5)
    session.key("name", "a")
    session.expect("the game's keyboard: takes letters", 5)
    session.type("Mira")
    session.wait(0.5)
    session.shot("typed")
    session.press(["Return"])
    session.expect("the game's keyboard: done", 5)
    for _ in range(8):
        session.shot("writes")
        session.wait(0.15)
    session.wait(3)
    session.shot("made")
    session.key("name", "a")
    session.wait(2)
    session.shot("files")
    session.key("name", "a")
    session.wait(8)
    session.shot("starts")


def _display_gone(session: Session, _pad: Gamepad) -> None:
    """Gamescope ends under the running game: the app ends for it, by no crash (issue 0103)."""
    session.wait(20)
    session.shot("title")
    said = session.lose_display()
    # The app's line, or SDL's as it asks the app to quit.
    lost = "the display is gone" in said or "Wayland display connection closed by server" in said
    if not lost or "terminate called" in said or "Unhandled SIG" in said:
        raise RuntimeError(f"the app did not end for its lost display; see {session.out / 'gamescope.log'}")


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
    # Each scenario its own, so that several run at once.
    run_name = f"input-test-{out.name}"
    with harness.HarnessSession(cfg, game, run_name, out / "file-harness.log") as session:
        steps.run(session, script, out, games.layout(cfg.repo, name))
    return save_folder(cfg, game, run_name)


def save_folder(cfg: Config, game: GameSet, run_name: str) -> Path:
    """The game's save folder in a harness run's user folder."""
    low = game.title_id[8:].lower()
    return next((cfg.repo / "scratch" / "harness" / run_name).rglob(f"title/*/{low}/data/00000001"))


def copy_file(made: Path, user: Path) -> None:
    """Puts a save folder made on the harness, with the metadata beside it, into a test's user
    folder, whether or not the game has saved there before."""
    data = made.parent
    sd_card = next(folder for folder in data.parents if folder.name == "sdmc")
    shutil.copytree(data, next(user.rglob("sdmc")) / data.relative_to(sd_card), dirs_exist_ok=True)


def _oot3d_slots_file(cfg: Config, user: Path, out: Path, aimed_on_y: bool = False,
                      master_quest: bool = False, aimed: str = "SLINGSHOT") -> None:
    """File 1 inside the Deku Tree with sticks, nuts, bombs, a Slingshot, the ocarina and a
    child's six songs, written by the game's own save: the items and songs go into the
    inventory and autosave writes the file on a scene change. With `aimed_on_y` the Slingshot,
    or another item `aimed` names, is on the game's Y and so on slot 1 (the patch's slots are made again from the game's buttons),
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
        script += [f"poke:{items + d.define(f'SLOT_{aimed}'):#x},{d.define(f'ITEM_{aimed}'):02x}",
                   f"poke:{layout + d.define('ITEM_MENU_NODE_Y'):#x},{d.define(f'SLOT_{aimed}'):02x}",
                   f"poke:{save + symbols.offset(d, 'SaveContext.unused_6C'):#x},00",
                   f"poke:{equips + symbols.offset(d, 'ItemEquips.buttonItems'):#x},{d.define('ITEM_SWORD_KOKIRI'):02x}",
                   f"poke:{equips + symbols.offset(d, 'ItemEquips.equipment'):#x},{OOT3D_EQUIPMENT.to_bytes(2, 'little').hex()}",
                   f"poke:{inventory + symbols.offset(d, 'Inventory.equipment'):#x},{OOT3D_EQUIPMENT.to_bytes(2, 'little').hex()}"]
    if master_quest:
        script.append(f"poke:{symbols.global_(d, 'gSaveContext') + symbols.offset(d, 'SaveContext.masterQuestFlag'):#x},01")
    script += ["wait:1", "option:autosave,1", f"warp:{OOT3D_DEKU_TREE:#x}", "wait:12"]
    copy_file(_harness_file(cfg, "oot3d", script, out), user)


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


def _mm3d_slots_file(cfg: Config, user: Path, out: Path, notebook: bool = False, notes: bool = False, maps: bool = False,
                     aimed_on_y: bool = False, form: str = "", aimed: str = "BOW", statues: bool = False) -> None:
    """File 1 at South Clock Town's owl statue with the ocarina, a bow, bombs, an empty bottle,
    the Bunny Hood, every song, with `notebook` the Bombers' Notebook and with `notes` all its people and events in it,
    every other event done and its stamp not shown yet, with `maps` every
    region's and scene's map and with `aimed_on_y` the bow, or another item `aimed` names, on the game's Y and so on slot 1 (the patch's
    slots are made again from the game's buttons), with `form` as that
    PLAYER_FORM_ with a full magic meter, written by the game's own save there."""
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
    if statues:
        woken = symbols.global_(d, "gCommonData") + MM3D_STATUES_AT
        script.insert(-1, f"poke:{woken:#x},{MM3D_STATUES.to_bytes(2, 'little').hex()}")
    if notes:
        # SaveData's ScheduleEventState, a step's and a person's state (decomp docs/ui.md "The notebook's data").
        script[-1:-1] = [f"poke:{save + symbols.offset(d, 'SaveData.scheduleEvents'):#x},{'0000010000001100' * 32}",
                         f"poke:{save + symbols.offset(d, 'SaveData.scheduleSteps'):#x},{'01001100' * 61}",
                         f"poke:{save + symbols.offset(d, 'SaveData.schedulePeople'):#x},{'0300' * 28}"]
    if maps:
        regions = save + symbols.offset(d, 'SaveData.weekEventReg') + d.define('WEEK_EVENT_REGION_MAPS')
        script.insert(-1, f"poke:{regions:#x},{(1 << d.define('REGION_MAP_COUNT')) - 1:02x}")
        # Every scene's map, as Tingle's maps show them: the minimap in play.
        scenes = save + symbols.offset(d, 'SaveData.scenesVisible')
        script.insert(-1, f"poke:{scenes:#x},{'ff' * 4 * d.define('SCENES_VISIBLE_WORDS')}")
    if form:
        script[-1:-1] = [f"poke:{save + symbols.offset(d, 'SaveData.playerForm'):#x},{d.define(f'PLAYER_FORM_{form}'):02x}",
                         f"poke:{save + symbols.offset(d, 'SaveData.magicAcquired'):#x},01",
                         f"poke:{save + symbols.offset(d, 'SaveData.magic'):#x},30"]
    if aimed_on_y:
        equipment = save + symbols.offset(d, "SaveData.equipment")
        button_slots = equipment + symbols.offset(d, "EquipmentData.buttonSlots")
        y = d.define("EQUIP_BUTTON_Y")
        row = d.define("EQUIP_BUTTON_II") + 1
        # Row 1's Y holds the patch's marker: without it the slots are made again.
        script[-1:-1] = [f"poke:{equipment + symbols.offset(d, 'EquipmentData.buttonItems') + y:#x},{d.define(f'ITEM_{aimed}'):02x}",
                         f"poke:{items + d.define(f'SLOT_{aimed}'):#x},{d.define(f'ITEM_{aimed}'):02x}",
                         f"poke:{button_slots + y:#x},{d.define(f'SLOT_{aimed}'):02x}",
                         f"poke:{button_slots + row + y:#x},00"]
    copy_file(_harness_file(cfg, "mm3d", script + MM3D_SAVE, out), user)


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
    copy_file(_harness_file(cfg, "mm3d", script, out), user)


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


def _take(session: Session, pad: Gamepad, assign: Callable[[], None]) -> None:
    """On a menus' tab: A takes the entry under the cursor and `assign` puts it on a slot."""
    pad.button("a")
    session.wait(0.5)
    assign()
    session.wait(0.5)


def _ocarina_slot(session: Session, pad: Gamepad, file_1: Callable[[Session], None], right: int, down: int) -> None:
    """A song put over the ocarina on the D-pad's Down, which then plays the song, and the ocarina put
    back there from the Songs tab, `right` tabs on and `down` rows under its first: Down brings it out to be
    played freely."""
    file_1(session)

    def songs() -> None:
        pad.button("start")
        session.wait(2)
        for _ in range(right):
            pad.trigger("righttrigger")
            session.wait(1)

    songs()
    _take(session, pad, lambda: pad.dpad("down"))
    session.shot("song-over-it")
    for _ in range(down):
        pad.stick(0, 32767, 0.12)
        session.wait(0.25)
    session.shot("ocarina-row")
    _take(session, pad, lambda: pad.dpad("down"))
    session.shot("ocarina-back")
    pad.button("b")
    session.wait(2)
    session.shot("play")
    pad.dpad("down")
    session.wait(3)
    session.shot("ocarina-out")
    session.wait(2)
    session.shot("still-out")


def _song_on_up(session: Session, pad: Gamepad, right: int, down: int) -> None:
    """A song of the Songs tab, `right` tabs on and `down` rows under its first, put on the D-pad's Up."""
    pad.button("start")
    session.wait(2)
    for _ in range(right):
        pad.trigger("righttrigger")
        session.wait(1)
    for _ in range(down):
        pad.stick(0, 32767, 0.12)
        session.wait(0.25)
    _take(session, pad, lambda: pad.dpad("up"))
    session.shot("song-on-up")
    pad.button("b")
    session.wait(2)


def _slots(session: Session, pad: Gamepad) -> None:
    """OoT3D's item slots from a real pad and keyboard, in a file with items, the ocarina and
    songs and no slot set but the ocarina's: Menu opens the Items tab, where A takes the item under
    the cursor for Y, RB, the D-pad's Right and LB with A, and B closes; in play each uses its
    item, and 1 on the keyboard uses Y's with the HUD on key caps. The D-pad's Down brings
    the ocarina out; the Songs tab puts Epona's Song on the D-pad's Up, which
    plays it in play."""
    _oot3d_file_1(session)
    session.shot("play")
    pad.button("start")
    session.wait(2)
    session.shot("item-screen")
    for take in (lambda: pad.button("y"), lambda: pad.button("rb"), lambda: pad.dpad("right"),
                 lambda: _chorded(pad, "a")):
        _take(session, pad, take)
        pad.stick(32767, 0, 0.2)
        session.wait(0.5)
    session.shot("assigned")
    # A key that assigns nothing: the panel turns to key caps.
    session.key("stick", "up")
    session.wait(0.5)
    session.shot("assigned-keys")
    pad.button("b")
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
    # Put away: the pad's B is a note here.
    pad.button("a")
    session.wait(2.5)
    # From Zelda's Lullaby down to Epona's Song.
    _song_on_up(session, pad, 3, 1)
    session.shot("play-song-slot")
    pad.dpad("up")
    for shot in range(4):
        session.wait(2.5)
        session.shot(f"song-{shot}")


# Epona's Song as both games' tables number its notes, and the ocarina's notes in semitones from the lowest.
HUMMED_SONG = (4, 3, 2, 4, 3, 2)
OCARINA_STEPS = (0, 3, 7, 9, 12)
MICROPHONE = "microphone.f32"


def _hummed(prepare: Callable[[Config, Path, Path], None]) -> Callable[[Config, Path, Path], None]:
    """`prepare`, and the test's microphone: the song hummed at a man's pitch after half a second."""
    def prepared(cfg: Config, user: Path, out: Path) -> None:
        prepare(cfg, user, out)
        rate, sound = 48000, [np.zeros(24000)]
        for note in HUMMED_SONG:
            at = np.arange(int(rate * 0.32)) / rate
            hertz = 130.0 * 2 ** (OCARINA_STEPS[note] / 12)
            tone = sum(np.sin(2 * np.pi * hertz * partial * at) / partial ** 1.5 for partial in range(1, 6))
            sound += [tone * np.clip(np.minimum(at, at[::-1]) * 40, 0, 1) * 0.1, np.zeros(2400)]
        (out / MICROPHONE).write_bytes(np.concatenate(sound).astype("<f4").tobytes())
    return prepared


def _hum(session: Session, pad: Gamepad, first: Callable[[Session], None]) -> None:
    """The ocarina by voice (docs/plans/0105) on a slots file: nothing listens until the D-pad's Down
    brings the ocarina out; then Epona's Song hummed into the test's microphone is heard, the patch
    plays it, and nothing listens while it does."""
    first(session)
    if b"listening for" in (session.out / "gamescope.log").read_bytes():
        raise RuntimeError("the app listened with the ocarina put away")
    pad.dpad("down")
    _, at = session.logged("listening for", 10)
    session.shot("ocarina")
    _, at = session.logged("heard song", 10, at)
    _, at = session.logged("not listening", 3, at)
    for shot in range(4):
        session.wait(1.5)
        session.shot(f"song-{shot}")


def _mm3d_first_name(session: Session, offered: str) -> None:
    """From the boot of a player without files to the first one's name, however long the title takes to come."""
    deadline = time.monotonic() + FILE_1_WITHIN
    while time.monotonic() < deadline:
        for key in ("start", "a"):
            session.key("name", key)
            with contextlib.suppress(RuntimeError):
                session.expect(f"offers {offered}", 3)
                session.wait(1)
                return
    raise RuntimeError(f"no file's name was asked for within {FILE_1_WITHIN}s")


def _mm3d(session: Session, pad: Gamepad) -> None:
    """The single screen: a new file takes the name it is offered, Link, and starts, and Start skips its opening. After
    the next start a tap on slot 2 makes a file that is offered Lonk."""
    session.wait(20)
    _mm3d_first_name(session, "Link")
    session.shot("offered-link")
    session.press(["Return"])
    session.expect("keyboard: closed", 5)
    session.wait(6)
    session.key("name", "a")
    session.wait(6)
    session.shot("narration")
    session.key("name", "start")
    session.wait(5)
    session.shot("skipped-to-woods")
    session.crash(signal.SIGTERM)
    with session.again("second-file") as second:
        second.wait(20)
        # A tap on an empty slot asks for its name at once; Start brings the files on whenever the title takes it.
        deadline = time.monotonic() + FILE_1_WITHIN
        while True:
            second.key("name", "start")
            second.wait(5)
            second.shot("before-the-tap")
            second.click_top(*MM3D_SLOT_2)
            try:
                second.expect("offers Lonk", 5)
                break
            except RuntimeError:
                second.shot("after-the-tap")
                if time.monotonic() > deadline:
                    raise
        second.wait(1)
        second.shot("offered-lonk")


def _slots_mm3d(session: Session, pad: Gamepad) -> None:
    """MM3D's item slots from a real pad and keyboard, in a file with the ocarina, a bow, bombs,
    a bottle and songs and no slot set but the ocarina's: Menu opens the Items tab, where A takes
    the bow for Y, the bombs for RB and the D-pad's Right and the bottle for LB with A; in play each
    uses its item, and 1 on the keyboard the bow with the HUD on key caps. The D-pad's Down
    brings the ocarina out; the Songs tab puts the Song of Time on the D-pad's Up;
    in play a tap of Up does nothing and Up held plays it."""
    _mm3d_file_1(session)
    session.shot("play")
    pad.button("start")
    session.wait(2)
    session.shot("items-screen")
    _take(session, pad, lambda: pad.button("y"))
    for _ in range(4):
        pad.stick(32767, 0, 0.2)
        session.wait(0.5)
    _take(session, pad, lambda: pad.button("rb"))
    _take(session, pad, lambda: pad.dpad("right"))
    for x, y in ((0, 32767), (0, 32767), (-32767, 0)):
        pad.stick(x, y, 0.2)
        session.wait(0.5)
    _take(session, pad, lambda: _chorded(pad, "a"))
    session.shot("assigned")
    session.key("stick", "up")
    session.wait(0.5)
    session.shot("assigned-keys")
    pad.button("b")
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
    # And the ocarina away.
    pad.button("b")
    session.wait(2.5)
    _song_on_up(session, pad, 3, 0)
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


# The single-screen menus' tabs across MM3D's header (tools/z3dmods/menu_atlas.py), each clicked in
# its middle.
MM3D_TABS = {name: (22 + 48 * place + 22, 16)
             for place, name in enumerate(("items", "masks", "gear", "songs", "map", "notebook"))}


def _masks_mm3d(session: Session, pad: Gamepad) -> None:
    """MM3D's Masks tab from a real pad: Menu opens Items, a click the Masks tab, the stick
    goes to the Bunny Hood, A takes it and the D-pad's Left assigns it; in play Left puts it on and takes it
    off. The right stick's click is first person and again leaves it."""
    _mm3d_file_1(session)
    pad.button("start")
    session.wait(2)
    session.click_top(*MM3D_TABS["masks"])
    session.wait(2)
    session.shot("masks-screen")
    for x, y in ((32767, 0), (32767, 0), (0, 32767)):
        pad.stick(x, y, 0.2)
        session.wait(0.5)
    _take(session, pad, lambda: pad.dpad("left"))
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
    LB with Menu opens the Gear tab; the sword's button leaves each."""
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


def _map_first_mm3d(session: Session, pad: Gamepad) -> None:
    """MM3D: the map is the first screen opened after a file is loaded, before any message box has
    been up (docs/issues/0101), by M and by the pad's LB with View; it opens and closes."""
    _mm3d_file_1(session)
    for name, press in (("key", lambda: session.key("play", "map")), ("pad", lambda: _chorded(pad, "select"))):
        press()
        session.expect("mouse released", 10)
        session.wait(2)
        session.shot(f"{name}-map")
        pad.button("b")
        session.expect("mouse captured", 10)
        session.wait(1)
        session.shot(f"{name}-play")


def _gaps(session: Session, pad: Gamepad) -> None:
    """OoT3D's inputs its text names: inside the Deku Tree the pad's LB with View opens the map and closes
    it, as M does; in the item screen E turns to Gear and Q back, and Tab closes it; R brings the ocarina out and R again its song list."""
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
    session.key("pause", "r")
    session.wait(2)
    session.shot("gear")
    session.key("pause", "l")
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
    B goes back to play; M opens the map, E turns to the notebook, B goes back; M closes the map."""
    _mm3d_file_1(session)
    for name, press, again in (("pad-view", lambda: _chorded(pad, "select"), lambda: _chorded(pad, "select")),
                               ("key-map", lambda: session.key("play", "map"), lambda: session.key("pause", "r"))):
        press()
        session.wait(3)
        session.shot(f"{name}-map")
        again()
        session.wait(3)
        session.shot(f"{name}-notebook")
        pad.button("b")
        session.wait(3)
        session.shot(f"{name}-play")
    session.key("play", "map")
    session.wait(3)
    session.key("play", "map")
    session.wait(3)
    session.shot("key-map-closed")


# Close, the last of the footer's prompts, in the top screen's pixels (pause_menu.cpp drawFooter).
CLOSE_PROMPT = (375, 227)
# The notebook on the N64 pages' Quest Status (room_menu.cpp kQuestCells).
NOTEBOOK_ICON = (95, 68)


def _notebook_close(session: Session, pad: Gamepad, room: bool) -> None:
    """MM3D's notebook closed by a click on Close, by the pad's B and by Menu, from both of its
    views, in the tabs and from the N64 pages' Quest Status: play is back each time
    (docs/issues/0190)."""
    _mm3d_file_1(session)

    def click() -> None:
        session.click_top(*CLOSE_PROMPT)

    for view in ("first", "second"):
        for name, close in (("click", click), ("b", lambda: pad.button("b")), ("menu", lambda: pad.button("start"))):
            pad.button("start")
            session.wait(2)
            if room:
                # Right of Items stands the Map, then Quest Status with the notebook's icon.
                for _ in range(2):
                    pad.trigger("righttrigger")
                    session.wait(2)
                session.shot(f"{view}-{name}-quest")
                session.click_top(*NOTEBOOK_ICON)
                session.wait(1)
                pad.button("a")
            else:
                session.click_top(*MM3D_TABS["notebook"])
            session.wait(2)
            if view == "second":
                pad.button("x")
                session.wait(1)
            session.shot(f"{view}-{name}-open")
            close()
            session.wait(2)
            session.shot(f"{view}-{name}-closed")


def _map_zoom_mm3d(session: Session, pad: Gamepad) -> None:
    """MM3D with every region's map: the minimap in play at the top screen's bottom right; on the
    Map screen the pad's X zooms into the player's region and out again, and A and the left
    stick change nothing; the same with the keyboard's X, the prompts shown as caps."""
    _mm3d_file_1(session)
    session.shot("play-minimap")
    _chorded(pad, "select")
    session.wait(3)
    session.shot("pad-map")
    pad.button("a")
    pad.stick(0, -20000, 0.4)
    session.wait(1)
    session.shot("pad-a-and-stick")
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
    session.key("pause", "x")
    session.wait(3)
    session.shot("key-zoom-in")
    session.key("pause", "x")
    session.wait(3)
    session.shot("key-zoom-out")


SETUP_GAME = "mm3d"


def _without_set(cfg: Config, user: Path, out: Path, game: str = SETUP_GAME) -> None:
    """The test's user folder with a load/ of its own that lacks `game`'s set: the other
    games' folders are links to the installed ones."""
    load = user / "Azahar" / "load"
    load.unlink()
    missing = GameSet.named(cfg.repo, game).title_id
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
    session.expect("mouse aim:", 5)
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


def _fire_ready(session: Session, load: Callable[[Session], None]) -> None:
    """The item on slot 1 made ready while targeting, where the view stays behind Link, and fired by the left mouse button
    held a moment and let go, twice; then the same from its first-person view (0163)."""
    load(session)
    session.shot("play")

    def shoot(name: str) -> None:
        session.key("slot", "0")
        session.wait(1.5)
        session.shot(f"{name}-ready")
        for shot in ("first", "second"):
            session.mouse_held("sword", True)
            session.wait(0.5)
            session.shot(f"{name}-{shot}-held")
            session.mouse_held("sword", False)
            session.wait(0.2)
            session.shot(f"{name}-{shot}-sent")
            session.wait(2)
            session.shot(f"{name}-{shot}-after")

    session.key_held("play", "target", True)
    session.wait(0.5)
    shoot("target")
    session.key_held("play", "target", False)
    # Away from what E would read or open, and the item put away.
    session.key_held("stick", "down", True)
    session.wait(1)
    session.key_held("stick", "down", False)
    session.wait(0.5)
    session.key("play", "action")
    session.wait(1.5)
    shoot("look")


def _aim_right(session: Session, load: Callable[[Session], None], shot: float) -> None:
    """The item on slot 1 taken up by mouse (0163): with it in hand and not aimed the right button's click aims it and
    leaves the aim up, the left button (held `shot` seconds) fires, and Escape or the right button again stops aiming with
    the item still in hand; held, the right button aims until it is let go. Without an aim Escape opens the options."""
    load(session)
    session.key("slot", "0")
    session.expect("mouse aim:")
    session.wait(1.5)
    session.shot("aimed")

    def left(name: str) -> None:
        session.expect("mouse camera:")
        session.wait(1.5)
        session.shot(name)

    def fired(name: str) -> None:
        session.mouse_button("sword", shot)
        session.wait(1.5)
        session.shot(name)

    session.press(["Escape"])
    left("escape-in-hand")
    session.mouse_button("shield")
    session.expect("mouse aim:")
    session.wait(1.5)
    session.shot("click-aimed")
    fired("click-fired")
    session.mouse_button("shield")
    left("click-in-hand")
    session.mouse_held("shield", True)
    session.expect("mouse aim:")
    session.wait(1.5)
    session.shot("held-aimed")
    fired("held-fired")
    session.mouse_held("shield", False)
    left("held-in-hand")
    session.press(["Escape"])
    session.expect("options: open for")
    session.wait(0.5)
    session.shot("options")


def _aim_boomerang(session: Session) -> None:
    """The boomerang on slot 1, which the game aims while its button is held and throws as it is let go (0163): held, the
    mouse turns the aim and the left button throws; from the hand the right button's click aims it until the left throws it
    or Escape puts it down; held, the right button aims until let go. No click draws the sword."""
    _oot3d_file_1(session)
    session.key_held("slot", "0", True)
    session.expect("mouse aim:")
    session.wait(1)
    session.shot("slot-aimed")
    session.mouse(200, 0)
    session.wait(1)
    session.shot("slot-turned")
    session.mouse_button("sword", 0.4)
    session.wait(0.3)
    session.shot("slot-thrown")
    session.key_held("slot", "0", False)
    session.wait(3)
    session.shot("slot-caught")
    session.mouse_button("shield", 0.1)
    session.expect("mouse aim:")
    session.wait(1)
    session.shot("click-aimed")
    session.mouse_button("sword", 0.15)
    session.wait(0.3)
    session.shot("click-thrown")
    session.wait(3)
    session.mouse_button("shield", 0.1)
    session.expect("mouse aim:")
    session.wait(1)
    session.press(["Escape"])
    session.wait(1)
    session.shot("escape-in-hand")
    session.mouse_held("shield", True)
    session.expect("mouse aim:")
    session.wait(1)
    session.shot("held-aimed")
    session.mouse_held("shield", False)
    session.wait(1)
    session.shot("held-in-hand")


def _slow_screen(session: Session) -> None:
    """In play on a screen that shows fewer pictures a second than the game makes, through Gamescope's Vulkan layer as in
    a Steam Deck's Gaming Mode: the game and its sound keep their speed and pictures are left out (0164)."""
    _oot3d_file_1(session)
    session.expect("pacing ")
    for _ in range(3):
        line = session.expect("pacing ")
        speed = float(line.split("speed=")[1].split()[0])
        if speed < FULL_SPEED:
            raise RuntimeError(f"the game runs at {speed:.0%}: {line}")
    session.shot("play")


def _fire_gallery(session: Session, pad: Gamepad) -> None:
    """OoT3D's shooting gallery lends the Slingshot on the sword's button: the left mouse button fires it, the shots left
    fall, though slot 1 was pressed before (0163)."""
    _oot3d_file_1(session)
    session.key("slot", "0")
    session.expect("mouse aim:")
    session.wait(1.5)
    session.key("play", "action")
    session.expect("mouse camera:")
    _debug_open(session, "load_state")
    session.key("menu", "a")
    session.expect("debug: state loaded", 30)
    session.wait(2)
    session.shot("lent")
    for shot in range(1, 5):
        session.mouse_button("sword", 0.3)
        session.wait(1)
        session.shot(f"click-{shot}")


def _bubble_mm3d(session: Session, pad: Gamepad) -> None:
    """MM3D as Deku Link the button held blows up a bubble and let go sends it, as Zora Link it aims the fins and throws
    them: the left mouse button, then after a slot was pressed too, then the pad's X."""
    _mm3d_file_1(session)
    session.shot("play")
    # The touch button shows what it does: the bubble, or a punch.
    fingers = Fingers(session)
    fingers.tap(0.6, 0.3)
    session.wait(1.5)
    session.shot("touch")

    def bubble(name: str, hold: Callable[[bool], None]) -> None:
        hold(True)
        session.wait(0.8)
        session.shot(f"{name}-held")
        session.wait(1.2)
        session.shot(f"{name}-grown")
        hold(False)
        session.wait(0.3)
        session.shot(f"{name}-sent")
        session.wait(2)
        session.shot(f"{name}-after")

    bubble("mouse", lambda down: session.mouse_held("sword", down))
    session.key("slot", "1")
    session.wait(1.5)
    bubble("mouse-after-slot", lambda down: session.mouse_held("sword", down))
    bubble("pad", lambda down: pad.hold("x", down))


def _setup_refused(session: Session, pad: Gamepad) -> None:
    """A dump the setup refuses: the picker says why under the game, and A asks for another folder."""
    session.expect("picker: on")
    session.wait(2)
    pad.stick(32767, 0, 0.3)
    session.expect("picker: on Majora")
    pad.button("a")
    session.expect("refused:", 300)
    session.expect("picker: on Majora")
    session.wait(1)
    session.shot("refused")
    pad.button("a")
    session.expect("folders: in")
    pad.button("y")
    session.expect("folders: kept")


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


def _no_mods(cfg: Config, out: Path) -> Config:
    """A mods folder with nothing in it, so no texture pack."""
    (out / "mods").mkdir(parents=True)
    return replace(cfg, mod_sources=out / "mods")


def _archived_pack(cfg: Config, out: Path) -> Config:
    """A mods folder as a player has it after downloading: SETUP_GAME's texture pack still its archive, a link to the
    checkout's."""
    mods = out / "mods"
    mods.mkdir(parents=True)
    folder = GameSet.named(cfg.repo, SETUP_GAME).textures["folder"]
    unpacked = next(p for p in cfg.mod_sources.rglob(folder) if p.is_dir())
    download = next(p for p in cfg.mod_sources.iterdir() if unpacked.is_relative_to(p))
    (archive,) = (p for p in download.iterdir() if p.is_file() and p.name.endswith((".zip", ".tar", ".tar.gz", ".7z")))
    os.link(archive, mods / archive.name)
    return replace(cfg, mod_sources=mods)


def _setup_archive(session: Session, pad: Gamepad) -> None:
    """A texture pack left as its downloaded archive: the setup unpacks it and the game boots with it."""
    session.expect("picker: on")
    session.wait(2)
    pad.stick(32767, 0, 0.3)
    session.expect("picker: on Majora")
    session.wait(1)
    session.shot("not-set-up")
    pad.button("a")
    session.expect("Unpacking", 60)
    session.expect("the set is in place", 1200)
    session.expect("booting")
    session.wait(40)
    session.key("name", "start")
    session.wait(12)
    session.shot("booted")


def _setup_plain(session: Session, pad: Gamepad) -> None:
    """A game set up from the player's dump alone, with an empty mods folder: it boots on its own files."""
    _setup(session, pad)


# The home folder the first run's browser opens in (_first_run_home), by row.
FIRST_RUN_FOLDERS = ("Empty", "Mods", "One", "ROM")


def _first_run_home(cfg: Config, out: Path) -> Path:
    """A home folder for the first run: an empty folder, one with a texture pack's, one with OoT3D's dump alone and
    ROM/3DS with the player's dumps beside a file that is none."""
    home = out / "home"
    (home / "Empty").mkdir(parents=True)
    # A texture pack's folder, by its name alone.
    pack = home / "Mods" / GameSet.named(cfg.repo, SETUP_GAME).textures["folder"]
    pack.mkdir(parents=True)
    (pack / "pack.json").write_text("{}\n")
    dumps = home / "ROM" / "3DS"
    dumps.mkdir(parents=True)
    for rom in cfg.roms.values():
        (dumps / rom.name).symlink_to(rom)
    (dumps / "notes.txt").write_text("not a dump\n")
    (home / "One").mkdir()
    ocarina = cfg.rom(GameSet.named(cfg.repo, "oot3d").title_id)
    (home / "One" / ocarina.name).symlink_to(ocarina)
    return home


def _browse_to(session: Session, pad: Gamepad, *names: str, opened: bool = True) -> None:
    """Walks the setup screen's list of folders, just opened, down into each of `names` with the pad: the stick
    down to its row, then A. Without `opened` the list is on a row above it, already logged."""
    for i, name in enumerate(names):
        if opened or i > 0:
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
    """The app started with nothing known: the title screen shows a box for each game, and A asks for the folder. One
    without a dump is refused under the game; one with OoT3D alone gives the ocarina, and MM3D's box then asks for
    another folder, which keeps the first. The options ask again: the folder is kept, and one with mods alone is taken
    beside it."""
    session.expect("picker: on Ocarina of Time 3D, without a dump", 60)
    session.wait(2)
    session.shot("nothing-known")
    pad.stick(32767, 0, 0.3)
    session.expect("picker: on Majora's Mask 3D, without a dump")
    session.wait(1)
    session.shot("nothing-known-second")
    pad.stick(-32767, 0, 0.3)
    session.expect("picker: on Ocarina")
    pad.button("a")
    session.expect("folders: in")
    session.wait(1)
    session.shot("browser-home")
    _browse_to(session, pad, "Empty")
    pad.button("x")
    session.expect("folders: refused")
    session.wait(1)
    session.shot("refused")
    pad.button("a")
    # It opens in the folder just refused.
    session.expect("Empty (")
    pad.button("b")
    session.expect("folders: row Empty")
    _browse_to(session, pad, "One", opened=False)
    pad.button("a")
    session.expect("folders: took")
    if "without" in (line := session.expect("picker: on Ocarina")):
        raise RuntimeError(f"the dump in One was not found: {line}")
    session.wait(2)
    session.shot("one-found")
    pad.stick(32767, 0, 0.3)
    session.expect("picker: on Majora's Mask 3D, without a dump")
    session.wait(1)
    session.shot("other-missing")
    # A click on the box asks as well.
    session.click(0.73, 0.4)
    session.expect("One (")
    session.wait(0.5)
    pad.button("x")
    session.expect("folders: refused")
    session.wait(1)
    session.shot("other-refused")
    pad.button("a")
    session.expect("One (")
    pad.button("b")
    session.expect("folders: row One")
    _browse_to(session, pad, "ROM", opened=False)
    pad.button("a")
    session.expect("folders: took")
    if "without" in (line := session.expect("picker: on Majora")):
        raise RuntimeError(f"the dump in ROM was not found: {line}")
    session.wait(2)
    session.shot("both-found")
    pad.button("x")

    def stick(way: str) -> None:
        pad.stick(*_STICK_WAYS[way], 0.12)
        session.wait(0.1)

    option_category(session, "dumps", stick)
    session.wait(1)
    session.shot("options-system")
    pad.button("a")
    session.expect("options: page Dumps")
    session.wait(1)
    session.shot("options-dumps")
    pad.button("b")
    session.expect("options: page closed")
    session.wait(0.2)
    pad.button("b")
    session.expect("options: closed")
    session.wait(0.5)
    pad.button("x")
    option_category(session, "folders", stick)
    session.wait(1)
    session.shot("options-folders")
    pad.button("a")
    session.expect("folders: in")
    # Esc among the folders is not one that quits from the picker.
    session.key("window", "settings")
    session.wait(0.5)
    pad.button("y")
    session.expect("folders: kept")
    session.expect("picker: on")
    session.wait(1)
    pad.button("x")
    option_category(session, "folders", stick)
    session.wait(1)
    pad.button("a")
    session.expect("folders: in")
    session.expect("folders: row")
    pad.button("b")
    session.expect("folders: row ROM")
    _browse_to(session, pad, "Mods", opened=False)
    session.wait(1)
    session.shot("browser-mods")
    # The first row, "Use this folder", with the mouse.
    session.click(0.5, 0.139)
    session.expect("folders: took")
    session.expect("picker: on Majora")
    session.wait(2)
    session.shot("picker-after-folders")


def _title_tall(session: Session, pad: Gamepad) -> None:
    """The boxes, a refusal and the options of a game without a dump in a window taller than it is wide."""
    session.expect("picker: on Ocarina of Time 3D, without a dump", 60)
    session.wait(2)
    session.shot("nothing-known")
    pad.button("a")
    session.expect("folders: in")
    _browse_to(session, pad, "Empty")
    pad.button("x")
    session.expect("folders: refused")
    session.wait(1)
    session.shot("refused")
    pad.button("x")
    session.expect("options: open for Ocarina")
    session.wait(1)
    session.shot("options")
    session.key("menu", "next")
    session.wait(1)
    session.shot("options-system")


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


def _to_titles(session: Session, pad: Gamepad) -> None:
    """Out of a game by the pad alone: View's options, System, back to the picker."""
    pad.button("select")
    session.expect("options: open for", 10)
    option_category(session, "titles", pad.dpad)
    session.wait(0.25)
    pad.button("a")


def _menu_pad(session: Session, pad: Gamepad) -> None:
    """The menus read the pad by its own button names whatever game was played last: after
    OoT3D, whose set trades X and Y on their way to the game, X still opens the options and
    closes them, and Y does neither; Esc quits from the picker."""
    session.expect("picker: on Ocarina")
    session.wait(2)
    pad.button("a")
    session.expect("booting")
    session.wait(15)
    _to_titles(session, pad)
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
    # The B that closes the options is not one that quits.
    pad.button("x")
    session.expect("options: open", 5)
    session.wait(1)
    pad.button("b", 0.5)
    session.expect("options: closed", 5)
    session.quiet("picker: quit", 2)
    session.key("window", "settings")
    session.expect("picker: quit", 5)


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
    """The shortcut's picker: keys boot OoT3D and the menu key returns; the pad boots MM3D and its
    options return; a click selects OoT3D and a second one does not start it, A does; its options quit."""
    session.wait(8)
    session.shot("picker")
    # The hint line's prompts are the pad's after its press and the mouse's once it moves.
    pad.stick(32767, 0, 0.3)
    session.expect("picker: on Majora", 5)
    session.wait(1)
    session.shot("prompts-pad")
    session.mouse(60, 10)
    session.wait(1)
    session.shot("prompts-mouse")
    session.key("menu", "left")
    session.expect("picker: on Ocarina", 5)
    session.wait(1)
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
    _to_titles(session, pad)
    session.wait(4)
    session.shot("picker-after-mm3d")
    session.click(0.3, 0.5)
    session.expect("picker: on Ocarina", 5)
    session.wait(1)
    session.click(0.3, 0.5)
    session.quiet("picker: picked", 3)
    session.key("menu", "a")
    session.expect("picker: picked Ocarina", 5)
    session.wait(20)
    session.shot("oot3d-again")
    pad.button("select")
    session.expect("options: open for", 10)
    option_category(session, "quit", pad.dpad)
    session.wait(0.5)
    session.shot("quit-row")
    pad.button("a")
    session.expect("options: quit", 5)


def _ended(session: Session, _pad: Gamepad) -> None:
    """How the app ended (docs/plans/0141): a crash is named on the next start's title screen, with a report that
    holds that run's logs; so is a run killed outright; one asked to end leaves nothing to say."""
    user = session.out / "user"
    mark, reports = user / "running.txt", user / "bug-reports"
    session.expect("picker: on ")
    session.wait(2)
    session.shot("nothing-to-say")
    session.crash(signal.SIGSEGV)
    if "a crash: SIGSEGV in the thread z3d" not in (said := mark.read_text()):
        raise RuntimeError(f"the crash left these words: {said!r}")
    with session.again("after-crash") as second:
        second.expect("the last run ended unexpectedly: a crash: SIGSEGV")
        second.wait(4)
        second.shot("title")
        second.crash(signal.SIGKILL)
    with session.again("after-kill") as third:
        third.expect("the last run ended unexpectedly: It was ended from outside")
        third.expect("picker: on ")
    if left := mark.read_text():
        raise RuntimeError(f"a run asked to end left {left!r}")
    kept = sorted(reports.iterdir())
    names = [sorted(path.name for path in report.iterdir()) for report in kept]
    if names != [["README.md", "report.json", "z3d.last.log", "z3d_core.last.log"]] * 2:
        raise RuntimeError(f"the reports hold {names}")
    if "picker: on " not in (kept[0] / "z3d.last.log").read_text():
        raise RuntimeError(f"{kept[0]} does not hold the log of the run that crashed")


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


def _held_pad(session: Session, pad: Gamepad) -> None:
    """A pad connected to the picker with A down picks nothing until A is let go and pressed again."""
    session.expect("picker: on ")
    session.wait(PICKER_LOADED)
    if "a button held already" not in (opened := pad.attach(held="a")):
        raise RuntimeError(f"the app did not see A held as the pad came: {opened}")
    session.quiet("picker: picked", 3)
    session.shot("still-the-picker")
    pad.hold("a", False)
    session.quiet("picker: picked", 1)
    pad.button("a")
    session.expect("picker: picked ")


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

    option_category(session, "cutscene_skip", menu, "options")
    session.key("menu", "a")
    session.expect("options: cutscene_skip = Off")
    session.shot("skip-off")
    _option_tabs(session)
    option_category(session, "fullscreen", menu)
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

    option_category(session, "quick_text", menu, "options")
    session.key("menu", "a")
    session.expect("options: quick_text = Off")
    session.shot("quick-text-off")
    _option_tabs(session)
    option_category(session, "frame_interpolation", menu)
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


def _button_icons(session: Session, pad: Gamepad, file_1: Callable[[Session], None], kept: bool) -> None:
    """A PlayStation pad's own pictures in play, on the pause menu's Items tab, in the options and on the ocarina's
    screen; with the Xbox pad's chosen in the options everything shows those, the ocarina's while it is still up where
    its screen is `kept` (Escape puts MM3D's away)."""
    pad.attach(playstation=True)
    file_1(session)
    pad.stick(32767, 0, 0.2)
    session.wait(1)
    session.shot("play")
    pad.button("start")
    session.wait(2)
    session.shot("items")
    pad.button("b")
    session.wait(2)
    pad.dpad("down")
    session.wait(3)
    session.shot("ocarina")
    if not kept:
        session.key("window", "settings")
        session.wait(3)
    session.key("window", "settings")
    option_category(session, "button_icons", pad.dpad)
    session.wait(0.3)
    session.shot("options")
    pad.button("a")
    session.expect("options: button_icons = Xbox")
    session.wait(0.3)
    pad.dpad("up")
    session.wait(0.3)
    session.shot("options-xbox")
    session.key("window", "settings")
    session.expect("options: closed")
    pad.stick(0, 32767, 0.2)
    session.wait(1)
    session.shot("xbox")
    if not kept:
        pad.button("start")
        session.wait(2)
        session.shot("items-xbox")


def _language(session: Session, pad: Gamepad) -> None:
    """The Language row from the picker, and over the running game, which boots again by itself and speaks it."""
    def menu(way: str) -> None:
        session.wait(0.2)
        session.key("menu", way)

    session.expect("picker: on ")
    session.wait(PICKER_LOADED)
    session.key("menu", "x")
    for language, shot in (("Français", "french"), ("Español", "spanish")):
        option_category(session, "language", menu)
        menu("a")
        session.expect(f"options: language = {language}")
        session.shot(f"option-{shot}")
        menu("b")
        session.expect("options: closed")
        if shot == "spanish":
            session.expect("booting again")
        else:
            session.key("menu", "a")
        session.wait(20)
        session.key("name", "start")
        session.wait(5)
        session.shot(f"files-{shot}")
        if shot == "french":
            session.key("window", "settings")


# What the achievement scenarios' player has of each game: earned on two days, with the Debug menu, had earlier.
ACHIEVED = (1766500000, 1766600000, -1, 0)


def _achieved(cfg: Config, user: Path, _out: Path) -> None:
    """Each game's first achievements earned as ACHIEVED says, where the app keeps them
    (app/src/achievement_book.hpp)."""
    for game in ("oot3d", "mm3d"):
        first = games.layout(cfg.repo, game).achievements["list"][:len(ACHIEVED)]
        kept = user / "achievements" / f"{game}.json"
        kept.parent.mkdir(parents=True, exist_ok=True)
        kept.write_text(json.dumps({"earned": [
            {"id": one["id"], "at": abs(at), "casual": at < 0} for one, at in zip(first, ACHIEVED, strict=True)]}))


def _achievement_page(session: Session, game: str) -> None:
    """From the open options: the achievements' page, its first rows, one further down and the last."""
    def menu(way: str) -> None:
        session.wait(0.2)
        session.key("menu", way)

    ids = [one["id"] for one in games.layout(config.REPO, game).achievements["list"]]
    option_category(session, "achievements", menu)
    session.wait(0.3)
    session.shot(f"{game}-row")
    menu("a")
    session.expect("options: page Achievements:", 5)
    session.expect(f"options: row achievement:{ids[0]}", 5)
    session.wait(0.3)
    session.shot(f"{game}-first")
    menu("right")
    session.expect(f"options: row achievement:{ids[6]}", 5)
    session.wait(0.3)
    session.shot(f"{game}-further")
    menu("left")
    session.expect(f"options: row achievement:{ids[0]}", 5)
    menu("up")
    session.expect(f"options: row achievement:{ids[-1]}", 5)
    session.wait(0.3)
    session.shot(f"{game}-last")
    menu("b")
    session.expect("options: page closed", 5)
    menu("b")


def _achievements(session: Session, pad: Gamepad) -> None:
    """The picker's options for each game: the achievements' page lists that game's."""
    for _ in range(2):
        game = "oot3d" if "Ocarina" in session.expect("picker: on ") else "mm3d"
        session.wait(PICKER_LOADED)
        session.key("menu", "x")
        _achievement_page(session, game)
        session.expect("picker: on ")
        session.wait(0.3)
        session.key("menu", "right" if game == "oot3d" else "left")


def _achievements_mm3d(session: Session, pad: Gamepad) -> None:
    """MM3D in play: Esc's options hold the achievements' page."""
    _mm3d_file_1(session)
    session.key("window", "settings")
    session.expect("options: open for", 10)
    _achievement_page(session, "mm3d")
    session.expect("options: closed", 5)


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


def _menus_mm3d(session: Session, pad: Gamepad) -> None:
    """MM3D's single-screen menus with the notebook owned: Menu opens the Items tab, RT steps through
    every tab to the Notebook and stops there, LT goes back; the stick moves Gear's cursor. A click
    on a tab opens it, on a cell takes the cursor there and on a slot gives it the item. On the
    keyboard the slots are its eight: 7 takes the item, E and Q step through the tabs and
    Backspace closes."""
    _mm3d_file_1(session)
    pad.button("start")
    session.wait(2)
    session.shot("pad-items")
    for tab in list(MM3D_TABS)[1:]:
        pad.trigger("righttrigger")
        session.wait(2)
        session.shot(f"pad-{tab}")
    pad.trigger("righttrigger")
    session.wait(1)
    session.shot("pad-last")
    for _ in range(3):
        pad.trigger("lefttrigger")
        session.wait(2)
    for x, y in ((0, 32767), (32767, 0)):
        pad.stick(x, y, 0.2)
        session.wait(0.5)
    session.shot("pad-gear-moved")
    for tab in ("songs", "masks", "items"):
        session.click_top(*MM3D_TABS[tab])
        session.wait(2)
        session.shot(f"click-{tab}")
    # The first row's last cell, the bombs, then the first slot.
    session.click_top(12 + 4 * 36 + 16, 36 + 16)
    session.wait(1)
    session.click_top(206 + 10, 140 + 12 + 8)
    session.wait(1)
    session.shot("click-assigned")
    session.key("slot", "7")
    session.wait(1)
    session.shot("key-assigned")
    session.key("pause", "r")
    session.wait(2)
    session.key("pause", "r")
    session.wait(2)
    session.shot("key-gear")
    session.key("pause", "l")
    session.wait(2)
    session.shot("key-masks")
    session.key("pause", "b")
    session.wait(2)
    session.shot("closed")


def _old_menus_mm3d(session: Session, pad: Gamepad) -> None:
    """MM3D's own pause screens, which no player is offered (menu_layout's `hidden`): Items with the
    slots' column, a click on its Masks tab, Menu, which leaves where B is a slot's, then Gear and
    the map from play."""
    _mm3d_file_1(session)
    pad.button("start")
    session.wait(2)
    session.shot("items")
    # The first of the tabs down the left (patch/mm3d/item_screens.cpp).
    session.click_top(52, 59)
    session.wait(2)
    session.shot("masks")
    pad.button("start")
    session.wait(2)
    for name, press in (("gear", "start"), ("map", "select")):
        _chorded(pad, press)
        session.wait(3)
        session.shot(name)
        pad.button("b")
        session.wait(3)
    session.shot("play")


def _pause_wide(session: Session, pad: Gamepad) -> None:
    """OoT3D's own pause screens, which no player is offered (menu_layout's `hidden`), on the widened
    top screen: the save prompt's book fills it and BACK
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


def _whole_inventory(session: Session, pad: Gamepad) -> None:
    """Every item is on the Items tab and can be chosen, the boots on the game's button nodes too: the
    Hover Boots assigned to a slot and worn, a child's item put among those nodes; Biggoron's Sword has
    its own name on Gear (issue 0206)."""
    _oot3d_file_1(session)
    session.key("play", "item_screen")
    session.wait(2)
    session.shot("items")
    column, row = WHOLE_GRID_PITCH
    for name, down in (("iron-boots", 0), ("hover-boots", 1)):
        session.click_top(WHOLE_GRID[0] + 5 * column, WHOLE_GRID[1] + down * row)
        session.wait(0.7)
        session.shot(name)
    session.key("slot", "7")
    session.wait(0.5)
    session.shot("assigned")
    # The Slingshot, which a grown Link has no use for, taken and put where the Iron Boots are.
    session.click_top(WHOLE_GRID[0], WHOLE_GRID[1] + row)
    session.wait(0.7)
    session.key("pause", "a")
    session.wait(0.7)
    session.click_top(WHOLE_GRID[0] + 5 * column, WHOLE_GRID[1])
    session.wait(1)
    session.shot("traded")
    session.key("pause", "r")
    session.wait(1.5)
    session.click_top(WHOLE_GRID[0] + 2 * column, WHOLE_GRID[1])
    session.wait(0.7)
    session.shot("biggoron")
    session.key("pause", "b")
    session.wait(1.5)
    session.key("slot", "7")
    session.wait(1.5)
    session.shot("worn")


def _whole_inventory_room(session: Session, pad: Gamepad) -> None:
    """The Nintendo 64 style's Items page with a young Link's whole inventory: each item once."""
    _oot3d_file_1(session)
    session.key("play", "item_screen")
    session.wait(2)
    session.shot("items")


def _menus_keys(session: Session, pad: Gamepad) -> None:
    """OoT3D's single-screen menus from the keyboard and the pad (issues 0055, 0058, 0059, 0061,
    0062): Tab opens the Items tab, its slots the keyboard's eight; E and Q step to Gear and
    back; Space takes the cursor's item and 8 assigns it to its slot; Backspace closes. On the pad X leaves the menus
    open, B closes them and RT shows every tab; a click reaches the cells at the panel's left edge."""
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
    # Every tab with the pad, then a click on the left half of a tab's first cells, left of where
    # the stylus reaches: Gear's first shield and the list's fourth song.
    pad.button("start")
    session.wait(2)
    for tab in ("gear", "quest", "songs", "map"):
        pad.trigger("righttrigger")
        session.wait(1.5)
        session.shot(f"pad-{tab}")
    pad.trigger("lefttrigger")
    session.wait(1.5)
    session.click_top(24, 38 + 3 * 14.5 + 7)
    session.wait(1)
    session.shot("click-song")
    for _ in range(2):
        pad.trigger("lefttrigger")
        session.wait(1.5)
    session.click_top(20, 44 + 30 + 13)
    session.wait(1)
    session.shot("click-gear")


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

    option_category(session, "target_hold", menu, "options")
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

    option_category(session, "warp", arrow, "gameplay")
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
    """A new MM3D file: the game's name request opens the stone keyboard over its files, a typed name is
    taken, and the file starts with it. In play the item screen opens and Escape closes it, without
    the app's options."""
    session.wait(20)
    _mm3d_first_name(session, "Link")
    session.shot("keyboard")
    # Link is filled in: the first letter typed takes his place, as over a selected word.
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
    # The scene's last lines take no Menu key: the screen is up when the mouse is let go.
    deadline = time.monotonic() + 30
    while True:
        session.key("play", "item_screen")
        try:
            session.expect("mouse released", 3)
            break
        except RuntimeError:
            if time.monotonic() > deadline:
                raise
    session.wait(1)
    session.shot("items")
    session.key("window", "settings")
    session.quiet("options: open", 2)
    session.shot("closed")


_STICK_WAYS = {"up": (0, -32767), "down": (0, 32767), "right": (32767, 0)}


def option_category(session: Session, row: str, press: Callable[[str], object],
                     shot: str | None = None) -> None:
    """From the open options, goes tab by tab to the category that lists `row`, opens its submenu
    when it is in one, and presses "down" (with `press`) to the row, each step waiting on the menu's log line."""
    def step(way: str) -> None:
        # A press right after a release would read as held.
        session.wait(0.2)
        press(way)

    def to_row(wanted: str) -> None:
        for _ in range(40):
            if session.expect("options: row ", 5).endswith(f"options: row {wanted}"):
                return
            step("down")
        raise RuntimeError(f"the options never reached the row {wanted}")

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
        to_row(submenu)
        session.wait(0.2)
        session.key("menu", "a")
        session.expect("options: page ", 5)
    to_row(row)


KEPT_OPTIONS = {"quick_text": 0, "ocarina_microphone": 1}


def _options_kept_files(cfg: Config, user: Path, out: Path) -> None:
    """OoT3D as an update leaves it, its set to be made again, with the player's choices for the patch."""
    _without_set(cfg, user, out, "oot3d")
    _store_options(cfg, user, "oot3d", KEPT_OPTIONS)


def _options_kept(session: Session, pad: Gamepad) -> None:
    """A choice in the picker for a game whose set is to be made again leaves the patch's options in the
    player's file, which the picker cannot show before the set is there."""
    game = session.expect("picker: on ")
    session.wait(PICKER_LOADED)
    while "Ocarina" not in game:
        session.key("menu", "right")
        game = session.expect("picker: on ")
    session.key("menu", "x")
    def menu(way: str) -> None:
        session.wait(0.2)
        session.key("menu", way)

    option_category(session, "resolution", menu, "options")
    session.key("menu", "a")
    session.expect("options: resolution = ")
    files = list((session.out / "user" / "options").glob("*.json"))
    kept = json.loads(files[0].read_text()) if len(files) == 1 else {}
    if "resolution" not in kept or any(kept.get(name) != value for name, value in KEPT_OPTIONS.items()):
        raise RuntimeError(f"the player's options are now {kept} in {files}")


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

    option_category(session, "hud_size", arrow, "options")
    session.press(["Right"])
    session.expect("options: hud_size = ", 5)
    _option_tabs(session)
    option_category(session, "resolution", arrow)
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


# A finger's drag over the free side, in shares of the window, and a mouse's sweep in counts.
LOOK_DRAG = ((0.60, 0.60), (0.80, 0.60))
LOOK_SWEEP = (12, 0)


def _aim_inverted(session: Session, pad: Gamepad, game: str, file_1: Callable[[Session], None]) -> None:
    """"First person and aiming" at Invert both, every present recorded: each stick turns the first-person view and
    the aimed item the other way round, a finger's drag too, and the mouse its own way (docs/issues/0191)."""
    session.expect("frame interpolation on", 60)
    file_1(session)

    def turned(name: str, shown: list[Path], part: picture_shift.Part, axis: int, sign: int) -> None:
        middle = statistics.median(step[axis] for step in picture_shift.shifts(shown, part))
        with (session.out / "steps.txt").open("a") as kept:
            kept.write(f"{name}: middle {middle:.2f}\n")
        if middle * sign < 1:
            raise RuntimeError(f"{name}: the view went {middle:.2f} pixels a present")

    def during(turn: Callable[[], None]) -> list[Path]:
        first = len(_presents(session))
        turn()
        shown = _presents(session)[first:]
        session.wait(1)
        return shown[len(shown) // 4:-IN_WRITING]

    def sweep() -> None:
        for _ in range(60):
            session.mouse(*LOOK_SWEEP)
            time.sleep(SMOOTH_AIM_EVERY)

    session.key("play", "first_person")
    session.expect("mouse aim:")
    session.wait(1.5)
    for side in ("left", "right"):
        turned(f"look, {side} stick right", _stick_turn(session, pad, side, STICK_AIM, 0), LOOK_VIEW, 0, -1)
    turned("look, mouse right", during(sweep), LOOK_VIEW, 0, 1)
    fingers = Fingers(session)
    turned("look, finger right", during(lambda: fingers.drag(*LOOK_DRAG, 1.0)), LOOK_VIEW, 0, -1)
    session.key("play", "action")
    session.expect("mouse camera:")
    session.wait(1.5)
    session.key("slot", "0")
    session.expect("mouse aim:")
    session.wait(1.5)
    for side in ("left", "right"):
        turned(f"aimed, {side} stick up", _stick_turn(session, pad, side, 0, -STICK_AIM), AIMED_PARTS[game][0], 1, 1)
    session.shot("aimed")


# Of the speed asked for; a busy machine takes a little.
FAST_SPEED = 0.95


def _fast_forward(session: Session, pad: Gamepad) -> None:
    """Fast-forward in play: T, the pad's LB with the left stick's click and the touch button each switch it, the game runs at
    the option's speed meanwhile and at the console's afterwards (docs/plans/0192-fast-forward.md)."""
    _oot3d_file_1(session)
    fingers = Fingers(session)

    def speed() -> float:
        # The report under way began before the switch.
        session.expect("pacing ", 15)
        line = session.expect("pacing ", 15)
        with (session.out / "pacing.txt").open("a") as kept:
            kept.write(line + "\n")
        return float(line.split("speed=")[1].split()[0])

    session.key("window", "fast_forward")
    session.expect("the game runs at 2x", 5)
    session.wait(1)
    session.shot("key-on")
    if (fast := speed()) < 2 * FAST_SPEED:
        raise RuntimeError(f"the game runs at {fast:.0%} with fast-forward on")
    session.key("window", "settings")
    session.expect("the game runs at 1x", 5)
    session.wait(1)
    session.shot("options")
    session.key("window", "settings")
    session.expect("the game runs at 2x", 5)
    _chorded(pad, "ls")
    session.expect("the game runs at 1x", 5)
    if (slow := speed()) > 1.05:
        raise RuntimeError(f"the game runs at {slow:.0%} with fast-forward off")
    session.shot("pad-off")
    fingers.tap(0.75, 0.6)
    session.wait(1)
    session.shot("touch-off")
    fingers.press("fast_forward")
    session.expect("the game runs at 2x", 5)
    session.wait(1)
    session.shot("touch-on")
    fingers.press("fast_forward")
    session.expect("the game runs at 1x", 5)


# What the pad's gyroscope reads lying still, in degrees a second.
GYRO_BIAS = (0.6, -0.8, 0.4)
# A turn of the view by the mouse (counts at 0.05 degrees each) and the same one by the pad: its
# rate about x, y and z, for a second, and how far its far edge is raised. The second turns the
# leaning pad about the way up, which its y and its z share.
LEANT = math.radians(45)
GYRO_TURNS = (("right-20", (400, 0), (0, -20, 0), 0),
              ("right-20-leant", (400, 0), (0, -20 * math.cos(LEANT), 20 * math.sin(LEANT)), 45),
              ("down-15", (0, 300), (-15, 0, 0), 0))
# The part of the picture without the HUD, by which two views are compared.
BARE_VIEW = (0.12, 0.10, 0.50, 0.75)
# The steady turn that is judged present by present, in degrees a second.
GYRO_PAN = 40


def _apart(before: Path, after: Path) -> float:
    """How different two views are, in the difference that a turn by one pixel makes: the same view is
    under 1, a view 15 degrees away is above 7."""
    def bare(shot: Path) -> Image.Image:
        with Image.open(shot) as image:
            return image.convert("L").crop([round(at * of) for at, of in zip(BARE_VIEW, image.size * 2, strict=True)])

    def difference(a: Image.Image, b: Image.Image) -> float:
        return ImageStat.Stat(ImageChops.difference(a, b)).mean[0]

    a, b = bare(before), bare(after)
    return difference(a, b) / max(difference(a, ImageChops.offset(a, 1, 0)), difference(a, ImageChops.offset(a, 0, 1)))


def _same_view(session: Session, name: str, before: Path, after: Path) -> None:
    apart = _apart(before, after)
    with (session.out / "views.txt").open("a") as kept:
        kept.write(f"{name}: {apart:.2f} pixels apart\n")
    if apart >= 1:
        raise RuntimeError(f"{name}: the views are {apart:.2f} pixels apart")


def _aim_gyro(session: Session, pad: Gamepad, file_1: Callable[[Session], None]) -> None:
    """The first-person view by the gyroscope of a pad with a bias: lying still it does not turn the
    view, turned it takes it where the mouse takes it for the same angle, and turned back, back."""
    session.expect("frame interpolation on", 60)
    pad.attach(gyro=True)
    file_1(session)

    def turn(rate: tuple[float, float, float], seconds: float, lean: int = 0) -> None:
        pad.turn(tuple(axis + bias for axis, bias in zip(rate, GYRO_BIAS, strict=True)), seconds, lean)

    still = (0.0, 0.0, 0.0)
    turn(still, 3)
    session.key("play", "first_person")
    session.expect("mouse aim:")
    session.wait(1.5)
    start = session.shot("start")
    turn(still, 6)
    _same_view(session, "still", start, session.shot("still"))
    for name, counts, rate, lean in GYRO_TURNS:
        # Of now: the light changes with the hour.
        start = session.shot(f"{name}-start")
        session.mouse(*counts)
        session.wait(1)
        by_mouse = session.shot(f"{name}-mouse")
        if _apart(start, by_mouse) < 4:
            raise RuntimeError(f"{name}: the mouse did not turn the view")
        session.mouse(*(-count for count in counts))
        session.wait(1)
        # The pad comes to its lean before it turns.
        turn(still, 2, lean)
        turn(rate, 1, lean)
        session.wait(1)
        by_pad = session.shot(f"{name}-pad")
        _same_view(session, name, by_mouse, by_pad)
        turn(tuple(-axis for axis in rate), 1, lean)
        session.wait(1)
        _same_view(session, f"{name}, back", start, session.shot(f"{name}-back"))
    first = len(_presents(session))
    turn((0, -GYRO_PAN, 0), STICK_AIM_SECONDS)
    shown = _presents(session)[first:]
    _steady(session, "pan by the pad", [x for x, _ in picture_shift.shifts(shown[len(shown) // 4:-IN_WRITING], LOOK_VIEW)],
            True)


# Fast turns of an aimed item, (x, y) counts a move and how many moves: up, down over the whole
# pitch, each way round and both at once. One move a game tick or so.
FAST_AIM = ((0, -60, 8), (0, 60, 16), (0, -60, 8), (300, 0, 12), (-300, 0, 12), (200, -80, 8), (-200, 80, 14),
            (200, -80, 8), (500, 0, 8), (-500, 60, 8))
FAST_AIM_EVERY = 0.033
# The view rests between two ways: the present it turned back at would be unlike both its neighbours.
FAST_AIM_REST = 0.2
# The item and the arm that holds it, and how much further a present may be from both its
# neighbours there than they are from each other, in levels of 255: the turning view stays under 7,
# another arm is above 20.
HELD_PART = (0.15, 0.40, 0.75, 0.98)
ODD_PRESENT = 15.0


def _aim_turns_fast(session: Session, file_1: Callable[[Session], None]) -> None:
    """Every present recorded (--record): the mouse turns an aimed item fast every way, and no
    present shows it or the arm that holds it otherwise than the presents beside it do."""
    session.expect("frame interpolation on", 60)
    file_1(session)
    session.key("slot", "0")
    session.expect("mouse aim:")
    session.wait(1.5)
    first = len(_presents(session))
    for x, y, moves in FAST_AIM:
        for _ in range(moves):
            session.mouse(x, y)
            time.sleep(FAST_AIM_EVERY)
        time.sleep(FAST_AIM_REST)
    shown = _presents(session)[first:-IN_WRITING]
    odd = picture_shift.odd_ones(shown, HELD_PART)
    with (session.out / "odd.txt").open("w") as kept:
        kept.writelines(f"{frame.name} {by:.1f}\n" for frame, by in zip(shown[1:-1], odd, strict=True))
    wrong = [frame.name for frame, by in zip(shown[1:-1], odd, strict=True) if by > ODD_PRESENT]
    if len(shown) < 100 or wrong:
        raise RuntimeError(f"{len(wrong)} of {len(shown)} presents show another arm: {' '.join(wrong[:8])} (odd.txt)")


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
# A place whose arrival cutscene File 1 has not seen (OoT3D: eventChkInf's entrance flags).
SKIP_WARPS = {"oot3d": ("Towns", "Zora's Domain"), "mm3d": ("Overworld", "Termina Field")}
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

    option_category(session, row, arrow)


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


# Where the stairs show, from where Link comes in; MM3D's file is there.
STAIRS_PLACE = {"oot3d": ("Dungeons", "Spirit Temple")}


def _boot_options(session: Session, game: str, file_1: Callable[[Session], None]) -> None:
    """The options a game reads as it boots, changed in play: the language, then the stairs. Each time the game
    goes on where Link walked to, in the other language or on the other stairs, and the file on the card stays
    as it was."""
    file_1(session)
    if game in STAIRS_PLACE:
        _debug_open(session, "warp")
        _debug_warp(session, *STAIRS_PLACE[game], shots=False)
        session.expect("options: closed", 5)
        session.wait(8)
    card = _debug_save_file(session, game)
    session.key("stick", "up", 1.0)
    session.wait(1)
    session.shot("before")
    for row, shot in (("language", "language"), ("stair_steps", "stairs")):
        _debug_open(session, row)
        session.wait(0.25)
        session.key("menu", "a")
        session.expect(f"options: {row} = ", 5)
        session.wait(0.4)
        session.shot(f"{shot}-row")
        session.key("window", "settings")
        session.expect("booting again, to the same place", 30)
        # What the window holds while the game boots.
        session.shot(f"{shot}-booting")
        session.expect("kept play: back", 60)
        for _ in range(6):
            session.shot(f"{shot}-back")
            session.wait(0.4)
        session.wait(3)
        session.shot(f"{shot}-after")
        # The menus still open: their screens take the stylus.
        session.key("play", "item_screen")
        session.expect("the screen is for stylus", 5)
        session.wait(1.5)
        session.shot(f"{shot}-paused")
        session.key("name", "b")
        session.expect("the screen is for play", 5)
        session.wait(1)
        if _debug_save_file(session, game) != card:
            raise RuntimeError("the file on the card was written")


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
    if game == "oot3d":
        # The place's grass says Link is there. An ask that finds the Time row's scene change just
        # begun is dropped (patch/oot3d/debug_tools.cpp): it is made once more.
        try:
            session.expect(" tufts in ", 15)
        except RuntimeError:
            _debug_open(session, "warp")
            _debug_warp(session, second_area, second_place, False)
            session.expect(" tufts in ", 15)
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
    if game == "oot3d":
        # The loaded state's new renderer is given the place's grass again.
        session.expect(" tufts in ", 5)
    session.wait(2)
    session.shot("state-loaded")


# How often a saved state is loaded in a row, and the wait before each load in turn, in seconds.
STATE_LOADS = 12
STATE_WAITS = (0.1, 0.6, 2.5)


def _state_loads(session: Session, file_1: Callable[[Session], None]) -> None:
    """A state saved from Esc's options in play and loaded many times over, soon after the last load and later,
    Link walking between (0138); then the pause menu's Save once and one load more."""
    file_1(session)
    _debug_open(session, "save_state")
    session.key("menu", "a")
    session.expect("debug: state saved", 30)
    session.expect("options: closed", 5)

    def load(wait: float) -> None:
        session.wait(wait)
        _debug_open(session, "load_state")
        session.wait(0.25)
        session.key("menu", "a")
        session.expect("debug: state loaded", 30)
        session.expect("options: closed", 5)

    for number in range(STATE_LOADS):
        load(STATE_WAITS[number % len(STATE_WAITS)])
        session.key("stick", "up", 0.4)
    session.wait(2)
    session.shot("loaded")
    session.key("play", "item_screen")
    session.wait(2)
    session.shot("menu")
    session.key("name", "start")
    session.wait(3)
    session.shot("saved")
    session.key("menu", "b")
    session.wait(2)
    load(0.6)
    session.wait(3)
    session.shot("end")


# How far a picture may be from the one the app was left on, in brightness out of 255: grass, water and Link's breath
# go on, and the shot after a start comes a moment later.
SAME_MOMENT = 6.0
# From a start to the game's first picture.
GOES_ON_WITHIN = 60


class Resumed:
    """The app ended while it was in the background and opened again, over and over, on one player's files
    (docs/plans/0169-android-a-killed-game-resumes.md)."""

    def __init__(self, first: Session, game: str) -> None:
        self.session = first
        self.game = game
        self.file = first.out / "user" / "suspended" / f"{game}.suspended"
        self._first = first
        self._starts = 0
        low = GameSet.named(config.REPO, game).title_id[8:].lower()
        self._card = next((first.out / "user").rglob(f"title/*/{low}/data/00000001"))

    def saves(self) -> dict[str, bytes]:
        return {str(path.relative_to(self._card)): path.read_bytes() for path in self._card.rglob("*") if path.is_file()}

    def left(self) -> str:
        """The app is left, and its state is there; the app's line of how that went."""
        Phone(self.session).leave()
        line = self.session.expect("[suspend] written in", 10)
        with (self._first.out / "times.txt").open("a") as times:
            times.write(line + "\n")
        if not self.file.exists():
            raise RuntimeError(f"{self.file} is missing")
        return line

    def kill(self) -> None:
        self.session.crash(signal.SIGKILL)

    def open(self) -> None:
        """The app is opened again, whatever it does then."""
        self.close()
        self._starts += 1
        self.session = self._first.again(f"start-{self._starts}")
        self.session.__enter__()

    def close(self) -> None:
        if self.session is not self._first:
            self.session.__exit__()

    def goes_on(self, held: bool = False) -> None:
        """This start went straight on with the game, and the file is gone once it runs: not yet when a menu of the
        app's `held` it."""
        line = self.session.expect("on again after", GOES_ON_WITHIN)
        with (self._first.out / "times.txt").open("a") as times:
            times.write(line + "\n")
        self.session.wait(1.5)
        if "picker: on" in (self.session.out / "gamescope.log").read_text(errors="replace"):
            raise RuntimeError("the title selector was up before the game")
        if not held:
            self.runs()

    def runs(self) -> None:
        if self.file.exists():
            raise RuntimeError(f"{self.file} is still there with the game going on")

    def refused(self, why: str) -> None:
        """This start dropped the state, said so and is on the title selector."""
        self.session.expect(f"not gone on with, and removed: {why}", 30)
        self.session.expect("picker: on ", 30)
        if self.file.exists():
            raise RuntimeError(f"{self.file} was refused and is still there")

    def round(self, label: str, moves: bool = False, held: bool = False) -> None:
        """Left at this moment, ended, opened again: the picture is the one it was left on, but for a scene that
        `moves`, and the card is as it was."""
        card = self.saves()
        earlier = self.session.shot(f"{label}-earlier")
        self.session.wait(2)
        before = self.session.shot(f"{label}-before")
        alone = _picture_change(earlier, before)
        self.left()
        self.kill()
        self.open()
        self.goes_on(held)
        since = time.monotonic()
        apart = []
        for number in range(1 if moves else 4):
            shot = self.session.shot(f"{label}-after-{number}")
            apart.append((time.monotonic() - since, _picture_change(before, shot)))
            self.session.wait(1.5)
        with (self._first.out / "pictures.txt").open("a") as pictures:
            pictures.write(f"{label}: {alone:.1f} by itself before; after, " +
                           ", ".join(f"{change:.1f} at {at:.1f} s" for at, change in apart) + "\n")
        if not moves and apart[0][1] > SAME_MOMENT:
            raise RuntimeError(f"{label}: the picture is {apart[0][1]:.1f} from the one it was left on")
        if self.saves() != card:
            raise RuntimeError(f"{label}: the card was written")


def _resume_pick(session: Session, game: str) -> None:
    """The picker's `game`, booted."""
    title = games.TITLES[game]
    line = session.expect("picker: on ")
    session.wait(PICKER_LOADED)
    if title not in line:
        session.key("menu", "right")
        session.expect(f"picker: on {title}")
        session.wait(0.5)
    session.key("menu", "a")
    session.expect("booting ", 20)


def _resume(session: Session, game: str, file_1: Callable[[Session], None]) -> None:
    """Android's kill, as near as this computer has it: the app is told that it is left, and is ended with SIGKILL.
    The next start goes on at that moment: in the title's scene, in play, in the pause menu, in the app's options
    and in the middle of a save. Coming back to an app that still runs, and leaving the game, remove the state."""
    _resume_pick(session, game)
    session.wait(12)
    resumed = Resumed(session, game)
    try:
        resumed.round("title", moves=True)
        file_1(resumed.session)
        resumed.session.key("stick", "up", 0.8)
        resumed.session.wait(1.5)
        resumed.round("play")
        # Come back to: nothing is left behind, and the game goes on.
        resumed.left()
        resumed.session.wait(1)
        Phone(resumed.session).come_back()
        resumed.session.expect("window back", 5)
        resumed.session.wait(1)
        if resumed.file.exists():
            raise RuntimeError("the state is still there after a return")
        before = resumed.session.shot("returned")
        # Onwards: the way back is the way out of the Deku Tree.
        resumed.session.key("stick", "up", 0.5)
        if _picture_change(before, resumed.session.shot("returned-walked")) < 0.5:
            raise RuntimeError("the game stands still after a return")
        resumed.session.wait(1.5)
        resumed.session.key("play", "item_screen")
        resumed.session.wait(2)
        resumed.round("pause")
        # The menu's Save, left while it writes, and gone on with to its end.
        resumed.session.key("name", "start")
        resumed.session.wait(0.2)
        resumed.left()
        resumed.kill()
        resumed.open()
        resumed.goes_on()
        resumed.session.wait(4)
        resumed.session.shot("saved")
        resumed.session.key("menu", "b")
        resumed.session.wait(2)
        resumed.session.key("window", "settings")
        resumed.session.expect("options: open for", 10)
        resumed.session.wait(1)
        resumed.round("options", held=True)
        resumed.session.expect("options: open for", 10)
        resumed.session.key("window", "settings")
        resumed.session.expect("options: closed", 5)
        resumed.session.wait(1)
        resumed.session.shot("options-closed")
        resumed.runs()
        # A boot for the language, in which the game has no state of its own.
        _debug_open(resumed.session, "language")
        resumed.session.wait(0.25)
        resumed.session.key("menu", "a")
        resumed.session.expect("options: language = ", 5)
        resumed.session.key("window", "settings")
        resumed.session.expect("booting again, to the same place", 30)
        resumed.session.wait(0.3)
        Phone(resumed.session).leave()
        resumed.session.expect("stands in", 10)
        resumed.kill()
        resumed.open()
        resumed.goes_on()
        resumed.session.expect("kept play: back", 60)
        resumed.session.wait(2)
        resumed.session.shot("language")
        # Out of the game: nothing to go on with.
        resumed.session.key("window", "settings")
        resumed.session.expect("options: open for", 10)
        option_category(resumed.session, "titles", lambda way: (resumed.session.wait(0.2), resumed.session.key("menu", way)))
        resumed.session.wait(0.25)
        resumed.session.key("menu", "a")
        resumed.session.expect("picker: on ", 20)
        Phone(resumed.session).leave()
        resumed.kill()
        if resumed.file.exists():
            raise RuntimeError("the title selector left a state")
    finally:
        resumed.close()


def _resume_refused(session: Session, _pad: Gamepad) -> None:
    """The states a start does not go on with: each is said to be dropped, removed, and the title selector comes
    up. One the system closes in the background without a kill stays."""
    _resume_pick(session, "oot3d")
    session.wait(12)
    resumed = Resumed(session, "oot3d")
    resumed.left()
    # Closed by the system while away: the app ends in order.
    assert session._app is not None and session._gamescope
    os.kill(session._app, signal.SIGTERM)
    session._gamescope.wait(timeout=30)
    good = resumed.file.read_bytes()
    save = max(resumed._card.rglob("*.bin"), key=lambda path: path.stat().st_size)

    def cut() -> None:
        resumed.file.write_bytes(good[:len(good) // 2])

    def changed() -> None:
        resumed.file.write_bytes(good[:len(good) // 2] + b"changed" + good[len(good) // 2 + 7:])

    def no_header() -> None:
        resumed.file.write_bytes(b"nothing")

    def another() -> None:
        at = good.index(b"z3d ") + 4
        resumed.file.write_bytes(good[:at] + b"9" + good[at + 1:])

    def tried() -> None:
        resumed.file.with_suffix(".tried").write_bytes(b"")

    def saved() -> None:
        data = save.read_bytes()
        save.write_bytes(bytes([data[0] ^ 1]) + data[1:])

    try:
        for spoil, why in ((cut, "The suspended game is damaged"), (changed, "The suspended game is damaged"),
                           (no_header, "The suspended game is damaged"), (another, "It was suspended by another version"),
                           (tried, "An earlier start ended while it was loading it"),
                           (saved, "The game's save has changed since")):
            resumed.file.write_bytes(good)
            spoil()
            resumed.open()
            resumed.refused(why)
            resumed.session.wait(1)
        # The first state as it was, with the save as it was, still goes.
        saved()
        resumed.file.write_bytes(good)
        resumed.open()
        resumed.goes_on()
        resumed.session.shot("goes-on")
        # Quit in front.
        resumed.close()
        if resumed.file.exists():
            raise RuntimeError("a quit left a state")
    finally:
        resumed.close()


# The places a game's stored pipelines are gathered in, (area, place) as the Debug menu lists them.
PIPELINE_WARPS = {"oot3d": (("Towns", "Kakariko Village"), ("Overworld", "Lake Hylia")),
                  "mm3d": (("Overworld", "Termina Field"), ("Towns", "West Clock Town"))}
PIPELINES_STORED_SECONDS = 60


def _pipelines_stored(session: Session, game: str, file_1: Callable[[Session], None]) -> None:
    """File 1 and two warps: the driver's compiled pipelines reach the disk while the game runs, since a phone ends
    an app without closing it (0139). waits.txt is every wait of a draw for its pipeline the core logged."""
    file_1(session)
    for area, place in PIPELINE_WARPS[game]:
        _debug_open(session, "warp")
        session.wait(0.4)
        _debug_warp(session, area, place, False)
        session.expect(f"debug: warp to {place}", 5)
        session.expect("options: closed", 5)
        session.wait(12)
        session.key("stick", "up", 2.0)
    core = session.out / "user" / "Azahar"
    title = GameSet.named(config.REPO, game).title_id.upper()
    end = time.monotonic() + PIPELINES_STORED_SECONDS
    while not (stored := [path for path in (core / "shaders" / "vulkan" / "pipeline").glob(f"{title}-*.bin")
                          if path.stat().st_size > 1024]):
        if time.monotonic() > end:
            raise AssertionError("the driver's pipeline cache was not stored while the game ran")
        session.wait(1)
    log = (core / "log" / "z3d_core.log").read_text(errors="replace").splitlines()
    waits = [line for line in log if "waited" in line and "pipeline" in line]
    (session.out / "waits.txt").write_text("\n".join([f"{stored[0].stat().st_size} bytes stored", *waits]) + "\n")


# The Market's shooting gallery as a child: its door, a place at the owner's counter, the shots of a round
# that are fired, and the seconds a round then goes on.
OOT3D_GALLERY = 0x16D
GALLERY_COUNTER = "100,0,255"
GALLERY_SHOTS = 14
GALLERY_REST = 40
GALLERY_RUPEES = 200


def _gallery_file(cfg: Config, user: Path, out: Path, over: bool = True) -> None:
    """The slots file, and as the Debug menu's state the gallery's question after a round: the owner paid, shots fired
    at nothing, the round over, two messages read; without `over`, the round as it begins."""
    _oot3d_slots_file(cfg, user, out, aimed_on_y=True)
    d = symbols.load(cfg.repo, "oot3d")
    rupees = symbols.global_(d, "gSaveContext") + symbols.offset(d, "SaveContext.rupees")
    script = [*OOT3D_BOOT, f"poke:{rupees:#x},{GALLERY_RUPEES.to_bytes(2, 'little').hex()}", f"warp:{OOT3D_GALLERY:#x}", "wait:4",
              f"teleport:{GALLERY_COUNTER}", "wait:0.5", "stick:32000,0,0.5", "wait:0.5", "a", "wait:1.5",
              *["a", "wait:1"] * 4, "wait:3", *([*["hold:b,0.15", "wait:0.6"] * GALLERY_SHOTS, f"wait:{GALLERY_REST}",
              "shot:gallery-round-over", "a", "wait:1.5", "a", "wait:1.5", "shot:gallery-question"] if over else []), "savestate:gallery"]
    _harness_file(cfg, "oot3d", script, out)
    made = cfg.repo / "scratch" / "harness" / "states" / f"input-test-{out.name}" / "gallery.state"
    game = GameSet.named(cfg.repo, "oot3d")
    kept = user / "states" / f"{cfg.rom(game.title_id).stem}.state"
    kept.parent.mkdir(parents=True, exist_ok=True)
    shutil.copyfile(made, kept)
    # The set it was made with is the one the test plays (app/src/debug_tools.cpp).
    manifest = json.loads((user / app.options_manifest(game)).read_text())
    kept.with_name(kept.name + ".json").write_text(json.dumps({"inputs": manifest["inputs"], "saved": "test"}))


def _gallery(session: Session, pad: Gamepad) -> None:
    """OoT3D: the shooting gallery's question after a round is asked in the first-person view, and the movement keys, then the
    pad's left stick, take it to Nope: Link leaves, and the mouse is the camera's again (0121)."""
    _oot3d_file_1(session)

    def leave(name: str, down: Callable[[], None], confirm: Callable[[], None]) -> None:
        _debug_open(session, "load_state")
        session.key("menu", "a")
        session.expect("debug: state loaded", 30)
        session.expect("mouse aim:", 10)
        session.wait(1.5)
        session.shot(f"{name}-asked")
        down()
        session.wait(0.5)
        session.shot(f"{name}-nope")
        confirm()
        session.wait(1.5)
        session.shot(f"{name}-answered")
        confirm()
        session.expect("mouse camera:", 10)
        session.wait(1)
        session.shot(f"{name}-left")

    leave("keys", lambda: session.key("stick", "down", 0.3), lambda: session.key("play", "action"))
    pad.attach()
    leave("pad", lambda: pad.stick(0, 32767, 0.3), lambda: pad.button("a"))


# File select by touch: File 1 in the list, then its Start.
TOUCH_FILE_1 = (200, 71)
TOUCH_START = {"oot3d": (198, 132), "mm3d": (131, 222)}
# The menus' Back, in their bottom left corner.
TOUCH_BACK = (28, 220)
# Its picture's corners, a few pixels in: a finger there presses it as one in its middle does.
TOUCH_BACK_EDGES = ((3, 208), (52, 208), (3, 237), (52, 237))
# What a finger finds in play whatever Link holds.
TOUCH_PLAY = {"sword", "action", "shield", "target", "item_screen", "map", "first_person", "options"}
# The free side of the screen a drag turns the view on, and where the stick's thumb lands.
TOUCH_FREE = (0.62, 0.35)
TOUCH_THUMB = (0.2, 0.72)
# The bow and the bombs on MM3D's item screen.
TOUCH_ITEMS_MM3D = ((127, 52), (271, 52))
TOUCH_ITEMS_OOT3D = ((125, 27),)
# A menu's opening, whose images load the first time, and an item's flight to its slot.
TOUCH_MENU_OPENS = 4
TOUCH_ITEM_LANDS = 1.5
# How little two pictures half a second apart differ once the camera has settled, and how often to look.
TOUCH_SETTLED = 5
TOUCH_SETTLE_LOOKS = 10


def _touch_files(session: Session, fingers: Fingers) -> Path:
    """From the boot to file select by touch: the title's Start button. Returns the list's picture."""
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
    return session.shot("files")


def _touch_file_1(session: Session, fingers: Fingers, game: str) -> None:
    """From the boot to File 1 in play by touch: File 1 and its Start where the game draws them."""
    _touch_files(session, fingers)
    _touch_start(session, fingers, game)


def _touch_start(session: Session, fingers: Fingers, game: str) -> None:
    """From file select's list to File 1 in play."""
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


def _touch_play(session: Session, pad: Gamepad, fingers: Fingers, way: float,
                standing: set[str] = TOUCH_PLAY) -> None:
    """Play's moves by finger: the stick, the camera, the sword, a target held under it, the
    shield, a roll on the action, the first person, and the pad taking over and giving back. `way` is
    where the stick leans, as a share of the window's height: -0.12 ahead, 0.12 back, to a free floor;
    `standing` is what there is to press before."""
    _touch_only(fingers, standing)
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


def _touch_menus(session: Session, fingers: Fingers, items: tuple[tuple[int, int], ...],
                 back: Callable[[float, float], None]) -> None:
    """The item screen opened, an item tapped and put on a slot for each of `items`, Back; the
    first is used in play; the map and the options opened and closed. `back` taps at Back's place,
    which is in the window's corner where the game fills it and in the picture's where it does not."""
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
    back(*TOUCH_BACK)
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
    back(*TOUCH_BACK)
    fingers.place("sword", 10)
    session.wait(1)
    fingers.press("options")
    session.expect("options: open for", 10)
    session.wait(1)
    session.shot("options")


def _touch(session: Session, pad: Gamepad) -> None:
    """OoT3D by touch, from the title to play and back out of its menus; before play, File 1's page
    left by BACK from every corner of its picture (back-N, each the list again)."""
    fingers = Fingers(session)
    files = _touch_files(session, fingers)
    for shot, place in enumerate(TOUCH_BACK_EDGES):
        fingers.tap_top(*TOUCH_FILE_1)
        session.wait(3)
        page = _picture_change(files, session.shot(f"page-{shot}"))
        fingers.tap_corner(*place)
        session.wait(3)
        back = _picture_change(files, session.shot(f"back-{shot}"))
        # The sky moves behind both.
        if back * 2 > page:
            raise RuntimeError(f"BACK pressed at {place} did not leave File 1's page: {back:.2f} from the list, "
                               f"{page:.2f} the page")
    _touch_start(session, fingers, "oot3d")
    _touch_play(session, pad, fingers, -0.12)
    _touch_menus(session, fingers, TOUCH_ITEMS_OOT3D, fingers.tap_corner)


def _touch_mm3d(session: Session, pad: Gamepad) -> None:
    """MM3D by touch, as _touch."""
    fingers = Fingers(session)
    _touch_file_1(session, fingers, "mm3d")
    # Tatl hovers over the statue File 1 stands before, where the action would do nothing.
    _touch_play(session, pad, fingers, 0.12, TOUCH_PLAY - {"action"})
    _touch_menus(session, fingers, TOUCH_ITEMS_MM3D, fingers.tap_top)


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
    asked = False
    for _ in range(12):
        answer = fingers.buttons().get("answer1")
        if answer and not asked:
            # "No", on its own row.
            asked = True
            session.shot("question")
            # A key brings the answers back into the box.
            session.key("stick", "up", 0.1)
            session.wait(0.5)
            session.shot("question-keys")
            fingers.tap(*answer)
        else:
            fingers.tap(0.7, 0.3)
        try:
            session.expect("the screen is for play", 1.5)
        except RuntimeError:
            continue
        session.wait(1)
        session.shot("text-over")
        if not asked:
            raise RuntimeError("the statue's question had no answers to tap")
        return
    raise RuntimeError("taps did not end the statue's text")


# The ocarina's slot in both games' slots files.
TOUCH_OCARINA = "slot5"
# The app's ocarina screen (app/src/ocarina_screen.hpp), by the names its zones are logged with: the notes low to high,
# what puts the ocarina away, the song list's button, its Back and its songs.
OCARINA_NOTES = {"oot3d": ("l", "r", "y", "x", "b"), "mm3d": ("l", "r", "y", "x", "a")}
OCARINA_AWAY = {"oot3d": "a", "mm3d": "b"}
OCARINA_SONGS, OCARINA_BACK = "ocarina0", "ocarina1"
OCARINA_ROW = 16
# What the app logs as the ocarina comes out.
IN_OCARINA = "the screen is for the ocarina"
# The notes, twice over, of Zelda's Lullaby and of Epona's Song, which a town takes without a cutscene.
TOUCH_SONG = {"oot3d": (3, 4, 2), "mm3d": (3, 2, 1)}
# The row in the list of a song a town takes without a cutscene, all of the slots files' learned: the Sun's Song and
# Epona's Song.
OCARINA_LIST_SONG = {"oot3d": 3, "mm3d": 2}
# The Song of Soaring's row, and two statues of its map on the top screen.
SOARING_ROW = 3
SOARING_TAPS = {"ikana-canyon": (294, 104), "southern-swamp": (191, 148)}


def _touch_ocarina(session: Session, pad: Gamepad, game: str) -> None:
    """The ocarina taken out by its slot and played by taps on its notes; its song list opened and
    left, the ocarina put away, and out again a song played by its notes."""
    fingers = Fingers(session)
    _touch_file_1(session, fingers, game)
    if game == "mm3d":
        _touch_statue_mm3d(session, fingers)
        # Away from the statue, which the ocarina would wake.
        fingers.drag(TOUCH_THUMB, (TOUCH_THUMB[0], TOUCH_THUMB[1] + 0.14), 0.8)
        session.wait(1)
    fingers.press(TOUCH_OCARINA)
    session.expect(IN_OCARINA, 10)
    session.wait(1)
    session.shot("ocarina")
    for shot, note in enumerate(OCARINA_NOTES[game]):
        fingers.press(note)
        session.wait(0.3)
        session.shot(f"note-{shot}")
    # A tune of no song is over by now.
    session.wait(4)
    fingers.press(OCARINA_SONGS)
    fingers.place(OCARINA_BACK)
    session.wait(0.5)
    session.shot("song-list")
    fingers.press(OCARINA_BACK)
    fingers.place(OCARINA_SONGS)
    session.wait(0.5)
    session.shot("song-list-left")
    fingers.press(OCARINA_AWAY[game])
    session.settles("the screen is for", "play", 10)
    session.wait(1)
    session.shot("put-away")
    fingers.press(TOUCH_OCARINA)
    session.expect(IN_OCARINA, 10)
    session.wait(1)
    for note in TOUCH_SONG[game] * 2:
        fingers.press(OCARINA_NOTES[game][note])
        session.wait(0.35)
    session.shot("song-notes")
    session.wait(2.5)
    session.shot("song-played")


# The owl statues woken: gCommonData's halfword at 0x14C, bit n for statue n; all ten.
MM3D_STATUES_AT, MM3D_STATUES = 0x14C, 0x3FF


def _mm3d_statues_file(cfg: Config, user: Path, out: Path) -> None:
    """File 1 with every song and every owl statue woken."""
    _mm3d_slots_file(cfg, user, out, statues=True)


def _touch_soaring_mm3d(session: Session, pad: Gamepad) -> None:
    """The Song of Soaring by touch: a tap on a statue of the map chooses it, a second one asks, No goes back to the
    map, and Yes soars."""
    fingers = Fingers(session)
    _touch_file_1(session, fingers, "mm3d")
    # Away from the statue, which the ocarina would wake.
    fingers.drag(TOUCH_THUMB, (TOUCH_THUMB[0], TOUCH_THUMB[1] + 0.14), 0.8)
    session.wait(1)
    fingers.press(TOUCH_OCARINA)
    session.expect(IN_OCARINA, 10)
    session.wait(1)
    fingers.press(OCARINA_SONGS)
    fingers.place(OCARINA_BACK)
    session.wait(0.5)
    session.shot("song-list")
    fingers.press(f"ocarina{OCARINA_ROW + SOARING_ROW}")
    session.wait(12)
    session.shot("map")
    for name, place in SOARING_TAPS.items():
        fingers.tap_top(*place)
        session.wait(1)
        session.shot(name)
        if "answer0" in fingers.buttons():
            raise RuntimeError(f"the first tap on {name} asked already")
    last = list(SOARING_TAPS.values())[-1]
    session.wait(0.5)
    fingers.tap_top(*last)
    fingers.place("answer0")
    session.wait(0.5)
    session.shot("asked")
    fingers.press("answer1")
    session.wait(1.5)
    session.shot("no")
    if "answer0" in fingers.buttons():
        raise RuntimeError("No left the question up")
    fingers.tap_top(*last)
    fingers.press("answer0")
    fingers.place("sword", 40)
    session.wait(3)
    session.shot("soared")


def _ocarina_mouse(session: Session, pad: Gamepad, game: str, first: Callable[[Session], None]) -> None:
    """The ocarina taken out by its key and used by the mouse alone: a click puts it away, and a song clicked note by
    note is played."""
    zones = Fingers(session)
    first(session)
    session.key("play", "ocarina")
    session.expect(IN_OCARINA, 10)
    session.wait(1)
    session.shot("ocarina")
    session.click(*zones.place(OCARINA_AWAY[game]))
    session.settles("the screen is for", "play", 10)
    session.wait(1)
    session.shot("away")
    session.key("play", "ocarina")
    session.expect(IN_OCARINA, 10)
    session.wait(1)
    for shot, note in enumerate(TOUCH_SONG[game] * 2):
        session.click(*zones.place(OCARINA_NOTES[game][note]))
        session.wait(0.2)
        session.shot(f"note-{shot}")
    session.wait(2.5)
    session.shot("song-played")


# The ocarina's notes on the keyboard, low to high.
OCARINA_KEYS = ("l", "r", "y", "x", "a")


def _ocarina_keys(session: Session, pad: Gamepad, game: str, first: Callable[[Session], None]) -> None:
    """The ocarina by the keyboard: its five notes, and the key that puts it away."""
    first(session)
    session.key("play", "ocarina")
    session.expect(IN_OCARINA, 10)
    session.wait(1)
    for note in OCARINA_KEYS:
        session.key("note", note, 0.3)
        session.wait(0.3)
    session.shot("five-notes")
    session.wait(4)
    session.shot("still-out")
    session.key("note", "away")
    session.settles("the screen is for", "play", 10)
    session.wait(1)
    session.shot("away")


def _ocarina_list(session: Session, pad: Gamepad, game: str, first: Callable[[Session], None]) -> None:
    """A song played straight from the ocarina's song list: by a click on it and by the action's key; the list left by
    the key that goes back with the ocarina still out."""
    zones = Fingers(session)
    first(session)
    row = OCARINA_LIST_SONG[game]

    def opened(shot: str) -> None:
        session.key("play", "ocarina")
        session.expect(IN_OCARINA, 10)
        session.wait(1)
        session.key("name", "zr")
        zones.place(OCARINA_BACK)
        session.wait(0.5)
        session.shot(shot)

    def played(shot: str) -> None:
        session.expect("[ocarina] playing", 5)
        session.wait(2.5)
        session.shot(f"{shot}-turned")
        session.wait(4)
        session.shot(f"{shot}-played")
        # A song that was played puts the ocarina away by itself.
        session.settles("the screen is for", "play", 20)

    opened("list")
    session.click(*zones.place(f"ocarina{OCARINA_ROW + row}"))
    played("clicked")
    # It opens on the song last played.
    opened("list-keys")
    session.key("stick", "down")
    session.wait(0.5)
    session.key("stick", "up")
    session.wait(0.5)
    session.shot("stepped")
    session.key("play", "action")
    played("key")
    opened("list-left")
    session.key("name", "b")
    zones.place(OCARINA_SONGS)
    session.wait(1)
    session.shot("list-gone")
    session.key("note", "away")
    session.settles("the screen is for", "play", 10)
    session.wait(1)
    session.shot("away")


# How often Skip is tapped, for how long at most, and how long play is then looked at.
SKIP_EVERY = 0.03
SKIP_LOOKS_EVERY = 1.0
SKIP_SPAM_SECONDS = 40
SKIP_SETTLES = 3


def _touch_skip(session: Session, pad: Gamepad, game: str) -> None:
    """The Debug menu's warp to a place with an arrival cutscene, and Skip tapped over and over from
    its first frame until well into play: play goes on, and no save screen opens."""
    fingers = Fingers(session)
    _touch_file_1(session, fingers, game)
    area, place = SKIP_WARPS[game]
    _debug_open(session, "warp")
    session.wait(0.4)
    _debug_warp(session, area, place, True)
    session.expect("options: closed", 5)
    skip = None
    deadline = time.monotonic() + SKIP_SPAM_SECONDS
    while time.monotonic() < deadline:
        up = fingers.buttons()
        if "start" in up:
            if skip is None:
                session.shot("skip-up")
            skip = up["start"]
        elif skip is not None and "sword" in up:
            break
        # The app shows the buttons outside play for a while after a touch.
        fingers.tap(*(skip or (0.5, 0.3)), 0.05)
        time.sleep(SKIP_EVERY if skip else SKIP_LOOKS_EVERY)
    if skip is None:
        raise RuntimeError(f"no Skip came up on the way to {place}")
    session.shot("skipped")
    session.wait(SKIP_SETTLES)
    session.shot("play")
    if "sword" not in fingers.buttons():
        raise RuntimeError(f"play did not go on after Skip; up are {sorted(fingers.buttons())}")


# A transformation mask's scene takes 6.6 s to put one on and 4 to take it off: a skip is over in this.
MASK_SKIPPED = 1.5


def _touch_mask_mm3d(session: Session, pad: Gamepad) -> None:
    """The Deku Mask on the first slot, put on and taken off with its scene: a tap in the middle of the screen,
    as soon as the scene is on, ends it."""
    fingers = Fingers(session)
    _touch_file_1(session, fingers, "mm3d")
    for shot in ("on", "off"):
        session.wait(1)
        fingers.press("slot0")
        session.expect("the screen is for the skip", 2)
        session.shot(f"scene-{shot}")
        fingers.tap(0.5, 0.45)
        session.expect("the screen is for play", MASK_SKIPPED)
        session.wait(0.5)
        session.shot(f"mask-{shot}")


# Keys of the stone keyboard's first page and its OK, by their middles on its 320x240 screen
# (app/src/name_keyboard.cpp).
STONE_KEYS = {"m": (212, 156), "i": (212, 104), "r": (108, 104), "a": (43, 130), "OK": (268, 220)}


def _touch_name_key(fingers: Fingers, session: Session, key: str) -> None:
    """The stone keyboard stands in the middle of the window, as large as its panel's width and its height let it."""
    _, width, height = session.window()
    scale = min(width / 326, height / 240)
    x, y = STONE_KEYS[key]
    fingers.tap(0.5 + (x - 160) * scale / width, 0.5 + (y - 120) * scale / height)
    session.wait(0.2)


def _touch_name_mm3d(session: Session, pad: Gamepad) -> None:
    """A new MM3D file by touch: its name on the stone keyboard, then its opening, skipped
    and tapped through to play."""
    fingers = Fingers(session)
    _touch_files(session, fingers)
    fingers.tap_top(*TOUCH_FILE_1)
    session.expect("keyboard: open", 15)
    session.wait(1)
    session.shot("keyboard")
    for key in "mira":
        _touch_name_key(fingers, session, key)
    session.shot("typed")
    _touch_name_key(fingers, session, "OK")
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


# Play in the hint line, a share of the window, when touch leaves it Play and Options.
PICKER_PLAY = (0.35, 0.92)


def _touch_picker(session: Session, pad: Gamepad, twice: bool = False) -> None:
    """The title picker by touch: a tap on the other game moves to it, another on it later does no
    more, and Play in the hint line plays it, or two taps in a row (`twice`)."""
    fingers = Fingers(session)
    session.expect("picker: on Ocarina")
    session.wait(PICKER_LOADED)
    fingers.tap(0.8, 0.5)
    session.expect("picker: on Majora", 5)
    session.wait(1.5)
    session.shot("mm3d-selected")
    fingers.tap(0.7, 0.5)
    session.quiet("picker: picked", 2)
    if twice:
        fingers.tap(0.7, 0.5)
        fingers.tap(0.7, 0.5)
    else:
        fingers.tap(*PICKER_PLAY)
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


DIRECT = {"button-icons": lambda session, pad: _button_icons(session, pad, _oot3d_file_1, True),
          "button-icons-mm3d": lambda session, pad: _button_icons(session, pad, _mm3d_file_1, False),
          "touch-ocarina": lambda session, pad: _touch_ocarina(session, pad, "oot3d"),
          "touch-ocarina-mm3d": lambda session, pad: _touch_ocarina(session, pad, "mm3d"),
          "touch-soaring-mm3d": _touch_soaring_mm3d,
          "touch-tabs": lambda session, pad: _touch_tabs(session, pad, "oot3d"),
          "touch-tabs-mm3d": lambda session, pad: _touch_tabs(session, pad, "mm3d"),
          "touch-skip": lambda session, pad: _touch_skip(session, pad, "oot3d"),
          "touch-skip-mm3d": lambda session, pad: _touch_skip(session, pad, "mm3d"),
          "touch-mask-mm3d": _touch_mask_mm3d,
          "ocarina-slot": lambda session, pad: _ocarina_slot(session, pad, _oot3d_file_1, 3, 12),
          "ocarina-slot-mm3d": lambda session, pad: _ocarina_slot(session, pad, _mm3d_file_1, 3, 13),
          "touch-name-mm3d": _touch_name_mm3d, "touch": _touch, "touch-mm3d": _touch_mm3d,
          "touch-phone": _touch, "touch-phone-mm3d": _touch_mm3d,
          "display-gone": _display_gone, "display-gone-mm3d": _display_gone, "display-gone-wayland": _display_gone,
          "hum": lambda session, pad: _hum(session, pad, _oot3d_file_1),
          "hum-mm3d": lambda session, pad: _hum(session, pad, _mm3d_file_1), "ocarina-mouse": lambda session, pad: _ocarina_mouse(session, pad, "oot3d", _oot3d_file_1), "ocarina-keys": lambda session, pad: _ocarina_keys(session, pad, "oot3d", _oot3d_file_1),
          "ocarina-keys-mm3d": lambda session, pad: _ocarina_keys(session, pad, "mm3d", _mm3d_file_1),
          "ocarina-list": lambda session, pad: _ocarina_list(session, pad, "oot3d", _oot3d_file_1),
          "ocarina-list-mm3d": lambda session, pad: _ocarina_list(session, pad, "mm3d", _mm3d_file_1),
          "ocarina-mouse-mm3d": lambda session, pad: _ocarina_mouse(session, pad, "mm3d", _mm3d_file_1), "options-mm3d": _options_mm3d, "name-mm3d": _name_mm3d, "name-oot3d": _name_oot3d, "oot3d": _oot3d, "mm3d": _mm3d, "verbs-mm3d": _verbs_mm3d, "map-first-mm3d": _map_first_mm3d, "gaps": _gaps, "notebook-mm3d": _notebook_mm3d,
          "notebook-close-mm3d": lambda session, pad: _notebook_close(session, pad, False),
          "notebook-close-room-mm3d": lambda session, pad: _notebook_close(session, pad, True), "map-zoom-mm3d": _map_zoom_mm3d, "masks-mm3d": _masks_mm3d, "autosave-mm3d": _mm3d_reload, "camera": _camera, "camera-mm3d": _camera_mm3d, "hotswap": _hotswap, "slots": _slots, "slots-small": _slots,
          "slots-mm3d": _slots_mm3d, "slots-mm3d-small": _slots_mm3d, "aim": _aim, "view-hold": _view_hold, "shield-key": _shield_key, "aim-mm3d": _aim_mm3d,
          "aim-fast": _aim_fast, "camera-fast": _camera_fast, "camera-mq": _camera, "fire": _fire, "fire-target": lambda session, pad: _fire_ready(session, _oot3d_file_1),
          "fire-gallery": _fire_gallery,
          "aim-boomerang": lambda session, pad: _aim_boomerang(session),
          "slow-screen": lambda session, pad: _slow_screen(session), "slow-screen-limit": lambda session, pad: _slow_screen(session),
          "fire-target-mm3d": lambda session, pad: _fire_ready(session, _mm3d_file_1),
          "aim-right": lambda session, pad: _aim_right(session, _oot3d_file_1, 0.15),
          "aim-right-mm3d": lambda session, pad: _aim_right(session, _mm3d_file_1, 1.0),
          "fire-hookshot-mm3d": lambda session, pad: _fire_ready(session, _mm3d_file_1),
          "fire-mm3d": _fire_mm3d, "bubble-mm3d": _bubble_mm3d, "fins-mm3d": _bubble_mm3d, "interp": lambda session, pad: _interp(session, "on", _oot3d_file_1),
          "interp-off": lambda session, pad: _interp(session, "off", _oot3d_file_1),
          "interp-mm3d": lambda session, pad: _interp(session, "on", _mm3d_file_1),
          "interp-textures": lambda session, pad: _interp_textures(session, _oot3d_file_1, 4),
          "interp-textures-mm3d": lambda session, pad: _interp_textures(session, _mm3d_file_1, 6),
          "interp-turn": lambda session, pad: _interp_turn(session, _oot3d_file_1),
          "aim-smooth": lambda session, pad: _aim_smooth(session, _oot3d_file_1),
          "aim-turns": lambda session, pad: _aim_turns_fast(session, _oot3d_file_1),
          "aim-turns-mm3d": lambda session, pad: _aim_turns_fast(session, _mm3d_file_1),
          "aim-gyro": lambda session, pad: _aim_gyro(session, pad, _oot3d_file_1),
          "aim-gyro-mm3d": lambda session, pad: _aim_gyro(session, pad, _mm3d_file_1),
          "aim-stick": lambda session, pad: _aim_stick(session, pad, "oot3d", _oot3d_file_1),
          "aim-stick-mm3d": lambda session, pad: _aim_stick(session, pad, "mm3d", _mm3d_file_1),
          "aim-inverted": lambda session, pad: _aim_inverted(session, pad, "oot3d", _oot3d_file_1),
          "aim-inverted-mm3d": lambda session, pad: _aim_inverted(session, pad, "mm3d", _mm3d_file_1),
          "fast-forward": _fast_forward, "fast-forward-phone": _fast_forward,
          "report": _report,
          "settings": _settings,
          "achievements-mm3d": _achievements_mm3d,
          "file-fade": _file_fade, "gallery": _gallery,
          "pause-wide": _pause_wide,
          "menus-keys": _menus_keys,
          "whole-inventory": _whole_inventory, "whole-inventory-room": _whole_inventory_room,
          "menus-mm3d": _menus_mm3d,
          "menus-old-mm3d": _old_menus_mm3d,
          "files-mm3d": _files_mm3d,
          "interp-turn-mm3d": lambda session, pad: _interp_turn(session, _mm3d_file_1),
          "boot-options": lambda session, pad: _boot_options(session, "oot3d", _oot3d_file_1),
          "boot-options-mm3d": lambda session, pad: _boot_options(session, "mm3d", _mm3d_file_1),
          "debug": lambda session, pad: _debug(session, pad, "oot3d", _oot3d_file_1),
          "debug-mm3d": lambda session, pad: _debug(session, pad, "mm3d", _mm3d_file_1),
          "state-loads": lambda session, pad: _state_loads(session, _oot3d_file_1),
          "state-loads-mm3d": lambda session, pad: _state_loads(session, _mm3d_file_1),
          "state-loads-wayland": lambda session, pad: _state_loads(session, _oot3d_file_1),
          "pipelines-stored": lambda session, pad: _pipelines_stored(session, "oot3d", _oot3d_file_1),
          "pipelines-stored-mm3d": lambda session, pad: _pipelines_stored(session, "mm3d", _mm3d_file_1),
          "interp-scenes": lambda session, pad: _interp_scenes(session, pad, _oot3d_file_1, "oot3d-kokiri.json"),
          "interp-scenes-mm3d": lambda session, pad: _interp_scenes(session, pad, _mm3d_file_1,
                                                                    "mm3d-clock-town.json")}
# The game a direct scenario launches, when it is not the scenario's name.
DIRECT_GAME = {"touch-soaring-mm3d": "mm3d", "touch-ocarina": "oot3d", "touch-ocarina-mm3d": "mm3d", "touch-tabs": "oot3d", "touch-tabs-mm3d": "mm3d",
               "touch-skip": "oot3d", "touch-skip-mm3d": "mm3d", "touch-mask-mm3d": "mm3d", "ocarina-slot": "oot3d", "ocarina-slot-mm3d": "mm3d", "touch-name-mm3d": "mm3d", "touch": "oot3d", "touch-mm3d": "mm3d", "touch-phone": "oot3d", "touch-phone-mm3d": "mm3d",
               "achievements-mm3d": "mm3d", "button-icons": "oot3d", "button-icons-mm3d": "mm3d", "display-gone": "oot3d", "display-gone-mm3d": "mm3d", "display-gone-wayland": "oot3d", "hum": "oot3d", "hum-mm3d": "mm3d", "ocarina-mouse": "oot3d", "ocarina-keys": "oot3d", "ocarina-keys-mm3d": "mm3d", "ocarina-list": "oot3d", "ocarina-list-mm3d": "mm3d",
               "ocarina-mouse-mm3d": "mm3d", "options-mm3d": "mm3d", "name-mm3d": "mm3d", "name-oot3d": "oot3d", "hotswap": "mm3d", "slots": "oot3d", "slots-small": "oot3d", "slots-mm3d": "mm3d", "slots-mm3d-small": "mm3d",
               "aim": "oot3d", "view-hold": "oot3d", "shield-key": "oot3d", "aim-mm3d": "mm3d", "verbs-mm3d": "mm3d", "map-first-mm3d": "mm3d", "gaps": "oot3d", "notebook-mm3d": "mm3d", "notebook-close-mm3d": "mm3d", "notebook-close-room-mm3d": "mm3d", "map-zoom-mm3d": "mm3d", "masks-mm3d": "mm3d",
               "autosave-mm3d": "mm3d", "camera": "oot3d", "slow-screen": "oot3d", "slow-screen-limit": "oot3d", "camera-mm3d": "mm3d", "aim-fast": "oot3d",
               "camera-fast": "oot3d", "camera-mq": "oot3d", "fire": "oot3d", "fire-mm3d": "mm3d",
               "aim-right": "oot3d", "aim-right-mm3d": "mm3d", "fire-target": "oot3d", "aim-boomerang": "oot3d", "fire-gallery": "oot3d", "fire-target-mm3d": "mm3d", "fire-hookshot-mm3d": "mm3d", "bubble-mm3d": "mm3d", "fins-mm3d": "mm3d",
               "interp": "oot3d", "interp-off": "oot3d", "interp-mm3d": "mm3d", "interp-textures": "oot3d",
               "interp-textures-mm3d": "mm3d", "interp-turn": "oot3d", "interp-turn-mm3d": "mm3d", "aim-smooth": "oot3d", "aim-turns": "oot3d",
               "aim-turns-mm3d": "mm3d", "aim-gyro": "oot3d", "aim-gyro-mm3d": "mm3d", "aim-stick": "oot3d", "aim-stick-mm3d": "mm3d", "aim-inverted": "oot3d", "aim-inverted-mm3d": "mm3d", "fast-forward": "oot3d", "fast-forward-phone": "oot3d", "report": "oot3d", "settings": "oot3d", "file-fade": "oot3d", "gallery": "oot3d", "pause-wide": "oot3d", "files-mm3d": "mm3d",
               "whole-inventory": "oot3d", "whole-inventory-room": "oot3d", "menus-keys": "oot3d", "menus-mm3d": "mm3d", "menus-old-mm3d": "mm3d", "interp-scenes": "oot3d", "interp-scenes-mm3d": "mm3d", "debug": "oot3d", "debug-mm3d": "mm3d", "boot-options": "oot3d", "boot-options-mm3d": "mm3d", "state-loads": "oot3d", "state-loads-wayland": "oot3d", "state-loads-mm3d": "mm3d",
               "pipelines-stored": "oot3d", "pipelines-stored-mm3d": "mm3d"}
# The direct scenarios that record every present into presents/ (app --record).
# Scenarios that judge states by log lines and shots alone, not by how far the game ran in a time:
# the app runs them as fast as it can.
UNPACED = ("achievements", "achievements-mm3d", "report", "settings", "options", "options-oot3d", "options-kept", "language", "menu-pad", "picker", "setup", "setup-archive", "setup-plain",
           "setup-wrong-dump", "first-run", "title-setup", "title-setup-tall", "hotswap",
           "oot3d", "mm3d", "pause-wide", "menus-keys", "whole-inventory", "whole-inventory-room", "menus-mm3d", "menus-old-mm3d",
           "notebook-mm3d", "notebook-close-mm3d", "notebook-close-room-mm3d")
RECORDED = ("interp-textures", "interp-textures-mm3d", "interp-turn", "interp-turn-mm3d", "aim-smooth", "aim-turns",
            "aim-turns-mm3d", "aim-gyro", "aim-gyro-mm3d", "aim-stick", "aim-stick-mm3d", "aim-inverted", "aim-inverted-mm3d", "interp-scenes",
            "interp-scenes-mm3d")
# The scenarios whose window is on Wayland.
WAYLAND = ("display-gone-wayland", "state-loads-wayland")
# The window of a scenario that is not WIDTH by HEIGHT.
SIZES = {"title-setup-tall": (720, 1280), "touch-phone": PHONE, "fast-forward-phone": PHONE, "touch-phone-mm3d": PHONE, "slots-small": SMALL, "slots-mm3d-small": SMALL}
# The options a direct scenario runs with, over the player's (`--option`): the games' own pause screens.
OPTIONS = {**{name: ("menu_layout=0",) for name in ("touch", "touch-mm3d", "touch-phone", "touch-phone-mm3d", "touch-ocarina", "touch-ocarina-mm3d")},
           "touch-mask-mm3d": ("quick_masks=0",), "pause-wide": ("menu_layout=0",), "menus-old-mm3d": ("menu_layout=0",),
           "notebook-close-room-mm3d": ("menu_room=1",), "whole-inventory-room": ("menu_room=1",),
           "aim-inverted": ("first_person_invert=3",), "aim-inverted-mm3d": ("first_person_invert=3",),
           "hum": ("ocarina_microphone=1",), "hum-mm3d": ("ocarina_microphone=1",)}


# A grown Link's whole inventory: every slot the item grid gives a place, both trades included. With the
# boots, which the game adds from the equipment, they are two more than the grid's own twenty cells.
OOT3D_WHOLE = {"STICK": "STICK", "NUT": "NUT", "BOMB": "BOMB", "BOW": "BOW", "DINS_FIRE": "DINS_FIRE",
               "SLINGSHOT": "SLINGSHOT", "OCARINA": "OCARINA_TIME", "BOMBCHU": "BOMBCHU",
               "HOOKSHOT": "LONGSHOT", "FARORES_WIND": "FARORES_WIND", "BOOMERANG": "BOOMERANG",
               "LENS": "LENS", "BEAN": "BEAN", "HAMMER": "HAMMER", "NAYRUS_LOVE": "NAYRUS_LOVE",
               "BOTTLE_1": "BOTTLE", "BOTTLE_2": "POTION_RED", "BOTTLE_3": "FAIRY", "BOTTLE_4": "BUG",
               "TRADE_ADULT": "CLAIM_CHECK", "TRADE_CHILD": "MASK_TRUTH"}
# Every sword, shield, tunic and pair of boots owned; the Master Sword, Hylian Shield, Kokiri Tunic and
# Boots worn.
OOT3D_WHOLE_OWNED = 0x7777
OOT3D_WHOLE_WORN = 0x1122
# The middle of the Items tab's first cell, and from one cell to the next; Gear's first is there too.
WHOLE_GRID = (25.0, 49.0)
WHOLE_GRID_PITCH = (30.0, 30.0)
# The Temple of Time, where a grown Link may stand.
OOT3D_TEMPLE_OF_TIME = 0x53


def _oot3d_whole_file(cfg: Config, user: Path, out: Path, child: bool = False) -> None:
    """File 1 of a grown Link who owns every item, Biggoron's Sword among them (issue 0206). With `child`
    of a young one, whose boots the game takes off the buttons' nodes, two for one place."""
    d = symbols.load(cfg.repo, "oot3d")
    save = symbols.global_(d, "gSaveContext")
    inventory = save + symbols.offset(d, "SaveContext.inventory")
    items = inventory + symbols.offset(d, "Inventory.items")
    equips = save + symbols.offset(d, "SaveContext.adultEquips")
    age = symbols.offset(d, "PlayState.linkAgeOnLoad")

    def poke(address: int, value: int, size: int = 1) -> str:
        return f"poke:{address:#x},{value.to_bytes(size, 'little').hex()}"

    script = [*OOT3D_BOOT,
              *(poke(items + d.define(f"SLOT_{slot}"), d.define(f"ITEM_{item}")) for slot, item in OOT3D_WHOLE.items()),
              poke(inventory + symbols.offset(d, "Inventory.equipment"), OOT3D_WHOLE_OWNED, 2),
              poke(inventory + symbols.offset(d, "Inventory.upgrades"), OOT3D_BAGS, 4),
              poke(equips + symbols.offset(d, "ItemEquips.buttonItems"), d.define("ITEM_SWORD_MASTER")),
              poke(equips + symbols.offset(d, "ItemEquips.equipment"), OOT3D_WHOLE_WORN, 2),
              poke(save + symbols.offset(d, "SaveContext.bgsFlag"), 1),
              *([] if child else [f"poke:play+{age:#x},00"]),
              "wait:1", "option:autosave,1", f"warp:{OOT3D_TEMPLE_OF_TIME:#x}", "wait:12"]
    copy_file(_harness_file(cfg, "oot3d", script, out), user)


def _oot3d_sword_file(cfg: Config, user: Path, out: Path) -> None:
    """The slots file with a sword to swing and a shield to raise."""
    _oot3d_slots_file(cfg, user, out, aimed_on_y=True)


# What a scenario puts in its user folder before the app starts.
PREPARE = {"gallery": _gallery_file, "button-icons": _oot3d_slots_file, "button-icons-mm3d": _mm3d_slots_file, "touch-skip": _oot3d_slots_file, "touch-skip-mm3d": _mm3d_slots_file,
           "touch-ocarina": _oot3d_slots_file, "touch-ocarina-mm3d": _mm3d_slots_file,
           "touch-soaring-mm3d": _mm3d_statues_file,
           "touch-tabs": _oot3d_slots_file, "touch-tabs-mm3d": _mm3d_slots_file,
           "touch": _oot3d_sword_file, "touch-mm3d": _mm3d_slots_file,
           "touch-phone": _oot3d_sword_file, "touch-phone-mm3d": _mm3d_slots_file,
           "achievements": _achieved,
           "achievements-mm3d": lambda cfg, user, out: (_mm3d_slots_file(cfg, user, out), _achieved(cfg, user, out)),
           "hum": _hummed(_oot3d_slots_file), "hum-mm3d": _hummed(_mm3d_slots_file), "ocarina-mouse": _oot3d_slots_file, "ocarina-keys": _oot3d_slots_file, "ocarina-keys-mm3d": _mm3d_slots_file, "ocarina-list": _oot3d_slots_file, "ocarina-list-mm3d": _mm3d_slots_file,
           "ocarina-mouse-mm3d": _mm3d_slots_file, "slots": _oot3d_slots_file, "menus-keys": _oot3d_slots_file,
           "whole-inventory": _oot3d_whole_file,
           "whole-inventory-room": lambda cfg, user, out: _oot3d_whole_file(cfg, user, out, child=True),
           "menus-mm3d": lambda cfg, user, out: _mm3d_slots_file(cfg, user, out, notebook=True,
                                                                 maps=True),
           "menus-old-mm3d": lambda cfg, user, out: _mm3d_slots_file(cfg, user, out, maps=True),
           "slots-small": _oot3d_slots_file, "slots-mm3d": _mm3d_slots_file,
           "slots-mm3d-small": _mm3d_slots_file, "aim": _oot3d_slots_file, "view-hold": _oot3d_slots_file, "shield-key": lambda cfg, user, out: _oot3d_slots_file(cfg, user, out, aimed_on_y=True), "aim-mm3d": _mm3d_slots_file, "verbs-mm3d": _mm3d_slots_file, "map-first-mm3d": _mm3d_slots_file, "masks-mm3d": _mm3d_slots_file, "gaps": _oot3d_slots_file,
           "notebook-mm3d": lambda cfg, user, out: _mm3d_slots_file(cfg, user, out, notebook=True),
           **{name: lambda cfg, user, out: _mm3d_slots_file(cfg, user, out, notebook=True, notes=True)
              for name in ("notebook-close-mm3d", "notebook-close-room-mm3d")},
           "map-zoom-mm3d": lambda cfg, user, out: _mm3d_slots_file(cfg, user, out, maps=True),
           "autosave-mm3d": _mm3d_autosave_file, "files-mm3d": _mm3d_autosave_file, "camera": _oot3d_slots_file, "camera-mm3d": _mm3d_slots_file,
           "aim-fast": lambda cfg, user, out: (_oot3d_slots_file(cfg, user, out), _fast_option(cfg, user, "oot3d")),
           "camera-fast": lambda cfg, user, out: (_oot3d_slots_file(cfg, user, out), _fast_option(cfg, user, "oot3d")),
           "camera-mq": lambda cfg, user, out: _oot3d_slots_file(cfg, user, out, master_quest=True),
           "fire": lambda cfg, user, out: _oot3d_slots_file(cfg, user, out, aimed_on_y=True),
           "fire-mm3d": lambda cfg, user, out: _mm3d_slots_file(cfg, user, out, aimed_on_y=True),
           "aim-right": lambda cfg, user, out: _oot3d_slots_file(cfg, user, out, aimed_on_y=True),
           "aim-right-mm3d": lambda cfg, user, out: _mm3d_slots_file(cfg, user, out, aimed_on_y=True),
           "fire-target": lambda cfg, user, out: _oot3d_slots_file(cfg, user, out, aimed_on_y=True),
           "aim-boomerang": lambda cfg, user, out: _oot3d_slots_file(cfg, user, out, aimed_on_y=True, aimed="BOOMERANG"),
           "fire-gallery": lambda cfg, user, out: _gallery_file(cfg, user, out, over=False),
           "fire-target-mm3d": lambda cfg, user, out: _mm3d_slots_file(cfg, user, out, aimed_on_y=True),
           "fire-hookshot-mm3d": lambda cfg, user, out: _mm3d_slots_file(cfg, user, out, aimed_on_y=True, aimed="HOOKSHOT"),
           "ocarina-slot": _oot3d_slots_file, "ocarina-slot-mm3d": _mm3d_slots_file,
           "touch-mask-mm3d": lambda cfg, user, out: _mm3d_slots_file(cfg, user, out, aimed_on_y=True, aimed="MASK_DEKU"),
           "bubble-mm3d": lambda cfg, user, out: _mm3d_slots_file(cfg, user, out, form="DEKU"),
           "fins-mm3d": lambda cfg, user, out: _mm3d_slots_file(cfg, user, out, form="ZORA"),
           "interp-off": lambda cfg, user, out: _store_options(cfg, user, "oot3d", {"frame_interpolation": 0}),
           "interp-mm3d": _mm3d_slots_file, "interp-textures-mm3d": _mm3d_slots_file, "interp-turn-mm3d": _mm3d_slots_file,
           "aim-smooth": lambda cfg, user, out: _oot3d_slots_file(cfg, user, out, aimed_on_y=True),
           "aim-turns": lambda cfg, user, out: _oot3d_slots_file(cfg, user, out, aimed_on_y=True),
           "aim-turns-mm3d": lambda cfg, user, out: _mm3d_slots_file(cfg, user, out, aimed_on_y=True),
           "aim-gyro": _oot3d_slots_file, "aim-gyro-mm3d": _mm3d_slots_file,
           "aim-stick": lambda cfg, user, out: _oot3d_slots_file(cfg, user, out, aimed_on_y=True),
           "aim-stick-mm3d": lambda cfg, user, out: _mm3d_slots_file(cfg, user, out, aimed_on_y=True),
           "aim-inverted": lambda cfg, user, out: _oot3d_slots_file(cfg, user, out, aimed_on_y=True),
           "aim-inverted-mm3d": lambda cfg, user, out: _mm3d_slots_file(cfg, user, out, aimed_on_y=True),
           "fast-forward": _oot3d_slots_file, "fast-forward-phone": _oot3d_slots_file,
           "interp-scenes-mm3d": _mm3d_slots_file,
           "boot-options": _oot3d_slots_file, "boot-options-mm3d": _mm3d_slots_file,
           "debug": lambda cfg, user, out: (_oot3d_slots_file(cfg, user, out),
                                            _store_options(cfg, user, "oot3d", {"autosave": 1})),
           "debug-mm3d": lambda cfg, user, out: (_mm3d_slots_file(cfg, user, out),
                                                 _store_options(cfg, user, "mm3d", {"autosave": 1})),
           "state-loads": _oot3d_slots_file, "state-loads-wayland": _oot3d_slots_file, "state-loads-mm3d": _mm3d_slots_file,
           "pipelines-stored": _oot3d_slots_file, "pipelines-stored-mm3d": _mm3d_slots_file,
           "options-kept": _options_kept_files,
           "resume": _oot3d_slots_file, "resume-mm3d": _mm3d_slots_file, "resume-refused": _oot3d_slots_file,
           "setup": _without_set,
           "setup-wrong-dump": _without_set, "setup-archive": _without_set,
           "setup-plain": _without_set}
# Scenarios on the picker as `z3dmods play` starts it, on the test's own user folder.
PICKER = {"resume": lambda session, pad: _resume(session, "oot3d", _oot3d_file_1), "resume-mm3d": lambda session, pad: _resume(session, "mm3d", _mm3d_file_1),
          "resume-refused": _resume_refused, "options-kept": _options_kept, "ended": _ended, "touch-picker": _touch_picker, "touch-picker-twice": lambda session, pad: _touch_picker(session, pad, True), "language": _language, "title-setup": _first_run, "title-setup-tall": _title_tall, "achievements": _achievements, "menu-pad": _menu_pad, "stage": _stage, "held-pad": _held_pad, "setup": _setup, "setup-wrong-dump": _setup_refused, "setup-archive": _setup_archive,
          "setup-plain": _setup_plain}
# The player's files a picker scenario runs on, when they are not the config's.
FILES = {"setup-wrong-dump": _wrong_dump, "setup-archive": _archived_pack, "setup-plain": _no_mods}
# Scenarios on the package `z3dmods package` built, started with nothing known: by the folder's
# launcher, and as the AppImage.
PACKAGE = {"first-run": _first_run, "first-run-appimage": _first_run, "appimage-older-desktop": _older_desktop}
PACKAGE_PROGRAM = {"first-run": lambda cfg: package.folder(cfg) / config.PRODUCT,
                   "first-run-appimage": lambda cfg: package.folder(cfg).with_name(package.APPIMAGE),
                   "appimage-older-desktop": lambda cfg: package.folder(cfg).with_name(package.APPIMAGE)}
# The package scenarios that run in the older desktop's container.
OLDER_DESKTOP = ("appimage-older-desktop",)
SCENARIOS = {**DIRECT, **PICKER, **PACKAGE, "picker": _picker, "options": _options, "options-oot3d": _options_oot3d}


# The slow screens' rates: a Steam Deck's 50 Hz, and half of 60.
SCREEN = {"slow-screen": ("-r", "50"), "slow-screen-limit": ("-r", "30")}
# Of the 3DS's own; a busy machine takes a little.
FULL_SPEED = 0.97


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
        return Session(out, [str(launcher)], keys, {config.APP_DATA_ENV: str(user), "HOME": str(home)},
                       program=config.PRODUCT, unpaced=scenario in UNPACED)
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
        args = args + [part for option in OPTIONS.get(scenario, ()) for part in ("--option", option)]
        if (out / MICROPHONE).exists():
            args = args + ["--microphone", str(out / MICROPHONE)]
        return Session(out, args, keys, PHONE_ENV if SIZES.get(scenario) == PHONE else {"ENABLE_GAMESCOPE_WSI": "1"} if scenario in SCREEN else None,
                       size=SIZES.get(scenario, (WIDTH, HEIGHT)), unpaced=scenario in UNPACED,
                       wayland=scenario in WAYLAND, screen=SCREEN.get(scenario, ()))
    if scenario.startswith("title-setup"):
        # What a package's launcher starts, but the app as it was built last.
        args = play.picker_args(cfg, user, None, None)
        return Session(out, args, keys, {"HOME": str(_first_run_home(cfg, out))},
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
