"""Ivy the z3d app's renderer draws over the climbable vine cards (docs/plans/3d-vegetation.md, "Ivy").

Thin stems are grown over each climbable card's faces in world space at install: from seeds spread
over the card they climb, wander and branch, and where a stem runs off a top edge it hangs down
from it. Leaves stand along the stems, alternately, drooping and turned out of the wall. Each stem
step and each leaf is one instance of the marker, `ivy/marker.cmb`, which the renderer draws once an
instance at the marker's draw, as it draws the lawn's tufts (lawn.py), in the card's own material:
the card's vertex colour where the ivy stands tints it, so it is lit as the card is. The card's
painting is hidden under the ivy (`card_images`, the pack's variant VARIANT, which the app selects
while the ivy is drawn): an alpha-tested card is cleared to nothing, so the room's wall shows between
the leaves, and an opaque card's climbable patch is painted over with the wall beside it. The collision
is the card's.

Files, in the romfs:
- `ivy/<scene id>.bin`, a scene's ivy, its hanging stems' strands with it: u32 count, u16 columns,
  u16 rows, f32 x and z of the grid's corner, f32 cell side; a u32 a cell, rows of columns, its
  first instance, and one past the last; then the instances sorted by cell, INSTANCE.size bytes
  each (`Instance`).
- `ivy/hang/<scene id>.bin`, the same for a scene's hanging stems alone (the moss cards' stems,
  vines.hanging_stems), drawn in every climbing vine style but Ivy.
- `ivy/marker.cmb`: a leaf and a stem piece in the card's material, with the ivy's texture.
"""

from __future__ import annotations

import itertools
import math
import random
import re
import struct
from collections import defaultdict
from collections.abc import Callable
from dataclasses import dataclass

from z3dmods import (
    cmb,
    cores,
    etc1,
    ground_blend,
    ground_uv,
    pica_texture,
    stairs,
    vine_walls,
    vines,
    zsi,
)
from z3dmods.stairs import _cross, _dot, _sub, _unit
from z3dmods.texture_pack import TexturePack

# --- Growth ------------------------------------------------------------------------------------

# World units a stem grows a step.
STEP = 2.5
# Card area (square world units) to a seed.
SEED_AREA = 1400.0
# Steps a seed's stem grows at most, and a branch.
MAIN_STEPS = (30, 90)
BRANCH_STEPS = (10, 40)
# A stem's chance a step to branch, by how deep a branch it is; branches go no deeper.
BRANCHING = (0.05, 0.02, 0.0)
# How much a step keeps its heading, leans up, and wanders.
KEEP = 0.8
CLIMB = (0.35, 0.12, 0.05)
WANDER = 0.45
# A seed's share whose stem trails down, so the cards' feet are covered too.
TRAIL_DOWN = 0.3
# A stem that runs off an edge while climbing hangs from it with this chance, this many steps.
HANG_CHANCE = 0.55
HANG_STEPS = (4, 16)
# Otherwise it runs on past the edge in the card's plane with this chance, this many steps.
OVERRUN_CHANCE = 0.5
OVERRUN_STEPS = (1, 3)
# A step that lands farther than this share of a step from the card has left it.
OFF_CARD = 0.5
# An instance (a stem segment with a leaf at its end) spans this many growth steps, its leaves
# alternating sides; the leaf's length in world units, and its width against its length. A leaf a
# step piled up too thick (the user, 2026-12-10, Fedora): the wall stays covered, with less volume.
LEAF_EVERY = 2
LEAF_LENGTH = (4.0, 7.5)
LEAF_WIDTH = (0.85, 1.05)
# A leaf's brightness against the card's light where it stands.
LEAF_BRIGHTNESS = (0.6, 1.0)
# A stem's tip has smaller leaves over its last segments (a hanging stem's over its last steps).
TIP_SEGMENTS = 3
TIP_STEPS = 6
# How far a leaf droops (its tip toward the ground) and stands out of the wall.
DROOP = 0.75
STAND_OUT = 0.4
# A stem's width in world units, at its root and tip.
STEM_WIDTH = (0.7, 0.35)
# The card is then covered: wherever no stem passes within COVER_REACH (world units, about a
# leaf's reach) of a point sampled every COVER_SPACING over it, a stem is seeded there, until no
# more than COVER_BARE of the points are bare. The user, 2026-12-09, of Kokiri Forest's patch
# with the seeds alone: the wall needs more ivy; that part hardly looks climbable.
COVER_REACH = 5.5
COVER_SPACING = 3.0
COVER_BARE = 0.02
# The grid's cell for finding a card's faces near a point, in world units.
FIND_CELL = 24.0
_EPS = 1e-9


@dataclass(frozen=True)
class Face:
    corners: tuple[tuple[float, float, float], ...]
    # Out of the wall, the side the card's normals face.
    normal: tuple[float, float, float]
    colors: tuple[tuple[float, float, float], ...]


@dataclass
class Instance:
    """A stem step from `origin`, `length` along `axis` and `stem_width` wide, lying on a wall
    facing `normal`, and the leaf on its stalk at the step's end: `leaf_length` long toward `tip`
    (0 for none), `leaf_width` of its length across, its blade facing `facing`. `tint` is the
    card's colour where it stands, which multiplies the marker's; `light` the leaf's brightness on
    it and `hue` its turn from yellower (0) to bluer (1). `hang` is how freely the step swings at
    its start and end, 0 on the wall to 1; the leaf flutters by `flutter` with its `phase`."""

    origin: tuple[float, float, float]
    length: float
    axis: tuple[float, float, float]
    stem_width: float
    normal: tuple[float, float, float]
    leaf_length: float
    tip: tuple[float, float, float]
    leaf_width: float
    facing: tuple[float, float, float]
    flutter: float
    tint: tuple[float, float, float]
    phase: float
    hang: tuple[float, float]
    light: float
    hue: float


# An instance as the core reads it (VideoCore::IvyInstance): origin and length in floats, then
# bytes: axis and stem width, normal and leaf length, tip and leaf width, facing and flutter (each
# signed, of 127), tint and phase, hang, light and hue (each of 255), each scaled as SCALES.
INSTANCE = struct.Struct("<4f16b8B")
# What each scaled byte's 1 stands for: stem width, leaf length, leaf width, light.
STEM_WIDTH_SCALE = 2.0
LEAF_LENGTH_SCALE = 16.0
LEAF_WIDTH_SCALE = 2.0
LIGHT_SCALE = 2.0
TINT_SCALE = 2.0


def _signed(v: float) -> int:
    return max(-127, min(127, round(v * 127)))


def _unsigned(v: float) -> int:
    return max(0, min(255, round(v * 255)))


def pack(i: Instance) -> bytes:
    return INSTANCE.pack(*i.origin, i.length,
                         *map(_signed, i.axis), _signed(i.stem_width / STEM_WIDTH_SCALE),
                         *map(_signed, i.normal), _signed(i.leaf_length / LEAF_LENGTH_SCALE),
                         *map(_signed, i.tip), _signed(i.leaf_width / LEAF_WIDTH_SCALE),
                         *map(_signed, i.facing), _signed(i.flutter),
                         *(_unsigned(c / TINT_SCALE) for c in i.tint), _unsigned(i.phase / (2 * math.pi)),
                         *map(_unsigned, i.hang), _unsigned(i.light / LIGHT_SCALE), _unsigned(i.hue))


def _add(a, b):
    return (a[0] + b[0], a[1] + b[1], a[2] + b[2])


def _scale(a, k: float):
    return (a[0] * k, a[1] * k, a[2] * k)


def _length(a) -> float:
    return math.sqrt(_dot(a, a))


def _tangent(v, normal):
    """v in the plane across `normal`, unit; None when v is along the normal."""
    t = _sub(v, _scale(normal, _dot(v, normal)))
    size = _length(t)
    return _scale(t, 1.0 / size) if size > _EPS else None


def _closest(p, a, b, c):
    """The point of triangle abc nearest p and its weights (Ericson, Real-Time Collision Detection 5.1.5)."""
    ab, ac, ap = _sub(b, a), _sub(c, a), _sub(p, a)
    d1, d2 = _dot(ab, ap), _dot(ac, ap)
    if d1 <= 0 and d2 <= 0:
        return a, (1.0, 0.0, 0.0)
    bp = _sub(p, b)
    d3, d4 = _dot(ab, bp), _dot(ac, bp)
    if d3 >= 0 and d4 <= d3:
        return b, (0.0, 1.0, 0.0)
    vc = d1 * d4 - d3 * d2
    if vc <= 0 and d1 >= 0 and d3 <= 0:
        v = d1 / (d1 - d3)
        return _add(a, _scale(ab, v)), (1 - v, v, 0.0)
    cp = _sub(p, c)
    d5, d6 = _dot(ab, cp), _dot(ac, cp)
    if d6 >= 0 and d5 <= d6:
        return c, (0.0, 0.0, 1.0)
    vb = d5 * d2 - d1 * d6
    if vb <= 0 and d2 >= 0 and d6 <= 0:
        w = d2 / (d2 - d6)
        return _add(a, _scale(ac, w)), (1 - w, 0.0, w)
    va = d3 * d6 - d5 * d4
    if va <= 0 and (d4 - d3) >= 0 and (d5 - d6) >= 0:
        w = (d4 - d3) / ((d4 - d3) + (d5 - d6))
        return _add(b, _scale(_sub(c, b), w)), (0.0, 1 - w, w)
    denom = 1.0 / (va + vb + vc)
    v, w = vb * denom, vc * denom
    return _add(a, _add(_scale(ab, v), _scale(ac, w))), (1 - v - w, v, w)


class Surface:
    """A card's faces, found by a grid."""

    def __init__(self, faces: list[Face]) -> None:
        self.faces = faces
        self._cells: dict[tuple[int, int, int], list[int]] = defaultdict(list)
        reach = STEP * 2
        for number, face in enumerate(faces):
            low = [min(c[k] for c in face.corners) - reach for k in range(3)]
            high = [max(c[k] for c in face.corners) + reach for k in range(3)]
            for x in range(math.floor(low[0] / FIND_CELL), math.floor(high[0] / FIND_CELL) + 1):
                for y in range(math.floor(low[1] / FIND_CELL), math.floor(high[1] / FIND_CELL) + 1):
                    for z in range(math.floor(low[2] / FIND_CELL), math.floor(high[2] / FIND_CELL) + 1):
                        self._cells[x, y, z].append(number)

    def nearest(self, p):
        """The card's point nearest p within a cell's reach: (point, face, weights), or None."""
        key = tuple(math.floor(v / FIND_CELL) for v in p)
        best, found = math.inf, None
        for number in self._cells.get(key, ()):
            face = self.faces[number]
            q, weights = _closest(p, *face.corners)
            d = _dot(_sub(p, q), _sub(p, q))
            if d < best:
                best, found = d, (q, number, weights)
        return found

    def area(self, number: int) -> float:
        a, b, c = self.faces[number].corners
        return _length(_cross(_sub(b, a), _sub(c, a))) / 2

    def color(self, number: int, weights) -> tuple[float, float, float]:
        colors = self.faces[number].colors
        return tuple(sum(w * c[k] for w, c in zip(weights, colors, strict=True)) for k in range(3))


@dataclass
class _Node:
    point: tuple[float, float, float]
    normal: tuple[float, float, float]
    color: tuple[float, float, float]
    # 0 on the wall, rising to 1 along a hanging run.
    hang: float


def _turned(v, normal, angle: float):
    """v turned by angle about normal (v across the normal)."""
    other = _cross(normal, v)
    return _add(_scale(v, math.cos(angle)), _scale(other, math.sin(angle)))


class _Grower:
    def __init__(self, surface: Surface, pick: random.Random) -> None:
        self.surface = surface
        self.pick = pick
        self.stems: list[list[_Node]] = []

    def _random_tangent(self, normal):
        while True:
            v = (self.pick.uniform(-1, 1), self.pick.uniform(-1, 1), self.pick.uniform(-1, 1))
            if 0.05 < _dot(v, v) <= 1:
                t = _tangent(v, normal)
                if t:
                    return t

    def grow(self, start: _Node, heading, depth: int, steps: int) -> None:
        stem = [start]
        node = start
        for step in range(steps):
            up = _tangent((0.0, 1.0, 0.0), node.normal) or (0.0, 0.0, 0.0)
            want = _add(_add(_scale(heading, KEEP), _scale(up, CLIMB[depth])),
                        _scale(self._random_tangent(node.normal), WANDER))
            want = _tangent(want, node.normal) or heading
            target = _add(node.point, _scale(want, STEP))
            found = self.surface.nearest(target)
            if found is None or _length(_sub(found[0], target)) > OFF_CARD * STEP:
                if want[1] > 0.3 and self.pick.random() < HANG_CHANCE:
                    self._hang(stem, node, want)
                elif self.pick.random() < OVERRUN_CHANCE:
                    self._overrun(stem, node, want)
                break
            point, number, weights = found
            normal = self.surface.faces[number].normal
            heading = _tangent(_sub(point, node.point), normal) or _tangent(want, normal) or want
            node = _Node(point, normal, self.surface.color(number, weights), 0.0)
            stem.append(node)
            if depth + 1 < len(BRANCHING) and step > 2 and self.pick.random() < BRANCHING[depth]:
                side = self.pick.choice((-1, 1)) * self.pick.uniform(math.radians(45), math.radians(95))
                self.grow(node, _turned(heading, normal, side), depth + 1, self.pick.randint(*BRANCH_STEPS))
        if len(stem) > 1:
            self.stems.append(stem)

    def _overrun(self, stem: list[_Node], node: _Node, heading) -> None:
        """A few steps on past the card's edge, in its plane, so the edge is ragged."""
        point = node.point
        for _ in range(self.pick.randint(*OVERRUN_STEPS)):
            heading = _tangent(_add(heading, _scale(self._random_tangent(node.normal), WANDER)), node.normal) or heading
            point = _add(point, _scale(heading, STEP))
            stem.append(_Node(point, node.normal, node.color, 0.0))

    def _hang(self, stem: list[_Node], node: _Node, heading) -> None:
        """Over the edge and down, swinging freer the longer it hangs."""
        count = self.pick.randint(*HANG_STEPS)
        way = _unit(_add(_scale(heading, 0.5), _scale(node.normal, 1.0)))
        point = node.point
        for k in range(count):
            way = _unit(_add(_scale(way, 0.7), (self.pick.uniform(-0.2, 0.2), -0.6, self.pick.uniform(-0.2, 0.2))))
            point = _add(point, _scale(way, STEP))
            stem.append(_Node(point, node.normal, node.color, (k + 1) / count))


def _instances(stems: list[list[_Node]], pick: random.Random) -> list[Instance]:
    out: list[Instance] = []
    for whole in stems:
        side = pick.choice((-1, 1))
        # A segment every LEAF_EVERY steps, and the stem's last step its own.
        stem = whole[::LEAF_EVERY] + ([whole[-1]] if (len(whole) - 1) % LEAF_EVERY else [])
        count = len(stem)
        if count < 2:
            continue
        for k, (a, b) in enumerate(zip(stem, stem[1:])):
            along = _sub(b.point, a.point)
            length = _length(along)
            if length < _EPS:
                continue
            axis = _scale(along, 1 / length)
            width = STEM_WIDTH[0] + (STEM_WIDTH[1] - STEM_WIDTH[0]) * k / (count - 1)
            side = -side
            normal = b.normal
            across = _unit(_cross(normal, axis))
            down = _tangent((0.0, -1.0, 0.0), normal) or axis
            tip = _add(_add(_scale(across, side * pick.uniform(0.3, 1.0)), _scale(down, pick.uniform(0.2, 1.0) * DROOP)),
                       _add(_scale(normal, pick.uniform(0.3, 1.0) * STAND_OUT),
                            (pick.uniform(-0.45, 0.45), pick.uniform(-0.45, 0.45), pick.uniform(-0.45, 0.45))))
            tip = _unit(tip)
            # The blade faces out of the wall, turned about its own midrib a little.
            facing = _tangent(_add(normal, _scale(across, pick.uniform(-0.4, 0.4))), tip) or normal
            young = min(1.0, (count - 1 - k) / TIP_SEGMENTS)
            leaf = pick.uniform(*LEAF_LENGTH) * (0.45 + 0.55 * young)
            out.append(Instance(a.point, length, axis, width, a.normal, leaf, tip, pick.uniform(*LEAF_WIDTH),
                                facing, pick.uniform(0.5, 1.0), b.color, pick.uniform(0, 2 * math.pi),
                                (a.hang, b.hang), pick.uniform(*LEAF_BRIGHTNESS), pick.random()))
    return out


# --- Hanging stems ------------------------------------------------------------------------------

# The stems the moss cards paint hanging under the ledges (vines.hanging_stems), as stem steps and
# leaves that swing from the moss down: their width at the top and the tip (world units; the
# painted width, leaves and all, is wider), and their leaves' length, smaller and yellower than the
# ivy's in every style but Ivy, where they are the ivy's own and the stems hang longer.
HANG_WIDTH = (1.8, 0.9)
HANG_LEAF = {"stems": (2.5, 4.5), "ivy": LEAF_LENGTH}
HANG_HUE = {"stems": (0.0, 0.3), "ivy": (0.0, 1.0)}
HANG_LONGER = {"stems": (1.0, 1.0), "ivy": (1.2, 1.6)}
# Ivy: another strand beside each stem this far to one side, this share of its length.
HANG_BESIDE = (3.0, 6.0)
HANG_BESIDE_SHARE = (0.4, 0.8)
# The last steps of a stem curl out and up into a hook, by this angle at its tip.
HOOK_STEPS = 3
HOOK = math.radians(110)


def _resampled(points, step: float):
    """The polyline's points every `step` along it, the first kept."""
    out = [points[0]]
    left = step
    for a, b in itertools.pairwise(points):
        span = _length(_sub(b, a))
        at = 0.0
        while span - at >= left:
            at += left
            out.append(_add(a, _scale(_sub(b, a), at / span)))
            left = step
        left -= span - at
    return out


def hang(stems, seed: str, kind: str) -> list[Instance]:
    """The stems hanging from the moss (vines.HangingStem) as instances, `kind` "stems" for every
    style but Ivy and "ivy" for Ivy."""
    pick = random.Random(seed)
    out: list[Instance] = []
    for stem in stems:
        runs = [list(stem.points)]
        if kind == "ivy":
            side = _unit(_cross((0.0, 1.0, 0.0), stem.out)) if _length(stem.out) > _EPS else (1.0, 0.0, 0.0)
            shift = _scale(side, pick.choice((-1, 1)) * pick.uniform(*HANG_BESIDE))
            share = pick.uniform(*HANG_BESIDE_SHARE)
            runs.append([_add(p, shift) for p in stem.points[:max(2, round(len(stem.points) * share))]])
        for run in runs:
            points = _resampled(run, STEP)
            longer = pick.uniform(*HANG_LONGER[kind])
            extra = round((len(points) - 1) * (longer - 1))
            for _ in range(extra):
                points.append(_add(points[-1], (pick.uniform(-0.4, 0.4), -STEP, pick.uniform(-0.4, 0.4))))
            if len(points) < 2:
                continue
            # The hook: the last steps turned out of the wall and up.
            curl = pick.choice((-1, 1))
            side = _unit(_cross((0.0, 1.0, 0.0), stem.out)) if _length(stem.out) > _EPS else (1.0, 0.0, 0.0)
            turn = _unit(_add(stem.out, _scale(side, 0.6 * curl)))
            for k in range(max(1, len(points) - HOOK_STEPS), len(points)):
                share = (k - (len(points) - HOOK_STEPS - 1)) / HOOK_STEPS
                angle = HOOK * share
                way = _add(_scale((0.0, -1.0, 0.0), math.cos(angle)), _scale(turn, math.sin(angle)))
                points[k] = _add(points[k - 1], _scale(way, STEP * (1 - 0.3 * share)))
            nodes = [_Node(p, stem.out, tuple(stem.color[:3]), k / (len(points) - 1)) for k, p in enumerate(points)]
            out += _hung_instances(nodes, pick, kind)
    return out


def _hung_instances(nodes: list[_Node], pick: random.Random, kind: str) -> list[Instance]:
    out = []
    count = len(nodes)
    side = pick.choice((-1, 1))
    hue = pick.uniform(*HANG_HUE[kind])
    for k, (a, b) in enumerate(itertools.pairwise(nodes)):
        along = _sub(b.point, a.point)
        length = _length(along)
        if length < _EPS:
            continue
        axis = _scale(along, 1 / length)
        width = HANG_WIDTH[0] + (HANG_WIDTH[1] - HANG_WIDTH[0]) * k / max(1, count - 2)
        side = -side
        normal = a.normal if _length(a.normal) > _EPS else (0.0, 0.0, 1.0)
        across = _tangent(_cross(normal, axis), axis) or _tangent((1.0, 0.0, 0.0), axis) or (0.0, 0.0, 1.0)
        tip = _unit(_add(_add(_scale(across, side * pick.uniform(0.5, 1.0)), (0.0, -pick.uniform(0.3, 0.9), 0.0)),
                         _add(_scale(normal, pick.uniform(0.1, 0.6)),
                              (pick.uniform(-0.3, 0.3), pick.uniform(-0.3, 0.3), pick.uniform(-0.3, 0.3)))))
        facing = _tangent(_add(normal, _scale(across, pick.uniform(-0.5, 0.5))), tip) or normal
        young = min(1.0, (count - 2 - k) / TIP_STEPS)
        leaf = pick.uniform(*HANG_LEAF[kind]) * (0.45 + 0.55 * young)
        out.append(Instance(a.point, length, axis, width, normal, leaf, tip, pick.uniform(*LEAF_WIDTH), facing,
                            pick.uniform(0.6, 1.0), b.color, pick.uniform(0, 2 * math.pi), (a.hang, b.hang),
                            pick.uniform(*LEAF_BRIGHTNESS), hue))
    return out


def grow(faces: list[Face], seed: str) -> list[Instance]:
    """The ivy over a card's faces."""
    surface = Surface(faces)
    pick = random.Random(seed)
    grower = _Grower(surface, pick)
    areas = [surface.area(n) for n in range(len(faces))]
    seeds = round(sum(areas) / SEED_AREA)
    for number in pick.choices(range(len(faces)), weights=areas, k=seeds):
        b1, b2 = pick.random(), pick.random()
        if b1 + b2 > 1:
            b1, b2 = 1 - b1, 1 - b2
        weights = (1 - b1 - b2, b1, b2)
        face = faces[number]
        point = tuple(sum(w * c[k] for w, c in zip(weights, face.corners, strict=True)) for k in range(3))
        start = _Node(point, face.normal, surface.color(number, weights), 0.0)
        up = _tangent((0.0, 1.0, 0.0), face.normal) or (1.0, 0.0, 0.0)
        heading = _turned(up, face.normal, pick.uniform(-0.6, 0.6) + (math.pi if pick.random() < TRAIL_DOWN else 0.0))
        grower.grow(start, heading, 0, pick.randint(*MAIN_STEPS))
    _cover(grower, faces, pick)
    return _instances(grower.stems, pick)


def _sample(face: Face, pick: random.Random):
    """A point spread evenly over `face`, with its barycentric weights."""
    b1, b2 = pick.random(), pick.random()
    if b1 + b2 > 1:
        b1, b2 = 1 - b1, 1 - b2
    weights = (1 - b1 - b2, b1, b2)
    return tuple(sum(w * c[k] for w, c in zip(weights, face.corners, strict=True)) for k in range(3)), weights


def _cover(grower: _Grower, faces: list[Face], pick: random.Random) -> None:
    """Stems seeded where the card is still bare (COVER_REACH, COVER_SPACING, COVER_BARE)."""
    surface = grower.surface
    points = []
    for number, face in enumerate(faces):
        for _ in range(max(1, round(surface.area(number) / COVER_SPACING ** 2))):
            points.append((number, *_sample(face, pick)))
    cell = COVER_REACH

    def key_of(point) -> tuple[int, int, int]:
        return (math.floor(point[0] / cell), math.floor(point[1] / cell), math.floor(point[2] / cell))

    def around(key):
        return ((key[0] + dx, key[1] + dy, key[2] + dz) for dx in (-1, 0, 1) for dy in (-1, 0, 1) for dz in (-1, 0, 1))

    # A point is covered when a node lies within COVER_REACH of it; a cell is that reach, so only
    # its own and the neighbouring cells' nodes can.
    near: dict[tuple[int, int, int], list] = defaultdict(list)
    for stem in grower.stems:
        for node in stem:
            near[key_of(node.point)].append(node.point)
    first = [p for p in points
             if not any(_length(_sub(other, p[1])) <= COVER_REACH
                        for other_cell in around(key_of(p[1])) for other in near.get(other_cell, ()))]
    # The bare points by cell; only a new stem's nodes can cover one more.
    waiting: dict[tuple[int, int, int], list[int]] = defaultdict(list)
    for index, p in enumerate(first):
        waiting[key_of(p[1])].append(index)
    gone: set[int] = set()
    bare = list(range(len(first)))
    counted = len(grower.stems)
    while len(bare) > COVER_BARE * len(points):
        index = bare.pop(pick.randrange(len(bare)))
        gone.add(index)
        number, point, weights = first[index]
        face = faces[number]
        start = _Node(point, face.normal, surface.color(number, weights), 0.0)
        up = _tangent((0.0, 1.0, 0.0), face.normal) or (1.0, 0.0, 0.0)
        heading = _turned(up, face.normal, pick.uniform(-math.pi, math.pi))
        # A seed nothing grows from (an edge its stem leaves at once) is dropped from the bare
        # points with the rest.
        grower.grow(start, heading, 0, pick.randint(*BRANCH_STEPS))
        for stem in grower.stems[counted:]:
            for node in stem:
                for other_cell in around(key_of(node.point)):
                    for other in waiting.get(other_cell, ()):
                        if other not in gone and _length(_sub(node.point, first[other][1])) <= COVER_REACH:
                            gone.add(other)
        counted = len(grower.stems)
        bare = [i for i in bare if i not in gone]


# --- The cards ---------------------------------------------------------------------------------

# A card's group of faces whose texture coordinates span less than this of the texture both ways is
# a sprite beside the vine art (a floor plant): no ivy.
SPRITE_SPAN = 0.5
_SAME_POINT = 0.05


def _key(point) -> tuple[int, ...]:
    return tuple(round(v / _SAME_POINT) for v in point)


def _groups(positions, triangles) -> list[list[int]]:
    """The triangles in groups joined by shared corners."""
    parent = list(range(len(triangles)))

    def root(x: int) -> int:
        while parent[x] != x:
            parent[x] = parent[parent[x]]
            x = parent[x]
        return x

    by_point: dict[tuple[int, ...], list[int]] = defaultdict(list)
    for number, corners in enumerate(triangles):
        for i in corners:
            by_point[_key(positions[i])].append(number)
    for numbers in by_point.values():
        for number in numbers[1:]:
            parent[root(number)] = root(numbers[0])
    groups: dict[int, list[int]] = defaultdict(list)
    for number in range(len(triangles)):
        groups[root(number)].append(number)
    return list(groups.values())


def cards(data: bytes, pattern: str, regions: str | None = None) -> list[list[Face]]:
    """A room's climbable cards: the faces of the meshes whose texture matches `pattern`, each
    group of joined faces one card, sprites left out but on a climbable patch of an opaque card
    (a texture `regions` names, vines.region_rooms)."""
    models = zsi.Room.parse(data).models()
    if not models:
        return []
    model = cmb.Cmb.parse(data[models[0]:])
    out = []
    for mesh in model.meshes:
        slot = model.materials[mesh.material][0]
        if slot < 0 or not re.search(pattern, model.textures[slot].name):
            continue
        shape = model.shapes[mesh.shape]
        positions = model.vertices(shape, "position")
        normals = model.vertices(shape, "normal")
        colors = ground_blend._per_vertex(model, shape, "color", 4)
        coordinates = model.vertices(shape, "tex0")
        triangles = ground_uv.triangles(model, shape)
        for group in _groups(positions, triangles):
            uv = [coordinates[i] for number in group for i in triangles[number]]
            if not (regions and re.search(regions, model.textures[slot].name)) and \
                    all(max(t[k] for t in uv) - min(t[k] for t in uv) < SPRITE_SPAN for k in range(2)):
                continue
            faces = []
            for number in group:
                a, b, c = triangles[number]
                corners = (tuple(positions[a]), tuple(positions[b]), tuple(positions[c]))
                face = _cross(_sub(corners[1], corners[0]), _sub(corners[2], corners[0]))
                if _length(face) < _EPS:
                    continue
                face = _unit(face)
                if normals is not None:
                    given = _add(_add(normals[a], normals[b]), normals[c])
                    if _dot(face, given) < 0:
                        face = _scale(face, -1)
                faces.append(Face(corners, face, tuple(tuple(colors[i][:3]) for i in (a, b, c))))
            if faces:
                out.append(faces)
    return out


# --- The art -----------------------------------------------------------------------------------

# The ivy's texture: a leaf with its stalk at the top's middle and its tip at the bottom, in the
# image's left LEAF_SHARE; a stem's bark down the strip from STEM_STRIP[0] to [1] of the width.
LEAF_SHARE = 0.75
STEM_STRIP = (0.8, 0.95)
# One side of the leaf's outline from its stalk to its tip: (across, along), both of the leaf's length.
_OUTLINE = ((0.0, 0.08), (0.06, 0.03), (0.14, 0.015), (0.23, 0.04), (0.31, 0.11), (0.355, 0.21), (0.37, 0.33),
            (0.36, 0.45), (0.32, 0.58), (0.26, 0.7), (0.18, 0.81), (0.09, 0.9), (0.03, 0.96), (0.0, 1.0))
# Side veins: where each leaves the midrib (along) and where it ends (across, along).
_VEINS = ((0.14, 0.27, 0.24), (0.26, 0.31, 0.42), (0.4, 0.29, 0.58), (0.55, 0.22, 0.72), (0.7, 0.13, 0.85))
_LEAF_DARK = (36, 60, 24)
_LEAF_LIGHT = (70, 96, 40)
_VEIN = (104, 124, 68)
_RIM = (32, 58, 18)
_STEM = (92, 74, 44)
_STEM_LIGHT = (128, 108, 66)


def _smooth(points, rounds: int = 3):
    """Chaikin's corner cutting, the ends kept."""
    for _ in range(rounds):
        out = [points[0]]
        for a, b in itertools.pairwise(points):
            out += [(0.75 * a[0] + 0.25 * b[0], 0.75 * a[1] + 0.25 * b[1]),
                    (0.25 * a[0] + 0.75 * b[0], 0.25 * a[1] + 0.75 * b[1])]
        out.append(points[-1])
        points = out
    return points


def texture(size: int):
    """The ivy's texture, size by size, RGBA (PIL)."""
    from PIL import Image, ImageChops, ImageDraw, ImageFilter

    big = size * 4
    width = big * LEAF_SHARE
    half = _smooth(list(_OUTLINE))
    outline = [(width / 2 + x * big, y * big) for x, y in half] + \
              [(width / 2 - x * big, y * big) for x, y in reversed(half)]
    shape = Image.new("L", (big, big), 0)
    ImageDraw.Draw(shape).polygon(outline, fill=255)
    # Darker at the stalk and the rim, lighter toward the middle of each half.
    shade = Image.new("L", (big, big), 0)
    draw = ImageDraw.Draw(shade)
    for k in range(24, 0, -1):
        grow = k / 24
        draw.polygon([(width / 2 + (px - width / 2) * grow, big * (0.45 + (py / big - 0.45) * grow)) for px, py in outline],
                     fill=round(255 * (1 - grow) ** 0.6))
    shade = shade.filter(ImageFilter.GaussianBlur(big / 40))
    color = Image.composite(Image.new("RGB", (big, big), _LEAF_LIGHT), Image.new("RGB", (big, big), _LEAF_DARK), shade)
    # Mottling.
    pick = random.Random(7)
    noise = Image.new("L", (size // 4, size // 4))
    noise.putdata([pick.randrange(256) for _ in range((size // 4) ** 2)])
    noise = noise.resize((big, big), Image.Resampling.BICUBIC).filter(ImageFilter.GaussianBlur(big / 64))
    color = Image.blend(color, ImageChops.multiply(color, Image.merge("RGB", [noise.point(lambda v: 150 + v * 2 // 5)] * 3)), 0.6)
    veins = Image.new("L", (big, big), 0)
    draw = ImageDraw.Draw(veins)
    line = max(2, big // 90)
    draw.line([(width / 2, big * 0.07), (width / 2, big * 0.96)], fill=255, width=line * 2)
    for start, across, along in _VEINS:
        for sign in (-1, 1):
            points = _smooth([(width / 2, start * big),
                              (width / 2 + sign * across * 0.55 * big, (start + along) / 2 * big + 0.02 * big),
                              (width / 2 + sign * across * big, along * big)], 2)
            draw.line(points, fill=200, width=line)
    veins = veins.filter(ImageFilter.GaussianBlur(line * 0.6))
    color = Image.composite(Image.new("RGB", (big, big), _VEIN), color, veins.point(lambda v: v * 9 // 20))
    rim = ImageChops.subtract(shape, shape.filter(ImageFilter.MinFilter(line * 2 + 1)))
    color = Image.composite(Image.new("RGB", (big, big), _RIM), color, rim.filter(ImageFilter.GaussianBlur(line)))
    out = color.convert("RGBA")
    out.putalpha(shape)
    # The stem's bark.
    left, right = round(STEM_STRIP[0] * big), round(STEM_STRIP[1] * big)
    bark = Image.new("L", (right - left, big))
    bark.putdata([round(255 * math.sin(math.pi * (x + 0.5) / (right - left)) ** 0.7)
                  for _ in range(big) for x in range(right - left)])
    stem = Image.composite(Image.new("RGB", bark.size, _STEM_LIGHT), Image.new("RGB", bark.size, _STEM), bark)
    out.paste(stem.convert("RGBA"), (left, 0))
    return out.resize((size, size), Image.Resampling.LANCZOS)


# --- The files ---------------------------------------------------------------------------------

MARKER_PATH = "ivy/marker.cmb"
# The marker's texture in the guest, and the pack's copy of it.
GUEST_SIZE = 128
PACK_SIZE = 512
# The marker's leaf: rows from stalk to tip and columns across; its stem step: two crossed strips
# (z 1 across the wall, z 2 out of it).
LEAF_ROWS = (0.0, 0.45, 1.0)
LEAF_COLUMNS = (-0.5, 0.0, 0.5)
# A table's cell side, in world units (lawn.CELL's grid).
CELL = 128.0
_HEAD = struct.Struct("<IHHfff")


def _template(rooms: dict[str, bytes], pattern: str) -> tuple[cmb.Cmb, int] | None:
    """The first room's model with a climbable card and that card's mesh."""
    for _, data in sorted(rooms.items()):
        models = zsi.Room.parse(data).models()
        if not models:
            continue
        model = cmb.Cmb.parse(data[models[0]:])
        for number, mesh in enumerate(model.meshes):
            slot = model.materials[mesh.material][0]
            if slot >= 0 and re.search(pattern, model.textures[slot].name) and \
                    model.textures[slot].format == etc1.ETC1A4:
                return model, number
    return None


def _guest_texture() -> bytes:
    image = texture(GUEST_SIZE)
    return etc1.encode(image, GUEST_SIZE, GUEST_SIZE, True)


def marker(model: cmb.Cmb, number: int) -> bytes:
    """The marker in the card's material, both sides drawn, wearing the ivy's texture."""
    mesh = model.meshes[number]
    record = bytearray(model.material_entry(mesh.material))
    record[cmb.MATERIAL_CULL] = cmb.CULL_NONE
    arrays = set(model.arrays(model.shapes[mesh.shape]))
    vertices: dict[str, list[tuple[float, ...]]] = {name: [] for name in arrays}
    indices: list[int] = []

    def vertex(x: float, y: float, part: float, u: float) -> None:
        vertices["position"].append((x, y, part))
        if "normal" in vertices:
            vertices["normal"].append((0.0, 0.0, 1.0))
        if "color" in vertices:
            vertices["color"].append((1.0, 1.0, 1.0, 1.0))
        vertices["tex0"].append((u, 1.0 - y))

    for y in LEAF_ROWS:
        for x in LEAF_COLUMNS:
            vertex(x, y, 0.0, (x + 0.5) * LEAF_SHARE)
    for row in range(len(LEAF_ROWS) - 1):
        for column in range(len(LEAF_COLUMNS) - 1):
            a = row * len(LEAF_COLUMNS) + column
            b = a + len(LEAF_COLUMNS)
            indices += [a, b, b + 1, a, b + 1, a + 1]
    for part in (1.0, 2.0):
        first = len(vertices["position"])
        for y in (0.0, 1.0):
            for x in (-0.5, 0.5):
                vertex(x, y, part, STEM_STRIP[0] + (x + 0.5) * (STEM_STRIP[1] - STEM_STRIP[0]))
        indices += [first, first + 2, first + 3, first, first + 3, first + 1]
    alone = cmb.Cmb.parse(model.alone([(number, bytes(record), vertices, indices)]))
    return alone.with_image(0, GUEST_SIZE, GUEST_SIZE, 1, _guest_texture())


def pack_images(new_hash: bool) -> dict[str, bytes]:
    """The pack's copy of the marker's texture, by its file name."""
    import io

    data = _guest_texture()
    out = io.BytesIO()
    texture(PACK_SIZE).save(out, "PNG")
    image = pica_texture.decode(data, GUEST_SIZE, GUEST_SIZE, pica_texture.ETC1A4)
    return {pica_texture.pack_name(image, data, pica_texture.ETC1A4, new_hash): out.getvalue()}


# The pack's variant whose images hide the painted vines under the ivy (app/src/vine_host.hpp's
# kIvyTextureVariant).
VARIANT = "vines-ivy"


def card_images(rooms: dict[str, bytes], pattern: str, regions: str | None,
                plain: dict[str, str | dict] | None, pack: TexturePack | None) -> dict[str, bytes]:
    """Pack images, by file name, that hide the painting under the ivy, so only the ivy and the
    room behind show: the climbing cards (`pattern`) cleared to nothing, their sprites kept
    (vine_walls.cleared_images); the opaque cards'
    climbable patches (`regions`, vines.region_rooms' cut rooms) painted over with the plain wall
    beside them, the texture `plain` names for each (vine_walls.region_wall): its name, or a table
    of its "texture" and the texel "boxes" of it that carry on the walls at the patch's sides, laid
    top to bottom."""
    import io

    if pack is None:
        return {}
    out = vine_walls.cleared_images(rooms, pattern, pack)
    if not regions:
        return out
    boxes = vine_walls.region_boxes(rooms, regions)
    for name, (texture, first, game) in vine_walls.textures(rooms, regions).items():
        painting = pack.replacement(game, first, texture.format)
        if painting is None or name not in boxes:
            continue
        if name not in (plain or {}):
            raise RuntimeError(f"{name}: a climbable patch with no plain wall named (the vines' \"region_walls\")")
        named = plain[name]
        wall_name, wall_boxes = (named, None) if isinstance(named, str) else (named["texture"], named["boxes"])
        walls = vine_walls.textures(rooms, f"^{re.escape(wall_name)}$")
        if wall_name not in walls:
            raise RuntimeError(f"{name}: its plain wall {wall_name} is in none of its rooms")
        wall_texture, wall_first, wall_game = walls[wall_name]
        wall = pack.replacement(wall_game, wall_first, wall_texture.format) or wall_game
        if wall_boxes:
            wall = vine_walls.stacked(wall, (wall_texture.width, wall_texture.height), wall_boxes)
        png = io.BytesIO()
        vine_walls.region_wall(painting, (texture.width, texture.height), boxes[name], wall).save(png, "PNG")
        out[pack.name(game, first, texture.format)] = png.getvalue()
    return out


def table(found: list[Instance]) -> bytes:
    """A scene's table of its ivy, by the cells of a grid on x and z."""
    low_x = min(i.origin[0] for i in found)
    low_z = min(i.origin[2] for i in found)
    columns = int((max(i.origin[0] for i in found) - low_x) // CELL) + 1
    rows = int((max(i.origin[2] for i in found) - low_z) // CELL) + 1

    def cell(i: Instance) -> int:
        return int((i.origin[2] - low_z) // CELL) * columns + int((i.origin[0] - low_x) // CELL)

    ordered = sorted(found, key=cell)
    starts = [0] * (columns * rows + 1)
    for i in ordered:
        starts[cell(i) + 1] += 1
    for k in range(1, len(starts)):
        starts[k] += starts[k - 1]
    out = bytearray(_HEAD.pack(len(ordered), columns, rows, low_x, low_z, CELL))
    out += struct.pack(f"<{len(starts)}I", *starts)
    for i in ordered:
        out += pack(i)
    return bytes(out)


def _room(room: tuple[str, bytes], pattern: str, hanging: str | None, regions: str | None
          ) -> tuple[list[list[Face]], list[Instance], list[Instance]]:
    """A room's climbable cards, its hanging stems as ivy, and its hanging stems alone."""
    path, data = room
    found = cards(data, pattern, regions)
    stems = vines.hanging_stems(data, hanging) if hanging else None
    if not stems:
        return found, [], []
    return found, hang(stems, f"{path}:ivy", "ivy"), hang(stems, f"{path}:stems", "stems")


def _grown(card: tuple[list[Face], str]) -> list[Instance]:
    return grow(*card)


def _area(faces: list[Face]) -> float:
    return sum(_length(_cross(_sub(b, a), _sub(c, a))) for a, b, c in (face.corners for face in faces))


def files_later(rooms: dict[str, bytes], pattern: str, hanging: str | None, ids: dict[str, int],
                regions: str | None = None
                ) -> Callable[[], tuple[dict[str, bytes], set[int], set[int], list[str]]]:
    """files() with the cards' growing begun now (cores.each_later), the largest cards first, so it
    runs beside the install's other rooms; the returned call finishes it."""
    ordered = sorted(rooms.items())
    found = cores.each(_room, ordered, pattern, hanging, regions)
    # Each card grows on its own: a room's cards are seeded apart.
    cards_ = [(faces, f"{path}:{number}") for (path, _), (room_cards, _, _) in zip(ordered, found, strict=True)
              for number, faces in enumerate(room_cards)]
    largest = sorted(range(len(cards_)), key=lambda i: -_area(cards_[i][0]))
    growing = cores.each_later(_grown, [cards_[i] for i in largest])

    def finish() -> tuple[dict[str, bytes], set[int], set[int], list[str]]:
        by_place = dict(zip(largest, growing(), strict=True))
        return _files(rooms, pattern, ids, ordered, found, iter(by_place[i] for i in range(len(cards_))))
    return finish


def files(rooms: dict[str, bytes], pattern: str, hanging: str | None, ids: dict[str, int],
          regions: str | None = None) -> tuple[dict[str, bytes], set[int], set[int], list[str]]:
    """The romfs files of the ivy over the rooms' climbable cards (textures named by `pattern`) and
    of the stems hanging from their moss cards (`hanging`, vines.hanging_stems), by path; the scene
    ids with ivy and those with hanging stems; and a line for each. `ids` are the scene ids by scene
    file. A scene's ivy table (`ivy/<id>.bin`, the Ivy choice) holds its ivy and its stems as ivy;
    its stems table (`ivy/hang/<id>.bin`, every other choice) its stems alone."""
    return files_later(rooms, pattern, hanging, ids, regions)()


def _files(rooms: dict[str, bytes], pattern: str, ids: dict[str, int], ordered: list, found: list,
           grown) -> tuple[dict[str, bytes], set[int], set[int], list[str]]:
    by_scene: dict[str, list[Instance]] = {}
    stems_by_scene: dict[str, list[Instance]] = {}
    for (path, _), (room_cards, as_ivy, hung) in zip(ordered, found, strict=True):
        scene = stairs.scene_of(path)
        # A room with a card has its scene's table even when nothing grew on it.
        if room_cards or as_ivy:
            by_scene.setdefault(scene, []).extend([instance for _ in room_cards for instance in next(grown)] + as_ivy)
        if hung:
            stems_by_scene.setdefault(scene, []).extend(hung)
    template = _template(rooms, pattern)
    if not by_scene or template is None:
        return {}, set(), set(), []
    out = {MARKER_PATH: marker(*template)}
    lines = []
    for scene in by_scene:
        if scene not in ids:
            raise RuntimeError(f"{scene}: not in the game's scene table")
    ordered = [(folder, scene, instances)
               for folder, tables in (("ivy", by_scene), ("ivy/hang", stems_by_scene))
               for scene, instances in sorted(tables.items())]
    made = cores.each(table, [instances for _, _, instances in ordered])
    for (folder, scene, instances), data in zip(ordered, made, strict=True):
        out[f"{folder}/{ids[scene]}.bin"] = data
        leaves = sum(i.leaf_length > 0 for i in instances)
        lines.append(f"{folder}, {scene} (scene {ids[scene]}): {len(instances)} stem steps, {leaves} leaves, "
                     f"{len(data)} bytes")
    return out, {ids[scene] for scene in by_scene}, {ids[scene] for scene in stems_by_scene}, lines
