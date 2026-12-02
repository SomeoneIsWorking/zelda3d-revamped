"""Grass cards replaced by blades of grass, at install.

The remakes stand grass up as flat upright cards (Kokiri Forest's `s04_kusa_03`: quads about 65
units long and 15 tall along the ground's edges), alpha-tested and drawn from both sides. Each card
of a texture the set names (its "grass" pattern) becomes a clump of blades along its foot: tapered,
leaning, of the card's height. Each blade wears one of the card art's own painted blades (a long
opaque run in one column of its texture) and the card's colours, darker at the root. The blades
are models of their own in culled mesh entries of the room (`zsi.CULLED`), halved until each
model has every 16-bit range to itself; the cards are no
longer drawn. Tufts of blades also spread over the room's green repeating ground, each blade
wearing the ground's texture and colour at its tuft.
"""

from __future__ import annotations

import math
import random
import re
from collections import defaultdict
from dataclasses import dataclass

from PIL import ImageStat

from z3dmods import cmb, ground_uv, pica_texture, zsi

# Blades along a card's foot, one per this many world units at the most.
SPACING = 1.5
# Blades a room may add at the most; fewer where they pass ROOM_GROWTH.
ROOM_BLADES = 40000
# Bytes grass may add to a room file. A loaded room takes three times its file in the system arena
# (decomp arena.md), and Kakariko with its stepped room leaves 4.3 MB of it free.
ROOM_GROWTH = 0x100000
# Blades a model holds under its 16-bit index range (3 indices a blade).
_MOST_BLADES = 0xFFFF // 3
# How far a blade's root may stand off the card's line, either side, in world units.
SPREAD = 4.0
# A blade's width at the root, and its height against the card's, at random between these.
WIDTH = (1.6, 3.0)
HEIGHT = (0.6, 1.15)
# How far the tip leans out, against the blade's height.
LEAN = (0.2, 0.6)
# Spread blades stand in tufts of this many, within this radius in world units, one tuft to this
# much ground (square world units) as the room's blades allow.
TUFT = 40
TUFT_RADIUS = 5.0
TUFT_AREA = 900.0
# A blade's tip against its root's colour: lighter, so it reads against the ground it grows from.
TIP_LIGHT = 1.3
# Spread blades' height and root width, in world units, and the steepest ground they grow on.
LAWN_HEIGHT = (5.0, 13.0)
LAWN_WIDTH = (1.2, 2.4)
STEEPEST = math.radians(35)
# A green texture's green channel outweighs red and blue by this much.
GREEN = 1.1
_DECODED = (pica_texture.ETC1, pica_texture.ETC1A4, pica_texture.RGBA4)
# The root's shade against the card's colour at its foot.
ROOT_SHADE = 0.65
# A card faces sideways: its area's share facing up stays under this.
UPRIGHT = 0.3
# Alpha that the game's alpha test keeps, and the shortest painted blade worth wearing, in texels.
OPAQUE = 128
_SHORTEST_RUN = 6
_ARRAYS = {"position", "normal", "color", "tex0"}
_SAME_POINT = 0.05


@dataclass(frozen=True)
class _Card:
    """One upright quad: its foot and top, each end's colour, normal and texture row."""

    foot: tuple[tuple[float, ...], tuple[float, ...]]
    top: tuple[tuple[float, ...], tuple[float, ...]]
    colors: tuple[tuple[float, ...], tuple[float, ...]]
    normals: tuple[tuple[float, ...], tuple[float, ...]]


def _key(point) -> tuple[int, ...]:
    return tuple(round(v / _SAME_POINT) for v in point)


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


def _cards(positions, colors, normals, triangles) -> list[_Card]:
    """The quads: two triangles sharing an edge, split into their two lowest and two highest corners."""
    by_edge: dict[frozenset, list[int]] = defaultdict(list)
    for number, corners in enumerate(triangles):
        for a, b in ((0, 1), (1, 2), (2, 0)):
            by_edge[frozenset((_key(positions[corners[a]]), _key(positions[corners[b]])))].append(number)
    paired: set[int] = set()
    out = []
    for numbers in by_edge.values():
        if len(numbers) != 2 or paired & set(numbers):
            continue
        paired.update(numbers)
        corners = {}
        for number in numbers:
            for i in triangles[number]:
                corners.setdefault(_key(positions[i]), i)
        if len(corners) != 4:
            continue
        ordered = sorted(corners.values(), key=lambda i: positions[i][1])
        foot, top = ordered[:2], ordered[2:]
        # The top corner above each foot corner.
        if math.dist(positions[foot[0]][::2], positions[top[0]][::2]) > math.dist(positions[foot[0]][::2],
                                                                                   positions[top[1]][::2]):
            top.reverse()
        out.append(_Card((positions[foot[0]], positions[foot[1]]), (positions[top[0]], positions[top[1]]),
                         (colors[foot[0]], colors[top[0]]), (normals[foot[0]], normals[top[0]])))
    return out


def _painted_blades(model: cmb.Cmb, texture: cmb.Texture) -> list[tuple[float, float, float]]:
    """The texture's painted blades: (u, v at the root, v at the tip) of each column's longest
    opaque run."""
    pixels = model.texture_data(texture)
    if pixels is None:
        return []
    level = pixels[:pica_texture.level_size(texture.width, texture.height, texture.format)]
    alpha = pica_texture.decode(level, texture.width, texture.height, texture.format).getchannel("A")
    width, height = alpha.size
    out = []
    for x in range(width):
        best = (0, 0)
        run = 0
        for y in range(height):
            run = run + 1 if alpha.getpixel((x, y)) >= OPAQUE else 0
            if run > best[1] - best[0]:
                best = (y + 1 - run, y + 1)
        if best[1] - best[0] >= _SHORTEST_RUN:
            # Rows run top-down; v runs bottom-up.
            out.append(((x + 0.5) / width, 1 - (best[1] - 0.5) / height, 1 - (best[0] + 0.5) / height))
    return out


def _lerp(a, b, t: float) -> tuple[float, ...]:
    return tuple(x + t * (y - x) for x, y in zip(a, b, strict=True))


def _blade(out: dict[str, list[tuple[float, ...]]], indices: list[int], pick: random.Random,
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


def blades(cards: list[_Card], painted: list[tuple[float, float, float]], seed: int, spacing: float):
    """The vertices (position, normal, color, tex0) and indices of the clumps along the cards, a
    blade every `spacing` units of foot."""
    out: dict[str, list[tuple[float, ...]]] = {name: [] for name in _ARRAYS}
    indices: list[int] = []
    for number, card in enumerate(cards):
        pick = random.Random(seed * 1_000_003 + number)
        (a, b), (ta, tb) = card.foot, card.top
        length = math.dist(a[::2], b[::2])
        tall = (ta[1] - a[1] + tb[1] - b[1]) / 2
        if length < 1e-3 or tall <= 0:
            continue
        across = ((a[2] - b[2]) / length, (b[0] - a[0]) / length)
        for _ in range(max(1, round(length / spacing))):
            root = _lerp(a, b, pick.random())
            off = pick.uniform(-SPREAD, SPREAD)
            root = (root[0] + across[0] * off, root[1], root[2] + across[1] * off)
            u, v_root, v_tip = painted[pick.randrange(len(painted))]
            _blade(out, indices, pick, root, tall * pick.uniform(*HEIGHT), WIDTH, card.colors,
                   _lerp(*card.normals, 0.5), ((u, v_root), (u, v_tip)))
    return out, indices


def _green(model: cmb.Cmb, texture: cmb.Texture) -> bool:
    """Whether the game's image of the texture is green: grass, not dirt or stone."""
    pixels = model.texture_data(texture)
    if pixels is None or texture.format not in _DECODED:
        return False
    level = pixels[:pica_texture.level_size(texture.width, texture.height, texture.format)]
    red, green, blue = ImageStat.Stat(pica_texture.decode(level, texture.width, texture.height,
                                                          texture.format).convert("RGB")).mean
    return green > GREEN * red and green > GREEN * blue


def _lawns(model: cmb.Cmb) -> list[int]:
    """The meshes of grass ground: opaque floors whose texture is green repeating ground."""
    out = []
    for number, mesh in enumerate(model.meshes):
        slot = model.materials[mesh.material][0]
        shape = model.shapes[mesh.shape]
        record = model.material_entry(mesh.material)
        if slot < 0 or record[cmb.MATERIAL_BLEND] or record[cmb.MATERIAL_ALPHA_TEST]:
            continue
        if not {"position", "tex0"} <= set(model.arrays(shape)) <= _ARRAYS:
            continue
        if not ground_uv.floor(model.vertices(shape, "position"), ground_uv.triangles(model, shape)):
            continue
        texture = model.textures[slot]
        if ground_uv.ground(model, texture) and _green(model, texture):
            out.append(number)
    return out


def _spread(model: cmb.Cmb, number: int, count: int, seed: int):
    """`count` blades in tufts over the mesh's gentle slopes, each wearing the ground at its tuft."""
    shape = model.shapes[model.meshes[number].shape]
    arrays = set(model.arrays(shape))
    values = {name: model.vertices(shape, name) for name in arrays}
    positions = values["position"]
    faces = []
    for corners in ground_uv.triangles(model, shape):
        a, b, c = (positions[i] for i in corners)
        u = [b[k] - a[k] for k in range(3)]
        v = [c[k] - a[k] for k in range(3)]
        normal = (u[1] * v[2] - u[2] * v[1], u[2] * v[0] - u[0] * v[2], u[0] * v[1] - u[1] * v[0])
        area = math.hypot(*normal)
        if area and abs(normal[1]) / area >= math.cos(STEEPEST):
            faces.append((corners, normal, area))
    out: dict[str, list[tuple[float, ...]]] = {name: [] for name in arrays}
    indices: list[int] = []
    if not faces:
        return out, indices
    pick = random.Random(seed)
    for corners, normal, _ in pick.choices(faces, weights=[area for _, _, area in faces], k=count // TUFT):
        b1, b2 = pick.random(), pick.random()
        if b1 + b2 > 1:
            b1, b2 = 1 - b1, 1 - b2

        def at(name: str, corners=corners, b1=b1, b2=b2) -> tuple[float, ...]:
            p, q, r = (values[name][i] for i in corners)
            return tuple(x + b1 * (y - x) + b2 * (z - x) for x, y, z in zip(p, q, r, strict=True))

        centre = at("position")
        color = at("color") if "color" in arrays else None
        uv = at("tex0")
        up = at("normal") if "normal" in arrays else None
        for _ in range(TUFT):
            # The face's plane carries the tuft past the face's edges.
            reach = TUFT_RADIUS * math.sqrt(pick.random())
            turn = pick.uniform(0, 2 * math.pi)
            dx, dz = reach * math.cos(turn), reach * math.sin(turn)
            y = centre[1] - (normal[0] * dx + normal[2] * dz) / normal[1]
            _blade(out, indices, pick, (centre[0] + dx, y, centre[2] + dz), pick.uniform(*LAWN_HEIGHT),
                   LAWN_WIDTH, (color, color), up, (uv, uv))
    return out, indices


def _halves(parts):
    """`parts` cut at the median blade root along the wider of x and z."""
    roots = [vertices["position"][first] for _, _, vertices, indices in parts for first in range(0, len(indices), 3)]
    axis = max((0, 2), key=lambda k: max(root[k] for root in roots) - min(root[k] for root in roots))
    middle = sorted(root[axis] for root in roots)[len(roots) // 2]
    halves: tuple[list, list] = ([], [])
    for mesh, record, vertices, indices in parts:
        split = (({name: [] for name in vertices}, []), ({name: [] for name in vertices}, []))
        for first in range(0, len(indices), 3):
            out, kept = split[vertices["position"][first][axis] >= middle]
            kept.extend(range(len(kept), len(kept) + 3))
            for name, values in vertices.items():
                out[name].extend(values[first:first + 3])
        for half, (out, kept) in zip(halves, split, strict=True):
            if kept:
                half.append((mesh, record, out, kept))
    return halves


def _sphere(parts) -> tuple[tuple[float, float, float], float]:
    points = [point for _, _, vertices, _ in parts for point in vertices["position"]]
    low = [min(point[k] for point in points) for k in range(3)]
    high = [max(point[k] for point in points) for k in range(3)]
    centre = tuple((lo + hi) / 2 for lo, hi in zip(low, high, strict=True))
    return centre, math.dist(low, high) / 2


def _entries(model: cmb.Cmb, parts) -> list[tuple[tuple[float, float, float], float, bytes]]:
    """A culled entry for the blades of `parts`, halved until each fits one model's 16-bit ranges;
    each model carries its own textures, so there are no more than that needs."""
    if sum(len(indices) for _, _, _, indices in parts) <= _MOST_BLADES * 3:
        return [(*_sphere(parts), model.alone(parts))]
    return [entry for half in _halves(parts) for entry in _entries(model, half)]


def room(data: bytes, pattern: str) -> tuple[bytes, list[str]]:
    """The room with its grass cards (textures named by `pattern`) replaced by blades and tufts of
    blades spread over its grass ground, at most `ROOM_GROWTH` bytes larger, and a line for each mesh."""
    budget = ROOM_BLADES
    while True:
        grown, lines = _grown(data, pattern, budget)
        if len(grown) - len(data) <= ROOM_GROWTH:
            return grown, lines
        budget = int(budget * ROOM_GROWTH / (len(grown) - len(data)) * 0.95)


def _grown(data: bytes, pattern: str, budget: int) -> tuple[bytes, list[str]]:
    """`room` with at most `budget` blades."""
    parsed = zsi.Room.parse(data)
    models = parsed.models()
    if len(models) != 1:
        return data, []
    base = models[0]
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
        positions = model.vertices(shape, "position")
        triangles = ground_uv.triangles(model, shape)
        if _upright(positions, triangles):
            found.append(number)
    lines = []
    parts = []
    feet = {number: _cards(*(model.vertices(model.shapes[model.meshes[number].shape], name)
                             for name in ("position", "color", "normal")),
                           ground_uv.triangles(model, model.shapes[model.meshes[number].shape]))
            for number in found}
    length = sum(math.dist(card.foot[0][::2], card.foot[1][::2]) for cards in feet.values() for card in cards)
    # The game's own clumps come first; the tufts take what blades are left.
    spacing = max(SPACING, length / budget)
    used = 0
    for number in found:
        mesh = model.meshes[number]
        texture = model.textures[model.materials[mesh.material][0]]
        painted = _painted_blades(model, texture)
        if not painted:
            lines.append(f"{texture.name} (mesh {number}): left a card, its art has no painted blade")
            continue
        vertices, indices = blades(feet[number], painted, number, spacing)
        used += len(indices) // 3
        parts.append((number, model.material_entry(mesh.material), vertices, indices))
        lines.append(f"{texture.name} (mesh {number}): {len(feet[number])} cards, {len(indices) // 3} blades")
    lawns = _lawns(model)
    areas = {number: _area(model, number) for number in lawns}
    total = sum(areas.values())
    tufts = min(total / TUFT_AREA, (budget - used) / TUFT)
    for number in lawns if total else ():
        mesh = model.meshes[number]
        count = int(tufts * areas[number] / total) * TUFT
        if count < TUFT:
            continue
        record = bytearray(model.material_entry(mesh.material))
        # Blades are seen from both sides.
        record[cmb.MATERIAL_CULL] = cmb.CULL_NONE
        vertices, indices = _spread(model, number, count, number)
        parts.append((number, bytes(record), vertices, indices))
        name = model.textures[model.materials[mesh.material][0]].name
        lines.append(f"{name} (mesh {number}): {len(indices) // 3} blades in tufts over it")
    if not parts:
        return data, lines
    try:
        entries = _entries(model, parts)
    except cmb.ModelFull as refused:
        return data, [f"no blades: {refused}"]
    flat = model
    for number in sorted(found, reverse=True):
        if any(part[0] == number for part in parts):
            flat = cmb.Cmb.parse(flat.without_mesh(number))
    data = parsed.with_model(base, flat.data)
    lines.append(f"{len(entries)} culled entries")
    return zsi.Room.parse(data).with_entries(entries), lines


def _area(model: cmb.Cmb, number: int) -> float:
    """The mesh's area seen from above."""
    shape = model.shapes[model.meshes[number].shape]
    positions = model.vertices(shape, "position")
    total = 0.0
    for a, b, c in ground_uv.triangles(model, shape):
        (x0, _, z0), (x1, _, z1), (x2, _, z2) = positions[a], positions[b], positions[c]
        total += abs((x1 - x0) * (z2 - z0) - (x2 - x0) * (z1 - z0)) / 2
    return total
