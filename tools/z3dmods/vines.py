"""Vine cards stood out as 3D vines, at install.

The remakes paint vines on flat alpha-tested cards: the Deku Tree's climbable vine walls
(`dg01_tuta_01*`, a tangle of woody stems laid over the bark) and the moss with leafy stems hanging
under its ledges (`dg01_tuta_02*`). Each card of a texture the set names becomes geometry that
follows the painted strands: the texture's opaque texels are thinned to their centre lines
(`strands`), each line carrying the strand's half width, and every line is laid back onto the card's
triangles through their texture coordinates, so a strand sits where the card painted it.

- Climbing walls ("climb"): every strand is a tube standing off the wall by its own radius plus a
  bulge that wanders over the wall, wearing the strand's own texels across its width and the card's
  vertex colours, darker on the side that faces the wall; the card's texture is cleared under the
  tubes (`Cleared`). The wall's collision is the scene's and stays as it was. No set uses it yet: a
  wall whose painted vines overlap into one opaque web thins to that web's middle, not to its vines
  (docs/plans/3d-vegetation.md, "Vines in the Deku Tree").
- Hanging stems ("hang"): the card keeps its moss down to the row where the stems begin; below it,
  each stem is two crossed ribbons of its painted width (one in the card's plane, one across it),
  alpha-tested like the card, so the leaves stand out from the side too, and each stem swings out of
  the card's plane as it hangs. No set uses it: in play they read as the same flat stems, dimmer.
- Hanging stems drawn by the app ("stems"): the card is cut at the moss as for "hang" and gets no
  geometry here; each painted stem below the cut is traced down the texture and placed under the
  cut in the world (`hanging_stems`), and ivy.py hangs it as a 3D stem the app's renderer swings in
  the wind.

Small cards that only use part of the texture (the floor sprites beside the vine art) stay cards.
The geometry is models of its own in culled mesh entries of the room, as the grass blades are
(grass.py), each under the 16-bit vertex and index ranges.
"""

from __future__ import annotations

import io
import math
import re
import struct
from collections import defaultdict
from dataclasses import dataclass
from itertools import pairwise

from PIL import Image, ImageDraw

from z3dmods import cmb, etc1, grass, ground_blend, ground_uv, pica_texture, stairs, zsi
from z3dmods.stairs import _cross, _dot, _sub, _unit
from z3dmods.texture_pack import TexturePack

# Alpha the game's alpha test keeps.
OPAQUE = grass.OPAQUE
# A card's component whose texture coordinates span less than this of the texture both ways is a
# sprite: it stays a card.
SPRITE_SPAN = 0.5
# Texels a strand line may stray from the thinned pixels when it is simplified.
SIMPLIFY = 1.0
# Texels from the texture's edge within which a strand's end runs on into the next tile.
BORDER = 2.5
# A strand's half width at the most, against its median.
SWELL = 1.35
# The shortest strand kept, in texels.
SHORTEST = 3.0
# A tube wears this share of its strand's painted width across its front, staying inside the alpha.
TUBE_TEXELS = 0.5
# How far a climbing strand's centre stands off the card: its radius times this, plus a bulge up to
# BULGE times the widest strand's radius, wandering over the wall every WAVE texels.
STAND_OFF = 0.6
BULGE = 0.5
WAVE = 40.0
# The card's texture is cleared this far past a tube's strand's painted half width.
CLEAR = 1.15
# A tube's colour on the side facing the wall, against the card's.
BACK_SHADE = 0.45
# Hanging stems: rows of the texture whose opaque share is at least this are the moss.
MOSS_ROW = 0.5
# Texels the stems reach up into the moss, so they grow out of it.
INTO_MOSS = 6
# A ribbon's half width against the stem's painted half width: past it, so the alpha test cuts
# the leaves' own edges.
RIBBON = 1.25
# How far a stem swings out of the card's plane per texel it hangs below the moss, at the most.
SWING = 0.25
# What the geometry needs of a card's vertices, and what it writes when the card has it.
_NEEDED = {"position", "tex0"}
_ARRAYS = {"position", "normal", "color", "tex0"}
# The culled entry's sphere: the game's own for a whole room (every OoT3D room's one entry). The
# game draws an entry's model moved to the entry's centre (grass.py), so a centre of 0 keeps the
# vines' room positions. Room 0's stems under a sphere just round them (centre 5, 482, 85, radius
# 619) were missing at the entrance (run vines-hang) because they drew 482 units up.
EVERYWHERE = ((0.0, 0.0, 0.0), 10000.0)
# Vertices, and indices, one model may hold: its index buffer's offsets are 16-bit too.
_MOST = 0xFF00
_SAME_POINT = 0.05
_EPSILON = 1e-9


@dataclass(frozen=True)
class Strand:
    """A painted strand's centre line in texels (x right, y down from the top row) and its half
    width at each point."""

    points: tuple[tuple[float, float], ...]
    radii: tuple[float, ...]
    # Whether each end is the strand's own (it tapers), not where it runs off the texture's edge
    # into the next tile.
    tips: tuple[bool, bool] = (True, False)


# --- The texture's strands ---------------------------------------------------------------------

def _mask(alpha: Image.Image) -> list[bytearray]:
    width, height = alpha.size
    data = alpha.tobytes()
    return [bytearray(1 if data[y * width + x] >= OPAQUE else 0 for x in range(width)) for y in range(height)]


def _distance(mask: list[bytearray]) -> list[list[float]]:
    """Each opaque texel's distance to the nearest clear one (3-4 chamfer, in texels)."""
    height, width = len(mask), len(mask[0])
    big = 1 << 20
    d = [[big if mask[y][x] else 0 for x in range(width)] for y in range(height)]
    for y in range(height):
        row = d[y]
        for x in range(width):
            if row[x]:
                best = row[x]
                for dx, dy, cost in ((-1, 0, 3), (-1, -1, 4), (0, -1, 3), (1, -1, 4)):
                    nx, ny = x + dx, y + dy
                    value = d[ny][nx] + cost if 0 <= nx < width and 0 <= ny < height else cost
                    best = min(best, value)
                row[x] = best
    for y in range(height - 1, -1, -1):
        row = d[y]
        for x in range(width - 1, -1, -1):
            if row[x]:
                best = row[x]
                for dx, dy, cost in ((1, 0, 3), (1, 1, 4), (0, 1, 3), (-1, 1, 4)):
                    nx, ny = x + dx, y + dy
                    value = d[ny][nx] + cost if 0 <= nx < width and 0 <= ny < height else cost
                    best = min(best, value)
                row[x] = best
    return [[value / 3 for value in row] for row in d]


def _thinned(mask: list[bytearray]) -> list[bytearray]:
    """Zhang-Suen thinning: the opaque area worn down to lines one texel wide."""
    height, width = len(mask), len(mask[0])
    image = [bytearray(row) for row in mask]
    on = {(x, y) for y in range(height) for x in range(width) if image[y][x]}

    def at(x: int, y: int) -> int:
        return image[y][x] if 0 <= x < width and 0 <= y < height else 0

    changed = True
    while changed:
        changed = False
        for step in (0, 1):
            gone = []
            for x, y in on:
                p = [at(x, y - 1), at(x + 1, y - 1), at(x + 1, y), at(x + 1, y + 1),
                     at(x, y + 1), at(x - 1, y + 1), at(x - 1, y), at(x - 1, y - 1)]
                count = sum(p)
                if not 2 <= count <= 6:
                    continue
                if sum(1 for i in range(8) if not p[i] and p[(i + 1) % 8]) != 1:
                    continue
                if step == 0 and (p[0] * p[2] * p[4] or p[2] * p[4] * p[6]):
                    continue
                if step == 1 and (p[0] * p[2] * p[6] or p[0] * p[4] * p[6]):
                    continue
                gone.append((x, y))
            for x, y in gone:
                image[y][x] = 0
            on.difference_update(gone)
            changed = changed or bool(gone)
    return image


_AROUND = ((1, 0), (1, 1), (0, 1), (-1, 1), (-1, 0), (-1, -1), (0, -1), (1, -1))


def _traced(line: list[bytearray]) -> list[list[tuple[int, int]]]:
    """The thinned lines as paths: from each end first, each step going on as straight as it can,
    so a strand crossing another runs through the crossing; a branch starts at the pixel it leaves."""
    height, width = len(line), len(line[0])
    pixels = {(x, y) for y in range(height) for x in range(width) if line[y][x]}

    def neighbours(p: tuple[int, int]) -> list[tuple[int, int]]:
        return [(p[0] + dx, p[1] + dy) for dx, dy in _AROUND if (p[0] + dx, p[1] + dy) in pixels]

    ends = sorted(p for p in pixels if len(neighbours(p)) == 1)
    visited: set[tuple[int, int]] = set()
    paths = []

    def walk(start: tuple[int, int], before: tuple[int, int] | None) -> list[tuple[int, int]]:
        path = [before, start] if before is not None else [start]
        visited.add(start)
        current = start
        while True:
            options = [n for n in neighbours(current) if n not in visited]
            if not options:
                # Close onto a visited pixel when the path meets one, so the strand joins it.
                if len(path) > 2:
                    joined = [n for n in neighbours(current) if n not in path[-3:]]
                    if joined:
                        path.append(joined[0])
                return path
            if len(path) >= 3:
                hx, hy = current[0] - path[-3][0], current[1] - path[-3][1]
                options.sort(key=lambda n: -((n[0] - current[0]) * hx + (n[1] - current[1]) * hy))
            current = options[0]
            visited.add(current)
            path.append(current)

    for start in ends:
        if start not in visited:
            paths.append(walk(start, None))
    while True:
        # Branches left at junctions, then closed loops.
        starts = sorted(p for p in pixels - visited if any(n in visited for n in neighbours(p)))
        if not starts:
            rest = sorted(pixels - visited)
            if not rest:
                break
            starts = rest[:1]
        start = starts[0]
        before = next((n for n in neighbours(start) if n in visited), None)
        paths.append(walk(start, before))
    return paths


def _simplified(points: list[tuple[float, float]], tolerance: float) -> list[int]:
    """Ramer-Douglas-Peucker: the indices of the points kept."""
    keep = {0, len(points) - 1}
    stack = [(0, len(points) - 1)]
    while stack:
        first, last = stack.pop()
        (ax, ay), (bx, by) = points[first], points[last]
        length = math.hypot(bx - ax, by - ay)
        worst, at = 0.0, -1
        for i in range(first + 1, last):
            px, py = points[i]
            off = (abs((bx - ax) * (ay - py) - (ax - px) * (by - ay)) / length if length > _EPSILON
                   else math.hypot(px - ax, py - ay))
            if off > worst:
                worst, at = off, i
        if worst > tolerance:
            keep.add(at)
            stack.extend(((first, at), (at, last)))
    return sorted(keep)


def strands(image: Image.Image, rows: tuple[int, int] | None = None) -> list[Strand]:
    """The texture's strands from its alpha, the opaque area worn down to its middle, each texel's
    half width its distance to the clear; with `rows`, the opaque texels of those rows (first, end)
    alone. Right for strands that stand apart, such as hanging stems; a tangle whose opaque area is
    one web thins to that web's middle instead, not to its painted strands (docs/plans/3d-vegetation.md)."""
    alpha = image.getchannel("A")
    mask = _mask(alpha)
    width, height = alpha.size
    if rows is not None:
        for y in range(len(mask)):
            if not rows[0] <= y < rows[1]:
                mask[y] = bytearray(len(mask[y]))
    distance = _distance(mask)
    line = mask
    out = []
    for path in _traced(_thinned(line)):
        if len(path) < 2:
            continue
        smooth = []
        for i in range(len(path)):
            window = path[max(0, i - 1):i + 2]
            smooth.append((sum(p[0] for p in window) / len(window) + 0.5, sum(p[1] for p in window) / len(window) + 0.5))
        # The path's ends stay where they are: a branch keeps its joint.
        smooth[0] = (path[0][0] + 0.5, path[0][1] + 0.5)
        smooth[-1] = (path[-1][0] + 0.5, path[-1][1] + 0.5)
        length = sum(math.dist(a, b) for a, b in pairwise(smooth))
        if length < SHORTEST:
            continue
        kept = _simplified(smooth, SIMPLIFY)
        radii = []
        for i in kept:
            x, y = path[i]
            window = path[max(0, i - 2):i + 3]
            radii.append(max(0.75, sum(distance[q[1]][q[0]] for q in window) / len(window)))
        # Where strands cross, the opaque area is wider than either: no strand swells there.
        middle = sorted(radii)[len(radii) // 2]
        radii = [min(r, middle * SWELL) for r in radii]
        line = [smooth[i] for i in kept]
        tips = []
        for end in (0, -1):
            x, y = line[end]
            # A strand that reaches the texture's edge carries on in the next tile: it ends on the edge.
            edge = min((x, 0.0), (width - x, float(width)), key=lambda pair: pair[0])
            edge_y = min((y, 0.0), (height - y, float(height)), key=lambda pair: pair[0])
            if edge[0] <= BORDER:
                line[end] = (edge[1], y)
            elif edge_y[0] <= BORDER:
                line[end] = (x, edge_y[1])
            tips.append(edge[0] > BORDER and edge_y[0] > BORDER)
        out.append(Strand(tuple(line), tuple(radii), (tips[0], tips[1])))
    return out


def moss_end(alpha: Image.Image) -> int:
    """The row where a hanging texture's stems begin: below the lowest row that is mostly moss."""
    mask = _mask(alpha)
    width = len(mask[0])
    full = [y for y, row in enumerate(mask) if sum(row) >= MOSS_ROW * width]
    return (max(full) + 1) if full else 0


# --- Laying the strands on a card --------------------------------------------------------------

@dataclass
class _Corner:
    position: tuple[float, float, float]
    normal: tuple[float, float, float]
    color: tuple[float, ...]
    texel: tuple[float, float]


@dataclass
class _Triangle:
    corners: tuple[_Corner, _Corner, _Corner]
    # d position / d texel (x, y), each a world vector.
    along_x: tuple[float, float, float]
    along_y: tuple[float, float, float]
    face: tuple[float, float, float]
    # The triangle across each edge (corner i to i + 1) that carries the texture on, if any.
    across: list[int | None]


def _triangle(corners: tuple[_Corner, _Corner, _Corner]) -> _Triangle | None:
    a, b, c = corners
    (u1, v1), (u2, v2) = _sub(b.texel, a.texel), _sub(c.texel, a.texel)
    det = u1 * v2 - u2 * v1
    if abs(det) < _EPSILON:
        return None
    e1, e2 = _sub(b.position, a.position), _sub(c.position, a.position)
    along_x = tuple((v2 * p - v1 * q) / det for p, q in zip(e1, e2, strict=True))
    along_y = tuple((-u2 * p + u1 * q) / det for p, q in zip(e1, e2, strict=True))
    return _Triangle(corners, along_x, along_y, _unit(_cross(e1, e2)), [None, None, None])


def _weights(triangle: _Triangle, point: tuple[float, float]) -> tuple[float, float, float]:
    a, b, c = (corner.texel for corner in triangle.corners)
    det = (b[0] - a[0]) * (c[1] - a[1]) - (c[0] - a[0]) * (b[1] - a[1])
    w1 = ((point[0] - a[0]) * (c[1] - a[1]) - (c[0] - a[0]) * (point[1] - a[1])) / det
    w2 = ((b[0] - a[0]) * (point[1] - a[1]) - (point[0] - a[0]) * (b[1] - a[1])) / det
    return 1 - w1 - w2, w1, w2


def _blend(values, weights) -> tuple[float, ...]:
    return tuple(sum(w * v[k] for v, w in zip(values, weights, strict=True)) for k in range(len(values[0])))


def _inside(triangle: _Triangle, point: tuple[float, float]) -> bool:
    return min(_weights(triangle, point)) >= -1e-7


def _exit(triangle: _Triangle, a: tuple[float, float], b: tuple[float, float], after: float):
    """Where the segment a-b leaves the triangle past `after`: (t, edge), or None."""
    best = None
    corners = [corner.texel for corner in triangle.corners]
    for e in range(3):
        p, q = corners[e], corners[(e + 1) % 3]
        d = (b[0] - a[0], b[1] - a[1])
        f = (q[0] - p[0], q[1] - p[1])
        den = d[0] * f[1] - d[1] * f[0]
        if abs(den) < _EPSILON:
            continue
        t = ((p[0] - a[0]) * f[1] - (p[1] - a[1]) * f[0]) / den
        s = ((p[0] - a[0]) * d[1] - (p[1] - a[1]) * d[0]) / den
        if after + 1e-9 < t <= 1 + 1e-9 and -1e-9 <= s <= 1 + 1e-9:
            # Leaving, not entering: b's side of the edge is outside.
            mid = (a[0] + d[0] * (t + 1e-4), a[1] + d[1] * (t + 1e-4))
            if not _inside(triangle, mid) and (best is None or t < best[0]):
                best = (t, e)
    return best


@dataclass
class _Point:
    texel: tuple[float, float]
    radius: float
    position: tuple[float, float, float]
    normal: tuple[float, float, float]
    color: tuple[float, ...]
    # The strand's direction here, in texels and in the world.
    toward: tuple[float, float]
    world: tuple[float, float, float]
    # Whether the strand ends here (it does not where it only leaves the card).
    end: bool


def _unit2(v: tuple[float, float]) -> tuple[float, float]:
    length = math.hypot(*v)
    return (v[0] / length, v[1] / length) if length > _EPSILON else (1.0, 0.0)


def _point(triangle: _Triangle, texel, radius: float, toward, end: bool) -> _Point:
    corners = triangle.corners
    weights = _weights(triangle, texel)
    world = _unit(tuple(toward[0] * p + toward[1] * q for p, q in zip(triangle.along_x, triangle.along_y, strict=True)))
    return _Point(texel, radius, _blend([c.position for c in corners], weights),
                  _unit(_blend([c.normal for c in corners], weights)),
                  _blend([c.color for c in corners], weights), toward, world, end)


# A strand's line turns with the wall where two faces meet at more than this.
_CREASE = math.cos(math.radians(12))


def _chains(made: dict[int, _Triangle], grid, strand: Strand, offset: tuple[float, float]) -> list[list[_Point]]:
    """The strand laid on the card from its tile at `offset`: each stretch that stays on the card,
    walked from triangle to triangle through the edges that carry the texture on."""
    points = [(x + offset[0], y + offset[1]) for x, y in strand.points]
    last = len(points) - 1
    towards = [_unit2(_sub(points[min(i + 1, last)], points[max(i - 1, 0)])) for i in range(len(points))]
    placed: set[tuple[int, int]] = set()
    out = []

    def radius_at(i: int, t: float) -> float:
        return strand.radii[i] + (strand.radii[min(i + 1, last)] - strand.radii[i]) * t

    def step(number: int, i: int, j: int) -> tuple[int | None, list[_Point]]:
        """From point i in triangle `number` to point j (i +- 1): the triangle j lies in (None when
        the line leaves the card) and the points to add on the way (creases, or the card's edge)."""
        a, b = points[i], points[j]
        direction = _unit2(_sub(b, a))
        lo = min(i, j)
        added = []
        t = 0.0
        for _ in range(64):
            triangle = made[number]
            if _inside(triangle, b):
                return number, added
            found = _exit(triangle, a, b, t)
            if found is None:
                return None, added
            t, edge = found
            texel = (a[0] + (b[0] - a[0]) * t, a[1] + (b[1] - a[1]) * t)
            radius = radius_at(lo, t if j > i else 1 - t)
            following = triangle.across[edge]
            if following is None:
                added.append(_point(triangle, texel, radius, direction if j > i else _neg(direction), False))
                return None, added
            if _dot(triangle.face, made[following].face) < _CREASE:
                added.append(_point(triangle, texel, radius, direction if j > i else _neg(direction), False))
            number = following
        return None, added

    for start in range(len(points)):
        for number in grid(points[start]):
            if (start, number) in placed or not _inside(made[number], points[start]):
                continue
            # Back to where this stretch begins.
            i, at = start, number
            head: list[_Point] = []
            while i > 0:
                previous, added = step(at, i, i - 1)
                if previous is None:
                    head = list(reversed([_flip(p) for p in added[-1:]]))
                    break
                i, at = i - 1, previous
            chain = head + [_point(made[at], points[i], strand.radii[i], towards[i],
                                   (i == 0 and strand.tips[0]) or (i == last and strand.tips[1]))]
            placed.add((i, at))
            while i < last:
                following, added = step(at, i, i + 1)
                chain.extend(added)
                if following is None:
                    break
                i, at = i + 1, following
                placed.add((i, at))
                chain.append(_point(made[at], points[i], strand.radii[i], towards[i], i == last and strand.tips[1]))
            if len(chain) >= 2:
                out.append(chain)
    return out


def _neg(v):
    return tuple(-x for x in v)


def _flip(p: _Point) -> _Point:
    return _Point(p.texel, p.radius, p.position, p.normal, p.color, _neg(p.toward), _neg(p.world), p.end)


def _bulge(texel: tuple[float, float]) -> float:
    """A smooth wander between 0 and 1 over the wall."""
    x, y = texel[0] / WAVE, texel[1] / WAVE
    value = (math.sin(x * 2.1 + 1.3) * math.cos(y * 1.7 + 0.4) + math.sin((x + y) * 1.3 + 2.2)
             * 0.6 + math.cos((x - y) * 2.9) * 0.4)
    return min(1.0, max(0.0, 0.5 + value / 4))


class _Builder:
    """Vertices in the card's own arrays (`arrays`), and indices."""

    def __init__(self, arrays: set[str]) -> None:
        self.vertices: dict[str, list[tuple[float, ...]]] = {name: [] for name in arrays & _ARRAYS}
        self.indices: list[int] = []

    def add(self, position, normal, color, texel, size: tuple[int, int]) -> int:
        self.vertices["position"].append(tuple(position))
        if "normal" in self.vertices:
            self.vertices["normal"].append(tuple(normal))
        if "color" in self.vertices:
            self.vertices["color"].append(tuple(color))
        # Rows run top-down; v runs bottom-up.
        self.vertices["tex0"].append((texel[0] / size[0], 1 - texel[1] / size[1]))
        return len(self.vertices["position"]) - 1

    def __len__(self) -> int:
        return len(self.vertices["position"])


def _shade(color: tuple[float, ...], shade: float) -> tuple[float, ...]:
    return (*(min(1.0, c * shade) for c in color[:3]), *color[3:])


@dataclass(frozen=True)
class Detail:
    """How finely the strands are built: a tube's faces around its front, and the thinnest and
    shortest strand (texels) that becomes a tube."""

    faces: int
    thinnest: float
    shortest: float


# Finest first; a room takes the finest its growth allows.
DETAILS = (Detail(4, 2.5, 10), Detail(3, 3.0, 16), Detail(3, 3.5, 24), Detail(3, 4.0, 32), Detail(3, 5.0, 48))
# The tube's faces go round its front, and this far past each side toward the wall.
PAST_SIDE = math.radians(30)


def _tube(out: _Builder, run: list[_Point], size: tuple[int, int], units: float, widest: float,
          faces: int) -> None:
    """A climbing strand's tube along the run, standing off the card."""
    rings = []
    angles = [-PAST_SIDE + (math.pi + 2 * PAST_SIDE) * k / faces for k in range(faces + 1)]
    for p in run:
        side = _unit(_cross(p.normal, p.world))
        up = _unit(_cross(p.world, side))
        radius = p.radius * units
        centre = tuple(c + n * (radius * STAND_OFF + BULGE * widest * units * _bulge(p.texel))
                       for c, n in zip(p.position, p.normal, strict=True))
        across = (-p.toward[1], p.toward[0])
        ring = []
        for angle in angles:
            out_dir = tuple(math.cos(angle) * s + math.sin(angle) * u for s, u in zip(side, up, strict=True))
            # The front wears the strand across its width.
            reach = p.radius * TUBE_TEXELS * max(-1.0, min(1.0, math.cos(angle)))
            texel = (p.texel[0] + across[0] * reach, p.texel[1] + across[1] * reach)
            shade = BACK_SHADE + (1 - BACK_SHADE) * max(0.0, 0.5 + 0.5 * math.sin(angle))
            ring.append(out.add(tuple(c + d * radius for c, d in zip(centre, out_dir, strict=True)), out_dir,
                                _shade(p.color, shade), texel, size))
        rings.append((ring, centre, p))
    for (a, _, _), (b, _, _) in pairwise(rings):
        for k in range(faces):
            out.indices.extend((a[k], b[k], b[k + 1], a[k], b[k + 1], a[k + 1]))
    # A free end comes to a point.
    for (ring, centre, p), sign in ((rings[0], -1), (rings[-1], 1)):
        if not p.end:
            continue
        tip = out.add(tuple(c + sign * w * p.radius * units * 0.8 for c, w in zip(centre, p.world, strict=True)),
                      tuple(sign * w for w in p.world), p.color, p.texel, size)
        for k in range(faces):
            out.indices.extend((ring[k], ring[k + 1], tip) if sign < 0 else (ring[k + 1], ring[k], tip))


def _ribbons(out: _Builder, run: list[_Point], size: tuple[int, int], units: float, swing: float,
             top: float) -> None:
    """A hanging stem's two crossed ribbons along the run, swinging out of the card below `top`."""
    for plane in (0, 1):
        pairs = []
        for p in run:
            side = _unit(_cross(p.normal, p.world))
            below = max(0.0, p.texel[1] - top)
            depth = swing * below * below / max(1.0, size[1] - top) * units
            centre = tuple(c + n * depth for c, n in zip(p.position, p.normal, strict=True))
            width = p.radius * RIBBON
            spread = side if plane == 0 else p.normal
            normal = p.normal if plane == 0 else side
            across = (-p.toward[1], p.toward[0])
            pair = []
            for sign in (-1, 1):
                texel = (p.texel[0] + across[0] * width * sign, p.texel[1] + across[1] * width * sign)
                pair.append(out.add(tuple(c + s * width * units * sign for c, s in zip(centre, spread, strict=True)),
                                    normal, p.color, texel, size))
            pairs.append(pair)
        for (a0, a1), (b0, b1) in pairwise(pairs):
            out.indices.extend((a0, b0, b1, a0, b1, a1))


# --- The room ----------------------------------------------------------------------------------

def _components(positions, triangles) -> list[list[int]]:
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


def _key(point) -> tuple[int, ...]:
    return tuple(round(v / _SAME_POINT) for v in point)


def _units(triangles: list[_Triangle]) -> float:
    """World units per texel over the card, weighed by texels."""
    total = weight = 0.0
    for t in triangles:
        area = math.sqrt(_dot(*(2 * [_cross(t.along_x, t.along_y)])))
        a, b, c = (corner.texel for corner in t.corners)
        texels = abs((b[0] - a[0]) * (c[1] - a[1]) - (c[0] - a[0]) * (b[1] - a[1])) / 2
        total += math.sqrt(area) * texels
        weight += texels
    return total / weight if weight else 1.0


# The kinds baked into the rooms; the set's "walls" are drawn by the app (vine_walls.py).
BAKED = ("climb", "hang", "stems")


@dataclass(frozen=True)
class Kind:
    """How a texture's cards stand out: "climb" (tubes on a wall) or "hang" (stems under moss),
    for textures whose name matches `pattern`."""

    name: str
    pattern: str


# Each texture's strands by its bytes and kind: the same texture is in many rooms.
_FOUND: dict[tuple[bytes, str], tuple[list[Strand], int]] = {}


def _texture_strands(model: cmb.Cmb, texture: cmb.Texture, kind: str):
    pixels = model.texture_data(texture)
    key = (pixels, kind)
    if key not in _FOUND:
        level = pixels[:pica_texture.level_size(texture.width, texture.height, texture.format)]
        image = pica_texture.decode(level, texture.width, texture.height, texture.format)
        if kind == "stems":
            _FOUND[key] = ([], moss_end(image.getchannel("A")))
        elif kind == "hang":
            end = moss_end(image.getchannel("A"))
            _FOUND[key] = (strands(image, (max(0, end - INTO_MOSS), image.height)), end)
        else:
            _FOUND[key] = (strands(image), 0)
    return _FOUND[key]


def _corners(model: cmb.Cmb, shape: cmb.Shape, size: tuple[int, int], triangles) -> list[_Corner]:
    positions = model.vertices(shape, "position")
    normals = model.vertices(shape, "normal") or _smooth_normals(positions, triangles)
    colors = ground_blend._per_vertex(model, shape, "color", 4)
    coordinates = model.vertices(shape, "tex0")
    # Each array runs from the shape's start to its slice's end: as long as the shortest holds.
    return [_Corner(tuple(p), _unit(tuple(n)), tuple(c), (uv[0] * size[0], (1 - uv[1]) * size[1]))
            for p, n, c, uv in zip(positions, normals, colors, coordinates, strict=False)]


def _smooth_normals(positions, triangles) -> list[tuple[float, ...]]:
    """A card without normals: each corner's faces' normals (by their winding), summed by point."""
    summed: dict[tuple[int, ...], list[float]] = defaultdict(lambda: [0.0, 0.0, 0.0])
    for a, b, c in triangles:
        face = _cross(_sub(positions[b], positions[a]), _sub(positions[c], positions[a]))
        for i in (a, b, c):
            total = summed[_key(positions[i])]
            for k in range(3):
                total[k] += face[k]
    return [tuple(summed[_key(p)]) if _key(p) in summed else (0.0, 1.0, 0.0) for p in positions]


def _linked(corners: list[_Corner], triangles, made: dict[int, _Triangle]) -> None:
    """Fills each triangle's `across`: the triangle sharing an edge whose texels match there."""
    by_edge: dict[frozenset, list[tuple[int, int]]] = defaultdict(list)
    for number in made:
        tri = triangles[number]
        for e in range(3):
            by_edge[frozenset((_key(corners[tri[e]].position), _key(corners[tri[(e + 1) % 3]].position)))].append(
                (number, e))
    for number, triangle in made.items():
        tri = triangles[number]
        for e in range(3):
            a, b = tri[e], tri[(e + 1) % 3]
            for other, _ in by_edge[frozenset((_key(corners[a].position), _key(corners[b].position)))]:
                if other == number:
                    continue
                theirs = {_key(corners[i].position): corners[i].texel for i in triangles[other]}
                if all(math.dist(theirs[_key(corners[i].position)], corners[i].texel) < 0.01 for i in (a, b)):
                    triangle.across[e] = other
                    break


def _grid(made: dict[int, _Triangle], cell: float = 32.0):
    """The triangles whose texel box holds a point."""
    cells: dict[tuple[int, int], list[int]] = defaultdict(list)
    for number, triangle in made.items():
        xs = [c.texel[0] for c in triangle.corners]
        ys = [c.texel[1] for c in triangle.corners]
        for gx in range(math.floor(min(xs) / cell), math.floor(max(xs) / cell) + 1):
            for gy in range(math.floor(min(ys) / cell), math.floor(max(ys) / cell) + 1):
                cells[gx, gy].append(number)

    def find(point: tuple[float, float]) -> list[int]:
        return cells.get((math.floor(point[0] / cell), math.floor(point[1] / cell)), [])

    return find


def _tiles(made: dict[int, _Triangle], size: tuple[int, int]) -> list[tuple[float, float]]:
    found = set()
    for triangle in made.values():
        xs = [c.texel[0] for c in triangle.corners]
        ys = [c.texel[1] for c in triangle.corners]
        for i in range(math.floor(min(xs) / size[0]), math.floor(max(xs) / size[0] - _EPSILON) + 1):
            for j in range(math.floor(min(ys) / size[1]), math.floor(max(ys) / size[1] - _EPSILON) + 1):
                found.add((i * size[0], j * size[1]))
    return sorted(found)


def _moss_part(polygon: tuple[_Corner, _Corner, _Corner], end: float) -> list[tuple[_Corner, ...]]:
    """The triangle's part above row `end` (texel rows grow downward), as triangles."""
    kept: list[_Corner] = []
    for i, a in enumerate(polygon):
        b = polygon[(i + 1) % 3]
        ya, yb = a.texel[1], b.texel[1]
        if ya <= end:
            kept.append(a)
        if (ya - end) * (yb - end) < 0:
            t = (end - ya) / (yb - ya)
            kept.append(_Corner(tuple(p + (q - p) * t for p, q in zip(a.position, b.position, strict=True)),
                                _unit(tuple(p + (q - p) * t for p, q in zip(a.normal, b.normal, strict=True))),
                                tuple(p + (q - p) * t for p, q in zip(a.color, b.color, strict=True)),
                                (a.texel[0] + (b.texel[0] - a.texel[0]) * t, end)))
    return [(kept[0], kept[i], kept[i + 1]) for i in range(1, len(kept) - 1)]


def _sprite(corners: list[_Corner], triangles, numbers: list[int], size: tuple[int, int],
            region: bool = False) -> bool:
    """Whether the group of triangles is a sprite (a small part of the texture); never on a
    climbable patch of an opaque card (`region_rooms`), which is one cell of an atlas."""
    if region:
        return False
    texels = [corners[i].texel for number in numbers for i in triangles[number]]
    span_x = (max(t[0] for t in texels) - min(t[0] for t in texels)) / size[0]
    span_y = (max(t[1] for t in texels) - min(t[1] for t in texels)) / size[1]
    return span_x < SPRITE_SPAN and span_y < SPRITE_SPAN


def _swing(strand: Strand) -> float:
    """Each stem swings its own way, in or out of the card's plane, between -1 and 1."""
    x, y = strand.points[0]
    value = math.sin(x * 12.9898 + y * 78.233) * 43758.5453
    return (value - math.floor(value)) * 2 - 1


def _length(strand: Strand) -> float:
    return sum(math.dist(a, b) for a, b in zip(strand.points, strand.points[1:]))


@dataclass
class _Card:
    """One vine mesh: its geometry's models, the triangles that stay a card, and a line."""

    builders: list[_Builder]
    # None when the card stays whole.
    kept: list[tuple[_Corner, ...]] | None
    line: str
    # The strands that became tubes, to clear from the card's texture.
    tubes: list[Strand]


def mesh(model: cmb.Cmb, number: int, kind: str, detail: Detail) -> _Card:
    """The vine geometry for one card mesh."""
    entry = model.meshes[number]
    texture = model.textures[model.materials[entry.material][0]]
    size = (texture.width, texture.height)
    shape = model.shapes[entry.shape]
    triangles = ground_uv.triangles(model, shape)
    corners = _corners(model, shape, size, triangles)
    arrays = set(model.arrays(shape))
    found, end = _texture_strands(model, texture, kind)
    if kind == "climb":
        found = [s for s in found if sum(s.radii) / len(s.radii) >= detail.thinnest and _length(s) >= detail.shortest]
    widest = max((r for s in found for r in s.radii), default=1.0)
    kept: list[tuple[_Corner, ...]] = []
    builders: list[_Builder] = []
    out = _Builder(arrays)
    used: set[int] = set()
    for numbers in _components([c.position for c in corners], triangles):
        if _sprite(corners, triangles, numbers, size) or (not found and kind != "stems"):
            kept.extend(tuple(corners[i] for i in triangles[n]) for n in numbers)
            continue
        made = {n: t for n in numbers if (t := _triangle(tuple(corners[i] for i in triangles[n]))) is not None}
        if kind in ("hang", "stems"):
            # The moss stays a card, cut at its tile's row where the stems begin.
            for n in numbers:
                polygon = tuple(corners[i] for i in triangles[n])
                rows = [c.texel[1] for c in polygon]
                tile = math.floor(min(rows) / size[1] + _EPSILON) * size[1]
                kept.extend(_moss_part(polygon, tile + end) if max(rows) > tile + end + _EPSILON else [polygon])
        if not made or kind == "stems":
            continue
        _linked(corners, triangles, made)
        units = _units(list(made.values()))
        grid = _grid(made)
        for offset in _tiles(made, size):
            for index, strand in enumerate(found):
                for run in _chains(made, grid, strand, offset):
                    used.add(index)
                    if len(out) + len(run) * (detail.faces + 2) + 2 > _MOST or \
                            len(out.indices) + len(run) * detail.faces * 6 + 2 * detail.faces * 3 > _MOST:
                        builders.append(out)
                        out = _Builder(arrays)
                    if kind == "hang":
                        _ribbons(out, run, size, units, SWING * _swing(strand), end + offset[1])
                    else:
                        _tube(out, run, size, units, widest, detail.faces)
        # A model per card part at least, so each is culled on its own.
        if out.indices:
            builders.append(out)
            out = _Builder(arrays)
    count = sum(len(b.indices) // 3 for b in builders)
    line = f"{texture.name} (mesh {number}): {len(used)} strands, {count} triangles"
    tubes = [found[i] for i in sorted(used)] if kind == "climb" else []
    if kind == "stems":
        line = f"{texture.name} (mesh {number}): the card cut at row {end}, its stems hung by the app"
    return _Card(builders, kept if kind in ("hang", "stems") else None, line, tubes)


def _models(parts):
    """The parts in groups of one material each that fit one model's 16-bit vertex and index
    ranges: a model carries its material's texture once, for as much as it can."""
    groups: list[list] = [[]]
    vertices = indices = 0
    for part in sorted(parts, key=lambda part: part[1]):
        count, more = len(part[2]["position"]), len(part[3])
        if groups[-1] and (vertices + count > _MOST or indices + more > _MOST or part[1] != groups[-1][0][1]):
            groups.append([])
            vertices = indices = 0
        groups[-1].append(part)
        vertices += count
        indices += more
    return groups


class Cleared:
    """Climbing cards' textures with the strands that became tubes cleared away, so the card
    behind the tubes paints only the strands too thin to be tubes: the game's copy in the texture's
    own format and size, and the pack's copy alike, named by Azahar's hash of the game's copy."""

    def __init__(self, pack: TexturePack | None) -> None:
        self._pack = pack
        self._made: dict[tuple, bytes] = {}
        # Pack file name to PNG bytes.
        self.pack_images: dict[str, bytes] = {}

    @staticmethod
    def _mask(tubes: list[Strand], size: tuple[int, int], scale: float) -> Image.Image:
        """Where the tubes lie, at `scale` times the texture's size, wrapping round its edges."""
        width, height = round(size[0] * scale), round(size[1] * scale)
        mask = Image.new("L", (width, height), 0)
        draw = ImageDraw.Draw(mask)
        for strand in tubes:
            for dx in (-size[0], 0, size[0]):
                for dy in (-size[1], 0, size[1]):
                    points = [((x + dx) * scale, (y + dy) * scale) for x, y in strand.points]
                    for (a, b), ra, rb in zip(pairwise(points), strand.radii, strand.radii[1:], strict=False):
                        r = (ra + rb) / 2 * CLEAR * scale
                        draw.line((a, b), fill=255, width=max(1, round(2 * r)))
                    for (x, y), radius in zip(points, strand.radii):
                        r = radius * CLEAR * scale
                        draw.ellipse((x - r, y - r, x + r, y + r), fill=255)
        return mask

    @staticmethod
    def _cleared(image: Image.Image, mask: Image.Image) -> Image.Image:
        out = image.convert("RGBA")
        alpha = Image.composite(Image.new("L", out.size, 0), out.getchannel("A"), mask.resize(out.size))
        out.putalpha(alpha)
        return out

    def texture(self, data: bytes, slot: int, tubes: list[Strand]) -> bytes:
        """The model with texture `slot`'s alpha cleared under `tubes`."""
        model = cmb.Cmb.parse(data)
        texture = model.textures[slot]
        if texture.format != etc1.ETC1A4:
            return data
        pixels = model.texture_data(texture)
        size = (texture.width, texture.height)
        key = (pixels, tuple(tubes))
        if key not in self._made:
            first = pixels[:pica_texture.level_size(texture.width, texture.height, texture.format)]
            game = pica_texture.decode(first, texture.width, texture.height, texture.format)
            cleared = self._cleared(game, self._mask(tubes, size, 1))
            levels = []
            width, height = size
            while sum(len(level) for level in levels) < texture.size:
                small = cleared if (width, height) == size else cleared.resize((width, height), Image.LANCZOS)
                levels.append(etc1.encode(list(small.getdata()), width, height, True))
                width, height = width // 2, height // 2
            made = b"".join(levels)
            if len(made) != texture.size:
                raise ValueError(f"{texture.name}: {len(made)} bytes of levels for a texture of {texture.size}")
            self._made[key] = made
            replaced = self._pack.replacement(game, first, texture.format) if self._pack is not None else None
            if replaced is not None:
                large = self._cleared(replaced, self._mask(tubes, size, replaced.width / size[0]))
                new_first = made[:len(first)]
                decoded = pica_texture.decode(new_first, texture.width, texture.height, texture.format)
                png = io.BytesIO()
                large.save(png, "PNG")
                self.pack_images[self._pack.name(decoded, new_first, texture.format)] = png.getvalue()
        start = struct.unpack_from("<I", data, model.layout.texture_data)[0] + texture.offset
        return data[:start] + self._made[key] + data[start + texture.size:]


def room(data: bytes, kinds: list[Kind], cleared: Cleared) -> tuple[bytes, list[str]]:
    """The room with its vine cards (textures named by each kind's pattern) stood out as vines, at
    the finest detail that grows the file by at most grass.ROOM_GROWTH; the climbing cards'
    textures lose the strands that became tubes (`cleared`)."""
    for detail in DETAILS:
        before = dict(cleared.pack_images)
        grown, lines = _grown(data, kinds, detail, cleared)
        if len(grown) - len(data) <= grass.ROOM_GROWTH:
            return grown, lines
        # The pack keeps only the images of the detail a room takes.
        cleared.pack_images = before
    return data, [*lines, f"left as cards: {len(grown) - len(data)} bytes more even at the coarsest detail"]


def _grown(data: bytes, kinds: list[Kind], detail: Detail, cleared: Cleared) -> tuple[bytes, list[str]]:
    parsed = zsi.Room.parse(data)
    models = parsed.models()
    if len(models) != 1 or not kinds:
        return data, []
    base = models[0]
    model = cmb.Cmb.parse(data[base:])
    lines = []
    parts = []
    changed: dict[int, list] = {}
    tubes: dict[int, list[Strand]] = defaultdict(list)
    for number, entry in enumerate(model.meshes):
        slot = model.materials[entry.material][0]
        if slot < 0:
            continue
        kind = next((k.name for k in kinds if re.search(k.pattern, model.textures[slot].name)), None)
        record = model.material_entry(entry.material)
        shape = model.shapes[entry.shape]
        if kind is None or not record[cmb.MATERIAL_ALPHA_TEST] or record[cmb.MATERIAL_BLEND]:
            continue
        if not _NEEDED <= set(model.arrays(shape)):
            lines.append(f"{model.textures[slot].name} (mesh {number}): left a card, its texture coordinates are not per vertex")
            continue
        card = mesh(model, number, kind, detail)
        lines.append(card.line)
        if card.kept is not None and (card.builders or kind == "stems"):
            changed[number] = card.kept
        if not card.builders:
            continue
        tubes[slot].extend(strand for strand in card.tubes if strand not in tubes[slot])
        parts.extend((number, record, out.vertices, out.indices) for out in card.builders)
    if not parts and not changed:
        return data, lines
    entries = [(*EVERYWHERE, model.alone(group)) for group in _models(parts)] if parts else []
    flat = model
    for slot, strands in tubes.items():
        if strands:
            flat = cmb.Cmb.parse(cleared.texture(flat.data, slot, strands))
    for number in sorted(changed, reverse=True):
        kept = changed[number]
        if not kept:
            flat = cmb.Cmb.parse(flat.without_mesh(number))
            continue
        texture = model.textures[model.materials[model.meshes[number].material][0]]
        arrays = set(model.arrays(model.shapes[model.meshes[number].shape])) & _ARRAYS
        vertices: dict[str, list[tuple[float, ...]]] = {name: [] for name in arrays}
        for tri in kept:
            for c in tri:
                for name, value in (("position", c.position), ("normal", c.normal), ("color", c.color),
                                    ("tex0", (c.texel[0] / texture.width, 1 - c.texel[1] / texture.height))):
                    if name in vertices:
                        vertices[name].append(value)
        flat = cmb.Cmb.parse(flat.with_shape(flat.meshes[number].shape, vertices, list(range(len(vertices["position"])))))
    data = parsed.with_model(base, flat.data)
    if not entries:
        return data, lines
    lines.append(f"detail {detail.faces} faces, strands from {detail.thinnest} texels wide and {detail.shortest} long;"
                 f" {len(entries)} culled entries")
    return zsi.Room.parse(data).with_entries(entries), lines


# --- Hanging stems for the app ("stems") ---------------------------------------------------------

# A painted stem is followed down the texture's rows to the opaque run within this many texels of
# where it was, and kept when it hangs at least SHORTEST_HANG rows.
TRACE_REACH = 3.0
SHORTEST_HANG = 4
# A stem's top stands this far (world units) out of the card's plane, off the wall.
HANG_OFF = 0.5


@dataclass(frozen=True)
class HangingStem:
    """A stem hanging from the cut moss: its points in the world, top first, each one's painted
    width (world units), the way out of the wall (level) and the card's colour where it hangs."""

    points: tuple[tuple[float, float, float], ...]
    widths: tuple[float, ...]
    out: tuple[float, float, float]
    color: tuple[float, ...]


def painted_stems(alpha: Image.Image) -> list[list[tuple[float, float, float]]]:
    """Each stem painted below a hanging texture's moss: (column, row, half width) down its rows,
    from the moss's last row, followed to the nearest opaque run of each row."""
    mask = _mask(alpha)
    width = len(mask[0])
    end = moss_end(alpha)

    def runs(y: int) -> list[tuple[float, float]]:
        out, x = [], 0
        while x < width:
            if mask[y][x]:
                start = x
                while x < width and mask[y][x]:
                    x += 1
                out.append(((start + x) / 2, (x - start) / 2))
            x += 1
        return out

    out = []
    if end >= len(mask):
        return out
    for x, half in runs(end):
        path = [(x, float(end), half)]
        for y in range(end + 1, len(mask)):
            near = [r for r in runs(y) if abs(r[0] - path[-1][0]) <= TRACE_REACH + r[1]]
            if not near:
                break
            centre, half = min(near, key=lambda r: abs(r[0] - path[-1][0]))
            # Leaves widen a row's run: the stem keeps near its line.
            path.append((path[-1][0] + max(-1.0, min(1.0, centre - path[-1][0])), float(y), half))
        if len(path) > SHORTEST_HANG:
            out.append(path)
    return out


def hanging_stems(data: bytes, pattern: str) -> list[HangingStem]:
    """The stems a room's moss cards (textures named by `pattern`) paint below their cut ("stems"),
    placed in the world under the cut: each hangs straight down from where the card's row leaves
    the moss, swaying across the card as it is painted."""
    models = zsi.Room.parse(data).models()
    if len(models) != 1:
        return []
    model = cmb.Cmb.parse(data[models[0]:])
    out: list[HangingStem] = []
    for number, entry in enumerate(model.meshes):
        slot = model.materials[entry.material][0]
        if slot < 0 or not re.search(pattern, model.textures[slot].name):
            continue
        record = model.material_entry(entry.material)
        shape = model.shapes[entry.shape]
        if not record[cmb.MATERIAL_ALPHA_TEST] or record[cmb.MATERIAL_BLEND] or not _NEEDED <= set(model.arrays(shape)):
            continue
        texture = model.textures[slot]
        size = (texture.width, texture.height)
        level = model.texture_data(texture)[:pica_texture.level_size(texture.width, texture.height, texture.format)]
        alpha = pica_texture.decode(level, texture.width, texture.height, texture.format).getchannel("A")
        end = moss_end(alpha)
        painted = painted_stems(alpha)
        triangles = ground_uv.triangles(model, shape)
        corners = _corners(model, shape, size, triangles)
        for numbers in _components([c.position for c in corners], triangles):
            if _sprite(corners, triangles, numbers, size):
                continue
            for n in numbers:
                triangle = _triangle(tuple(corners[i] for i in triangles[n]))
                if triangle is None:
                    continue
                out += _hung(triangle, painted, size, end)
    return out


def _hung(triangle: _Triangle, painted, size: tuple[int, int], end: int) -> list[HangingStem]:
    """The painted stems whose tops lie on the triangle's cut row."""
    rows = [c.texel[1] for c in triangle.corners]
    line = math.floor(min(rows) / size[1] + _EPSILON) * size[1] + end
    if not min(rows) < line < max(rows):
        return []
    # Where the cut row crosses the triangle, in columns, half open.
    crossing = []
    for i in range(3):
        a, b = triangle.corners[i].texel, triangle.corners[(i + 1) % 3].texel
        if (a[1] - line) * (b[1] - line) < 0:
            crossing.append(a[0] + (b[0] - a[0]) * (line - a[1]) / (b[1] - a[1]))
    if len(crossing) != 2:
        return []
    low, high = min(crossing), max(crossing)
    units = math.sqrt(_dot(triangle.along_x, triangle.along_x))
    side = _unit(triangle.along_x)
    level = (triangle.face[0], 0.0, triangle.face[2])
    out_way = _unit(level) if _dot(level, level) > 1e-6 else (0.0, 0.0, 0.0)
    found = []
    for tile in range(math.floor(low / size[0]), math.floor(high / size[0]) + 1):
        for path in painted:
            x = tile * size[0] + path[0][0]
            if not low <= x < high:
                continue
            weights = _weights(triangle, (x, line))
            top = _blend([c.position for c in triangle.corners], weights)
            top = tuple(t + o * HANG_OFF for t, o in zip(top, out_way, strict=True))
            color = _blend([c.color for c in triangle.corners], weights)
            points = tuple(tuple(t + side[k] * (px - path[0][0]) * units - (k == 1) * (py - path[0][1]) * units
                                 for k, t in enumerate(top)) for px, py, _ in path)
            found.append(HangingStem(points, tuple(2 * h * units for _, _, h in path), out_way, color))
    return found


# --- Climbable patches of opaque cards ("regions") ------------------------------------------------

# Collision walls of this type are climbable (SurfaceType_GetWallType, the surface's first word's
# bits 21 to 25; the Deku Tree's vine walls and ladders' sides, the fences); a card's triangle
# lies on one when its middle is this near its plane and inside its corners' box grown as much.
CLIMB_WALL = 4
ON_WALL = 6.0


class Climbable:
    """A scene's climbable collision walls."""

    def __init__(self, scene: bytes) -> None:
        parsed = zsi.Scene.parse(scene)
        types = parsed.surface_types()
        self._planes = []
        for polygon in parsed.polygons:
            if polygon.surface >= len(types) or (types[polygon.surface][0] >> 21) & 0x1F != CLIMB_WALL:
                continue
            corners = [parsed.vertices[i] for i in polygon.vertices()]
            low = tuple(min(c[k] for c in corners) - ON_WALL for k in range(3))
            high = tuple(max(c[k] for c in corners) + ON_WALL for k in range(3))
            self._planes.append((tuple(n / zsi.NORMAL_ONE for n in polygon.normal), polygon.distance, low, high))

    def __bool__(self) -> bool:
        return bool(self._planes)

    def holds(self, points) -> bool:
        """Whether the triangle `points` lies on a climbable wall."""
        middle = tuple(sum(p[k] for p in points) / 3 for k in range(3))
        return any(all(low[k] <= middle[k] <= high[k] for k in range(3))
                   and abs(_dot(normal, middle) + distance) < ON_WALL
                   for normal, distance, low, high in self._planes)


def region_rooms(rooms: dict[str, bytes], scenes: dict[str, bytes], pattern: str) -> dict[str, bytes]:
    """Every room with an opaque card that `pattern` names, each such card cut down to its
    triangles on its scene's climbable walls (`scenes` by scene file), or left out where it has
    none: what the vine styles grow over on a climbable patch, not what the game draws."""
    out = {}
    # A scene's rooms can each draw the same patch (Kokiri Forest's rooms 0 and 2 both draw its
    # vine wall): the first room's copy is kept, later ones left out.
    taken: dict[str, set[tuple[int, ...]]] = defaultdict(set)
    for path, data in sorted(rooms.items()):
        models = zsi.Room.parse(data).models()
        if len(models) != 1:
            continue
        model = cmb.Cmb.parse(data[models[0]:])
        numbers = [n for n, entry in enumerate(model.meshes) if (slot := model.materials[entry.material][0]) >= 0
                   and re.search(pattern, model.textures[slot].name)]
        if not numbers:
            continue
        scene = scenes.get(stairs.scene_of(path))
        climbable = Climbable(scene) if scene is not None else None
        for number in reversed(numbers):
            shape = model.shapes[model.meshes[number].shape]
            arrays = set(model.arrays(shape)) & _ARRAYS
            values = {name: model.vertices(shape, name) for name in arrays}
            if "color" in values:
                values["color"] = ground_blend._per_vertex(model, shape, "color", 4)
            positions = values["position"]
            kept = [tri for tri in ground_uv.triangles(model, shape)
                    if climbable and climbable.holds([positions[i] for i in tri])]
            middles = {tuple(round(sum(positions[i][k] for i in tri) / 3) for k in range(3)) for tri in kept}
            if middles and middles <= taken[stairs.scene_of(path)]:
                kept = []
            taken[stairs.scene_of(path)] |= middles
            if not kept:
                model = cmb.Cmb.parse(model.without_mesh(number))
                continue
            vertices = {name: [tuple(values[name][i]) for tri in kept for i in tri] for name in arrays}
            model = cmb.Cmb.parse(model.with_shape(model.meshes[number].shape, vertices,
                                                   list(range(len(vertices["position"])))))
        out[path] = zsi.Room.parse(data).with_model(models[0], model.data)
    return out
