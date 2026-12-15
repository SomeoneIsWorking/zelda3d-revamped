"""Grass cards dropped, at install, and the blade the lawn's marker is made of.

The remakes stand grass up as flat upright cards (Kokiri Forest's `s04_kusa_03`: quads about 65
units long and 15 tall along the ground's edges), alpha-tested and drawn from both sides. Each card
of a texture the set names (its "grass" pattern) is dropped from its room: the lawn (lawn.py) is the
grass. They were stood up as clumps of blades until 2026-12-14, when the user, on Fedora, asked for
the game's own grass to go: the lawn's looks much better.
"""

from __future__ import annotations

import math
import random
import re

from z3dmods import cmb, ground_uv, zsi

# Bytes grass may add to a room file. A loaded room takes three times its file in the system arena
# (decomp arena.md), and Kakariko with its stepped room leaves 4.3 MB of it free.
ROOM_GROWTH = 0x100000
# How far the tip leans out, against the blade's height.
LEAN = (0.2, 0.6)
# A blade's tip against its root's colour: lighter, so it reads against the ground it grows from.
TIP_LIGHT = 1.3
# The root's shade against the card's colour at its foot.
ROOT_SHADE = 0.65
# A card faces sideways: its area's share facing up stays under this.
UPRIGHT = 0.3
# Alpha that the game's alpha test keeps.
OPAQUE = 128
_ARRAYS = {"position", "normal", "color", "tex0"}


def _upright(positions, triangles) -> bool:
    up = total = 0.0
    for a, b, c in triangles:
        (ax, ay, az), (bx, by, bz), (cx, cy, cz) = positions[a], positions[b], positions[c]
        ux, uy, uz = bx - ax, by - ay, bz - az
        vx, vy, vz = cx - ax, cy - ay, cz - az
        normal = (uy * vz - uz * vy, uz * vx - ux * vz, ux * vy - uy * vx)
        area = math.hypot(*normal)
        total += area
        up += abs(normal[1])
    return total > 0 and up / total < UPRIGHT


def _lerp(a, b, t: float) -> tuple[float, ...]:
    return tuple(x + t * (y - x) for x, y in zip(a, b, strict=True))


def blade(out: dict[str, list[tuple[float, ...]]], indices: list[int], pick: random.Random,
           root: tuple[float, ...], height: float, width: tuple[float, float], colors, normal, tex0) -> None:
    """One blade into `out`: a leaning triangle from a root pair to a tip, `colors` and `tex0` each
    a (root, tip) pair."""
    half = pick.uniform(*width) / 2
    facing = pick.uniform(0, math.pi)
    side = (math.cos(facing), math.sin(facing))
    lean = height * pick.uniform(*LEAN)
    toward = pick.uniform(0, 2 * math.pi)
    first = len(out["position"])
    corners = ((root[0] - side[0] * half, root[1], root[2] - side[1] * half, 0.0),
               (root[0] + side[0] * half, root[1], root[2] + side[1] * half, 0.0),
               (root[0] + math.cos(toward) * lean, root[1] + height, root[2] + math.sin(toward) * lean, 1.0))
    for x, y, z, rise in corners:
        out["position"].append((x, y, z))
        if "color" in out:
            color = _lerp(*colors, rise)
            shade = ROOT_SHADE + (TIP_LIGHT - ROOT_SHADE) * rise
            out["color"].append((*(min(1.0, c * shade) for c in color[:3]), *color[3:]))
        if "normal" in out:
            out["normal"].append(normal)
        out["tex0"].append(_lerp(*tex0, rise))
    indices.extend(range(first, first + 3))


def room(data: bytes, pattern: str) -> tuple[bytes, list[str]]:
    """The room without its grass cards (upright alpha-tested meshes whose texture `pattern` names),
    and a line for each dropped."""
    parsed = zsi.Room.parse(data)
    # The room's own model, alone in its entry; entries an install added (ground_blend) may follow.
    base, translucent = parsed.first_entry()
    if base is None or translucent is not None:
        return data, []
    model = cmb.Cmb.parse(data[base:])
    found = []
    for number, mesh in enumerate(model.meshes):
        slot = model.materials[mesh.material][0]
        shape = model.shapes[mesh.shape]
        record = model.material_entry(mesh.material)
        if slot < 0 or not re.search(pattern, model.textures[slot].name) or not record[cmb.MATERIAL_ALPHA_TEST]:
            continue
        if record[cmb.MATERIAL_BLEND] or not _ARRAYS <= set(model.arrays(shape)):
            continue
        if _upright(model.vertices(shape, "position"), ground_uv.triangles(model, shape)):
            found.append(number)
    if not found:
        return data, []
    flat = model
    for number in sorted(found, reverse=True):
        flat = cmb.Cmb.parse(flat.without_mesh(number))
    return parsed.with_model(base, flat.data), [
        f"{model.textures[model.materials[model.meshes[number].material][0]].name} (mesh {number}): dropped"
        for number in found]
