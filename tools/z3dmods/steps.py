"""Run a scripted session.

Steps: wait:<s>, shot:<name>, <button>, hold:<button>,<s>, peek:<addr>,<size>,
poke:<addr>,<hex bytes> (<addr> may be play+<offset>, from the play state, or player+<offset>, from the player actor,
and <addr>-><offset>[-><offset>...] follows the pointer kept there), warp:<entrance>, teleport:<x>,<y>,<z> (the player), where (print the player's position),
respawn:<entrance>,<room>,<x>,<y>,<z>,<yaw> (warp into a room of the entrance's scene, the player there facing yaw, through no door),
walk:<x>,<z>[,<s>] (harness: the circle pad steered until the player stands at x, z, printing the way), waitcs:<s>[,<button>] (wait for a cutscene to start, then end,
pressing <button> meanwhile), csframe:<n> (wait until a running cutscene
reaches frame n), save:<name> (dump the save context),
cs (print the cutscene context and script header), actors (print each live actor: list, address, id,
params where the game's table names them, world position), chain:<addr>,<next>,<size>[,<n>] (a linked
list from the pointer kept at addr: each node's first size bytes, then the pointer at node + next, up to n
nodes, 64 by default),
arena:<addr>[,<name>] (walk a game arena's blocks: used, free and the largest free block; with a
name, the block list goes to <name>.arena.txt), widgets:<addr>[,<name>] (MM3D: the widget tree, with panes' drawn boxes, of the
UiLayout at the address into <name>.widgets.txt).
Harness only: savestate:<name>, loadstate:<name or state file>, watch:<addr>,<size>, hits, keydown:<button>,
keyup:<button> (hold across other steps), stick:<x>,<y>,<s> (circle pad, -32767..32767, y down),
cstick:<x>,<y>,<s> (the New 3DS C-stick, the same way),
gyro:<x>,<y>,<z>,<s> (the 3DS turning, degrees a second on the core's axes),
mouse:<dx>,<dy> (the mouse moved by that many counts while the look follows the gyroscope: the aim),
device:<pad|keyboard|touch> (which device the input stands for: the HUD's prompts follow it),
slot:<n>[,<s>] (item slot n, 0 to 10, pressed), slotdown:<n>, slotup:<n>, chord:<on|off> (the chord held),
record:<name> (every frame from here into <name>.mp4), stoprecord,
option:<id>,<value> (a game option, docs/app.md "Options"),
touch:<x>,<y>[,<s>] (the stylus on the 320x240 touch screen),
patch:<on|off> and textures:<on|off> (the running game's mods, docs/app.md "Hotswap"),
pace:<on|off> (frames in real time, or as fast as they run) and pacing (vblanks and ticks a
second of real time since the last pacing), debug:state, debug:warp,<entrance>, debug:refill and
debug:time,<clock>,<day> (the Debug menu's asks, refused as the menu refuses them),
load:<n> (file n, 0 to 2, from the title by the game's own load, until it is played).
"""

from __future__ import annotations

import math
import struct
import time
from pathlib import Path

from typing import Protocol

from z3dmods.games import TRANSITION_START, Layout


# The title has to be up before it loads a file: the companies' logos come first.
LOAD_SECONDS = 60


class Session(Protocol):
    """What a run needs from a backend: the standalone Azahar or the app's harness."""

    def read(self, address: int, size: int) -> bytes: ...
    def u32(self, address: int) -> int: ...
    def write(self, address: int, data: bytes) -> None: ...
    def screenshot(self, path: Path) -> tuple[int, int]: ...
    def wait(self, seconds: float) -> None: ...
    def hold(self, button: str, seconds: float) -> None: ...
    def press(self, button: str) -> None: ...


def _play(session: Session, layout: Layout) -> int:
    return session.u32(layout.play_pointer)


def _player(session: Session, layout: Layout) -> int:
    if layout.player is None:
        raise RuntimeError("no player actor layout for this game")
    return session.u32(_play(session, layout) + layout.player)


def _played(session: Session) -> str:
    """Waits until the loaded file is played, whatever its scene opens with; how long that took."""
    for tries in range(LOAD_SECONDS * 4):
        state = session.debug("state")
        if state != "not-in-play":
            return f"{state} after {tries / 4:g} s"
        session.wait(0.25)
    raise RuntimeError(f"no file is played {LOAD_SECONDS} s after it was asked for")


def _address(session: Session, layout: Layout, text: str) -> int:
    """An absolute address, play+<offset> from the current play state or player+<offset> from the player actor;
    <address>-><offset> is the pointer kept at the address plus the offset, and chains."""
    if "->" in text:
        first, *offsets = text.split("->")
        address = _address(session, layout, first)
        for offset in offsets:
            address = session.u32(address) + int(offset, 0)
        return address
    if text.startswith("play+"):
        return _play(session, layout) + int(text[5:], 0)
    if text.startswith("player+"):
        return _player(session, layout) + int(text[7:], 0)
    return int(text, 0)


def _cutscene(session: Session, layout: Layout) -> tuple[int, int]:
    """(state, frame) of the cutscene context; (0, 0) while no play state exists."""
    play = _play(session, layout)
    if play == 0:
        return 0, 0
    state = session.read(play + layout.cutscene_state, 1)[0]
    frames = struct.unpack("<H", session.read(play + layout.cutscene_frames, 2))[0]
    return state, frames


POLL = 0.1


def _wait_cutscene(session: Session, layout: Layout, timeout: float, button: str, log) -> None:
    seen = False
    last = (0, 0)
    for _ in range(round(timeout / POLL)):
        state, frames = _cutscene(session, layout)
        if state and not seen:
            log(f"cutscene running (state {state})")
            seen = True
        if seen and state == 0:
            log(f"cutscene ended after frame {last[1]}")
            return
        last = (state, frames)
        if button:
            session.press(button)
        session.wait(POLL)
    raise RuntimeError(f"cutscene did not {'end' if seen else 'start'} within {timeout}s (last {last})")


def _wait_frame(session: Session, layout: Layout, frame: int, timeout: float = 60) -> tuple[int, int]:
    for _ in range(round(timeout / POLL)):
        state, frames = _cutscene(session, layout)
        if state and frames >= frame:
            return state, frames
        session.wait(POLL)
    raise RuntimeError(f"cutscene did not reach frame {frame} within {timeout}s")


def _wait_script(session: Session, layout: Layout, script: int, button: str,
                 timeout: float = 120) -> tuple[int, int]:
    """Waits for the cutscene to run `script`, pressing `button` meanwhile to advance its text."""
    for _ in range(round(timeout / POLL)):
        play = _play(session, layout)
        if play and session.u32(play + layout.cutscene_script) == script:
            return _cutscene(session, layout)
        if button:
            session.press(button)
        session.wait(POLL)
    raise RuntimeError(f"cutscene script 0x{script:08X} did not start within {timeout}s")


ARENA_NODE_MAGIC = 0x7373
ARENA_NODE_LIMIT = 100000


def _arena(session: Session, arena: int, listing: Path | None) -> str:
    """An arena's totals from its block list (decomp/oot3d docs/notes/arena.md)."""
    node = session.u32(arena)
    used = free = largest = blocks = 0
    lines = []
    while node and blocks < ARENA_NODE_LIMIT:
        magic, is_free, size, following, _ = struct.unpack("<HHIII", session.read(node, 16))
        if magic != ARENA_NODE_MAGIC:
            return f"block 0x{node:08X} has no magic after {blocks} blocks"
        blocks += 1
        lines.append(f"0x{node:08X} 0x{size:X} {'free' if is_free else 'used'}")
        if is_free:
            free += size
            largest = max(largest, size)
        else:
            used += size
        node = following
    if listing is not None:
        listing.write_text("\n".join(lines) + "\n")
    return f"{blocks} blocks, used 0x{used:X}, free 0x{free:X}, largest free 0x{largest:X}"


def _widgets(session: Session, layout: Layout, address: int) -> list[str]:
    """The widget tree of the UiLayout at `address` (decomp UiWidget): name, translate, scale, the
    screen place it was last drawn at, its flags and a pane's drawn box, a line each, children indented, and a widget's
    own layout under it."""
    if layout.ui_widget is None:
        raise RuntimeError("no UI widget layout for this game")
    w = layout.ui_widget
    lines: list[str] = []

    def walk(widget: int, depth: int) -> None:
        name_at = session.u32(widget + w["name"])
        name = session.read(name_at, 48).split(b"\0")[0].decode(errors="replace") if name_at else "?"
        tx, ty, _ = struct.unpack("<3f", session.read(widget + w["translate"], 12))
        sx, sy, _ = struct.unpack("<3f", session.read(widget + w["scale"], 12))
        world = struct.unpack("<12f", session.read(widget + w["world"], 48))
        flags = session.u32(widget + w["flags"])
        drawn = ""
        if session.u32(widget + w["element"]):
            left, top, right, bottom = struct.unpack("<4f", session.read(widget + w["bounds"], 16))
            drawn = f" box({left:g},{top:g},{right:g},{bottom:g})"
        lines.append(f"{'  ' * depth}{name} @0x{widget:08X} t({tx:g},{ty:g}) s({sx:g},{sy:g}) "
                     f"at({world[3]:g},{world[7]:g}) flags 0x{flags:X}{drawn}")
        children = session.u32(widget + w["children"])
        count = min(session.u32(widget + w["childCount"]), 256) if children else 0
        for i in range(count):
            if child := session.u32(children + i * 4):
                walk(child, depth + 1)
        if sub := session.u32(widget + w["layout"]):
            lines.append(f"{'  ' * (depth + 1)}[layout 0x{sub:08X}]")
            walk(sub + w["root"], depth + 2)

    walk(address + w["root"], 0)
    return lines


WALK_SAMPLE = 0.1
WALK_ARRIVED = 4.0
# The pad eases off inside this distance, down to the weakest push that still moves the player.
WALK_SLOW_WITHIN = 60.0
WALK_SLOWEST = 0.65
STICK_FULL = 32767


def _actors(session: Session, layout: Layout) -> list[str]:
    """Each live actor by its list, as the interpolation table names the lists: address, id, params
    and world position."""
    table = layout.interpolation
    if table is None or "actor_lists" not in table:
        raise RuntimeError("the game's interpolation table names no actor lists")
    play = _play(session, layout)
    lines = []
    for category in range(table["actor_list_count"]):
        entry = play + table["actor_lists"] + category * table["actor_list_size"]
        actor = session.u32(entry + table["actor_list_head"])
        while actor:
            actor_id = struct.unpack("<h", session.read(actor + table["actor_id"], 2))[0]
            params = ""
            if "actor_params" in table:
                params = f" params 0x{struct.unpack('<H', session.read(actor + table['actor_params'], 2))[0]:04X}"
            x, y, z = struct.unpack("<3f", session.read(actor + table["actor_position"], 12))
            lines.append(f"actor {category} 0x{actor:08X} id 0x{actor_id:04X}{params} at {x:.0f} {y:.0f} {z:.0f}")
            actor = session.u32(actor + table["actor_next"])
    return lines


def _walk(session: Session, layout: Layout, x: float, z: float, timeout: float, log) -> None:
    """Steers the circle pad toward (x, z): the pad's up is away from the camera's eye."""
    stick = getattr(session, "stick", None)
    if stick is None:
        raise RuntimeError("walk is not available on this backend")
    if layout.camera_eye is None:
        raise RuntimeError("walk needs the camera's layout")
    player = _player(session, layout)
    play = _play(session, layout)
    for _ in range(round(timeout / WALK_SAMPLE)):
        here = struct.unpack("<3f", session.read(player + layout.actor_position, 12))
        log(f"walk {here[0]:.1f} {here[1]:.1f} {here[2]:.1f}")
        away = math.hypot(x - here[0], z - here[2])
        if away <= WALK_ARRIVED:
            return
        eye = struct.unpack("<3f", session.read(play + layout.camera_eye, 12))
        at = struct.unpack("<3f", session.read(play + layout.camera_at, 12))
        # Yaws turn from +z toward +x; the pad's turn from up toward right, which is the other way.
        pad = math.atan2(at[0] - eye[0], at[2] - eye[2]) - math.atan2(x - here[0], z - here[2])
        push = STICK_FULL * min(1.0, max(WALK_SLOWEST, away / WALK_SLOW_WITHIN))
        stick(str(round(math.sin(pad) * push)), str(round(-math.cos(pad) * push)), str(WALK_SAMPLE))
    raise RuntimeError(f"walk did not reach {x}, {z} within {timeout}s (at {here})")


def run(session: Session, steps: list[str], out: Path, layout: Layout) -> None:
    start = time.monotonic()

    def log(text: str) -> None:
        print(f"{time.monotonic() - start:7.1f}s {text}", flush=True)

    for index, step in enumerate(steps):
        kind, _, arg = step.partition(":")
        if kind == "wait":
            session.wait(float(arg))
        elif kind == "shot":
            width, height = session.screenshot(out / f"{index:02d}-{arg}.png")
            log(f"shot {arg} {width}x{height}")
        elif kind == "hold":
            button, seconds = arg.split(",")
            session.hold(button, float(seconds))
            log(f"hold {arg}")
        elif kind == "peek":
            where, size = arg.split(",")
            address = _address(session, layout, where)
            log(f"peek 0x{address:08X} {session.read(address, int(size, 0)).hex()}")
        elif kind == "widgets":
            where, _, name = arg.partition(",")
            address = _address(session, layout, where)
            lines = _widgets(session, layout, address)
            (out / f"{name or index}.widgets.txt").write_text("\n".join(lines) + "\n")
            log(f"widgets 0x{address:08X} {len(lines)} widgets")
        elif kind == "arena":
            where, _, name = arg.partition(",")
            address = _address(session, layout, where)
            totals = _arena(session, address, out / f"{name}.arena.txt" if name else None)
            log(f"arena 0x{address:08X} {totals}")
        elif kind == "poke":
            where, data = arg.split(",")
            address = _address(session, layout, where)
            session.write(address, bytes.fromhex(data))
            log(f"poke 0x{address:08X} {data}")
        elif kind == "warp":
            play = _play(session, layout)
            session.write(play + layout.next_entrance, struct.pack("<H", int(arg, 0) & 0xFFFF))
            session.write(play + layout.transition_trigger, bytes([TRANSITION_START]))
            log(f"warp to entrance {arg}")
        elif kind == "respawn":
            if layout.respawn is None:
                raise RuntimeError("no respawn layout for this game")
            entrance, room, x, y, z, yaw = arg.split(",")
            session.write(layout.respawn, struct.pack("<3f", float(x), float(y), float(z)))
            session.write(layout.respawn + layout.respawn_yaw, struct.pack("<H", int(yaw, 0) & 0xFFFF))
            session.write(layout.respawn + layout.respawn_entrance, struct.pack("<H", int(entrance, 0) & 0xFFFF))
            session.write(layout.respawn + layout.respawn_room, bytes([int(room, 0)]))
            session.write(layout.respawn_flag, struct.pack("<i", 1))
            session.write(_play(session, layout) + layout.next_entrance, struct.pack("<H", int(entrance, 0) & 0xFFFF))
            session.write(_play(session, layout) + layout.transition_trigger, bytes([TRANSITION_START]))
            log(f"respawn at {arg}")
        elif kind == "teleport":
            player = _player(session, layout)
            position = struct.pack("<3f", *(float(part) for part in arg.split(",")))
            for field in (layout.actor_home, layout.actor_position, layout.actor_previous):
                session.write(player + field, position)
            log(f"teleport player 0x{player:08X} to {arg}")
        elif kind == "where":
            player = _player(session, layout)
            x, y, z = struct.unpack("<3f", session.read(player + layout.actor_position, 12))
            log(f"player at {x:.1f} {y:.1f} {z:.1f}")
        elif kind == "walk":
            x, z, *seconds = (float(part) for part in arg.split(","))
            _walk(session, layout, x, z, seconds[0] if seconds else 20.0, log)
        elif kind == "csframe":
            log(f"cutscene at {_wait_frame(session, layout, int(arg, 0))}")
        elif kind == "waitscript":
            script, _, button = arg.partition(",")
            log(f"script {script} at {_wait_script(session, layout, int(script, 0), button)}")
        elif kind == "waitcs":
            seconds, _, button = arg.partition(",")
            _wait_cutscene(session, layout, float(seconds), button, log)
        elif kind == "chain":
            where, next_offset, size, *limit = arg.split(",")
            node = session.u32(_address(session, layout, where))
            for _ in range(int(limit[0], 0) if limit else 64):
                if node == 0:
                    break
                log(f"node 0x{node:08X} {session.read(node, int(size, 0)).hex()}")
                node = session.u32(node + int(next_offset, 0))
        elif kind == "actors":
            for line in _actors(session, layout):
                log(line)
        elif kind == "cs":
            play = _play(session, layout)
            if play == 0:
                log("no play state (title, file select or a scene load)")
                continue
            script = session.u32(play + layout.cutscene_script)
            head = session.read(script, 0x38) if script else b""
            scene = struct.unpack("<h", session.read(play + layout.scene, 2))[0]
            trigger = struct.unpack("<b", session.read(play + layout.transition_trigger, 1))[0]
            log(f"play 0x{play:08X} scene {scene} state/frames {_cutscene(session, layout)} "
                f"trigger {trigger} script 0x{script:08X} head {head.hex()}")
        elif kind == "load":
            session.debug("file", arg)
            log(f"load {arg}: {_played(session)}")
        elif kind == "save":
            data = session.read(layout.save_context, layout.save_size)
            (out / f"{arg}.save.bin").write_bytes(data)
            scene = struct.unpack("<h", session.read(_play(session, layout) + layout.scene, 2))[0]
            log(f"save context {arg} (scene {scene}, cutscene {_cutscene(session, layout)})")
        elif kind == "watch":
            where, size = arg.split(",")
            address = _address(session, layout, where)
            log(f"watch 0x{address:08X} {session.watch(hex(address), size)}")
        elif kind in ("savestate", "loadstate", "hits", "keydown", "keyup", "type", "stick", "cstick", "gyro", "mouse", "device", "slot", "slotdown", "slotup", "chord",
                      "record", "stoprecord", "option", "touch", "patch", "textures", "interp", "pace", "pacing", "debug"):
            extra = getattr(session, kind, None)
            if extra is None:
                raise RuntimeError(f"{kind} is not available on this backend")
            result = extra(*arg.split(",")) if arg else extra()
            log(f"{kind} {arg} {result if result is not None else ''}".rstrip())
        else:
            session.press(kind)
            log(f"press {kind}")
