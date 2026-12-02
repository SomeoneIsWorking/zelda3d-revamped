"""Grass cards replaced by blades of grass, at install.

The remakes stand grass up as flat upright cards (Kokiri Forest's `s04_kusa_03`: quads about 65
units long and 15 tall along the ground's edges), alpha-tested and drawn from both sides. Each card
of a texture the set names (its "grass" pattern) becomes a clump of blades along its foot: tapered,
leaning, of the card's height. Each blade wears one of the card art's own painted blades (a long
opaque run in one column of its texture) and the card's colours, darker at the root. The blades
are a model of their own in the room's second model slot, so they have every 16-bit range to
themselves; the cards are no longer drawn.
"""

from __future__ import annotations

import math
import random
import re
from collections import defaultdict
from dataclasses import dataclass

from z3dmods import cmb, ground_uv, pica_texture, zsi

# Blades along a card's foot, one per this many world units at the most; fewer where a room's
# blades would outgrow the model's 16-bit index range (9 indices a blade).
SPACING = 1.5
_MOST_BLADES = 0xFFFF // 9
# How far a blade's root may stand off the card's line, either side, in world units.
SPREAD = 4.0
# A blade's width at the root, and its height against the card's, at random between these.
WIDTH = (1.6, 3.0)
HEIGHT = (0.6, 1.15)
# How far the tip leans out, against the blade's height.
LEAN = (0.2, 0.6)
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
            t = pick.random()
            off = pick.uniform(-SPREAD, SPREAD)
            root = _lerp(a, b, t)
            root = (root[0] + across[0] * off, root[1], root[2] + across[1] * off)
            height = tall * pick.uniform(*HEIGHT)
            half = pick.uniform(*WIDTH) / 2
            facing = pick.uniform(0, math.pi)
            side = (math.cos(facing), math.sin(facing))
            lean = height * pick.uniform(*LEAN)
            toward = pick.uniform(0, 2 * math.pi)
            drift = (math.cos(toward) * lean, math.sin(toward) * lean)
            u, v_root, v_tip = painted[pick.randrange(len(painted))]
            foot_color = _lerp(*card.colors, 0.0)
            top_color = card.colors[1]
            normal = _lerp(*card.normals, 0.5)
            first = len(out["position"])
            # Root pair, middle pair, tip: the middle bends a third of the lean out.
            for rise, width, bend in ((0.0, 1.0, 0.0), (0.5, 0.7, 0.25), (1.0, 0.0, 1.0)):
                centre = (root[0] + drift[0] * bend, root[1] + height * rise, root[2] + drift[1] * bend)
                shade = ROOT_SHADE + (1 - ROOT_SHADE) * rise
                color = _lerp(foot_color, top_color, rise)
                color = (*(min(1.0, c * shade) for c in color[:3]), color[3])
                v = v_root + (v_tip - v_root) * rise
                for sign in ((-1, 1) if width else (0,)):
                    out["position"].append((centre[0] + sign * side[0] * half * width, centre[1],
                                            centre[2] + sign * side[1] * half * width))
                    out["normal"].append(normal)
                    out["color"].append(color)
                    out["tex0"].append((u, v))
            r0, r1, m0, m1, tip = range(first, first + 5)
            indices.extend((r0, r1, m0, m0, r1, m1, m0, m1, tip))
    return out, indices


def room(data: bytes, pattern: str) -> tuple[bytes, list[str]]:
    """The room with its grass cards (textures named by `pattern`) replaced by blades, and a line
    for each."""
    parsed = zsi.Room.parse(data)
    if parsed.second_model() is not None:
        return data, []
    models = parsed.models()
    if not models:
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
    spacing = max(SPACING, length / _MOST_BLADES)
    for number in found:
        mesh = model.meshes[number]
        shape = model.shapes[mesh.shape]
        texture = model.textures[model.materials[mesh.material][0]]
        painted = _painted_blades(model, texture)
        if not painted:
            lines.append(f"{texture.name} (mesh {number}): left a card, its art has no painted blade")
            continue
        cards = feet[number]
        vertices, indices = blades(cards, painted, number, spacing)
        parts.append((number, vertices, indices))
        lines.append(f"{texture.name} (mesh {number}): {len(cards)} cards, {len(indices) // 9} blades")
    if not parts:
        return data, lines
    try:
        grass = model.alone(parts)
    except cmb.ModelFull as refused:
        return data, [f"cards left: {refused}"]
    flat = model
    for number, _, _ in sorted(parts, key=lambda part: part[0], reverse=True):
        flat = cmb.Cmb.parse(flat.without_mesh(number))
    data = parsed.with_model(base, flat.data)
    return zsi.Room.parse(data).with_second_model(grass), lines
