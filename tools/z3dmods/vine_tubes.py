"""Climbing vine walls the z3d app's renderer draws as designed bark vines: the "Custom" choice of
the climbing_vines option (patch/oot3d/options.toml; the core's VideoCore::VineStyle::Tubes,
patch/oot3d/vine_walls.cpp). The relief, the option's default, is vine_walls.py.

A wall's card paints a web of thin vines on an alpha-tested texture. Traced strand by strand, that
web only reproduces its own clutter in 3D (docs/plans/3d-vegetation.md), so the vines here are
designed instead, on each flat face of the card in the world: a few thick main vines running up the
face from bottom to top, swaying, thinning as they climb, and thinner branches leaving them on a
slant, passing over the next main vines and tapering to a point. Each vine is a run of points; each
step of a run is a segment: the marker's tube segment, drawn by the renderer once a segment with a
bark shader of its own (round, lit from a key light, grain along the vine, dark where it meets the
wall or a vine crosses it) and a soft shadow on the wall. The card stays behind the vines as their
wall, its painted vines cleared to plain bark (`card_images`, the pack's variant VARIANT, which the app
selects while the tubes are drawn). Collision is not touched.

Files, in the romfs:
- `vines/tubes/marker.cmb`: one tube segment, SIDES faces round, from z 0 to z 1, its x and y the
  cosine and sine round it, and the strip of its shadow (z 2 to 3, x -1 and 1), in the material
  of the largest climbing card with normals.
- `vines/tubes/<scene id>.bin`: MAGIC, u32 segment count, u32 the byte distance from the marker's
  positions to its normals in its vertex data; then each segment, two ends of 16 f32: x, y, z,
  radius; the way the vine runs (x, y, z) and the marker's normal scale; the way out of the wall
  (x, y, z) and the length along the vine; the bark's red, green, blue and how far the vine's
  middle is from its wall, in radii.
"""

from __future__ import annotations

import io
import math
import random
import re
import struct
from dataclasses import dataclass
from itertools import pairwise

from PIL import Image

from z3dmods import cmb, etc1, ground_uv, pica_texture, stairs, vines, zsi
from z3dmods.stairs import _cross, _dot, _sub, _unit
from z3dmods.texture_pack import TexturePack

MARKER_PATH = "vines/tubes/marker.cmb"
# The pack's variant whose images clear the cards (app/src/vine_host.hpp's kTubeTextureVariant).
VARIANT = "vines-tubes"
MAGIC = b"VIN1"
SIDES = 12
# The marker's texture's side, in texels.
MARKER_TEXTURE = 8
MARKER_GREY = 0.5
END = struct.Struct("<16f")
# A vine's middle stands off its wall by this share of its radius (the core's VINE_STAND).
STAND = 0.85
# The vines of a face, by kind: (radius in texels of the card's texture, how many to each this many
# texels of the face's width, the least, its sideways drift per unit of height, its sway's size as
# a share of the face's width).
KINDS = {
    "trunk": (7.5, 70.0, 1, 0.12, 0.05),
    "vine": (4.5, 28.0, 2, 0.35, 0.07),
    "tendril": (2.0, 30.0, 2, 0.45, 0.05),
}
# A radius wanders this much along a vine, over lumps this many radii long: knots and bumps.
LUMP = 0.14
LUMP_LENGTH = 3.0
# A trunk thins to this share of its radius at the top of its face.
TRUNK_TOP = 0.7
# Vines that twist round a trunk for a stretch, and vines that split off and later rejoin or taper
# out, each as a share of the face's vines.
TWISTS = 0.15
SPLITS = 0.3
# A vine's end, where it leaves its face or tapers out, rounds off this many radii past its last
# point, to this share of its radius.
TIP = 0.6
TIP_RADIUS = 0.3
# Points along a vine, in radii of the thinnest kind.
STEP = 0.6
# A face narrower or lower than this many trunk radii gets no vines.
FACE_LEAST = 3.0
# The pack's golden olive, which the bark leans to from the game's palette by GOLD, and how much a
# vine's colour differs from the next.
GOLDEN = (0.62, 0.55, 0.24)
GOLD = 0.5
TINT = 0.12
# Faces: triangles whose normals turn less than this (cosine) from their face's first one.
FLAT = 0.9
# The texels of a card's texture its bark colour and its wall colour are drawn from, as luminance
# percentiles of the opaque texels.
BARK = (0.55, 0.92)
WALL = (0.1, 0.4)
# The cleared card's scale against the game's texture, and its bark grain's contrast.
CARD_SCALE = 2
GRAIN = 0.1


def _climbing(model: cmb.Cmb, pattern: str):
    for number, mesh in enumerate(model.meshes):
        slot = model.materials[mesh.material][0]
        if slot >= 0 and re.search(pattern, model.textures[slot].name):
            yield number


def _game_image(model: cmb.Cmb, texture: cmb.Texture) -> tuple[bytes, Image.Image]:
    first = bytes(model.texture_data(texture)[:pica_texture.level_size(texture.width, texture.height,
                                                                        texture.format)])
    return first, pica_texture.decode(first, texture.width, texture.height, texture.format).convert("RGBA")


def _luma(c) -> float:
    return 0.299 * c[0] + 0.587 * c[1] + 0.114 * c[2]


def _palette(image: Image.Image, band: tuple[float, float]) -> tuple[float, float, float]:
    """The mean colour, 0 to 1, of the opaque texels between the luminance percentiles `band`."""
    texels = sorted((p for p in image.getdata() if p[3] >= 128), key=_luma)
    if not texels:
        return (0.4, 0.3, 0.1)
    chosen = texels[int(band[0] * len(texels)):max(int(band[1] * len(texels)), int(band[0] * len(texels)) + 1)]
    return tuple(sum(p[k] for p in chosen) / len(chosen) / 255 for k in range(3))


@dataclass
class _Face:
    """A flat face of a card: its triangles in the world and in the face's own plane (s across,
    y up), its normal off the wall, and world units per texel."""
    triangles: list[tuple[tuple[float, float, float], ...]]
    flat: list[tuple[tuple[float, float], ...]]
    normal: tuple[float, float, float]
    units: float

    def bounds(self) -> tuple[float, float, float, float]:
        s = [p[0] for t in self.flat for p in t]
        y = [p[1] for t in self.flat for p in t]
        return min(s), min(y), max(s), max(y)

    def place(self, s: float, y: float) -> tuple[float, float, float] | None:
        """The wall's point at (s, y) of the face, None off it."""
        for world, (a, b, c) in zip(self.triangles, self.flat, strict=True):
            if not (min(a[0], b[0], c[0]) - 1e-6 <= s <= max(a[0], b[0], c[0]) + 1e-6
                    and min(a[1], b[1], c[1]) - 1e-6 <= y <= max(a[1], b[1], c[1]) + 1e-6):
                continue
            d = (b[0] - a[0]) * (c[1] - a[1]) - (c[0] - a[0]) * (b[1] - a[1])
            if abs(d) < 1e-12:
                continue
            u = ((s - a[0]) * (c[1] - a[1]) - (c[0] - a[0]) * (y - a[1])) / d
            v = ((b[0] - a[0]) * (y - a[1]) - (s - a[0]) * (b[1] - a[1])) / d
            if u >= -1e-6 and v >= -1e-6 and u + v <= 1 + 1e-6:
                return tuple(world[0][k] + u * (world[1][k] - world[0][k]) + v * (world[2][k] - world[0][k])
                             for k in range(3))
        return None


def _faces(model: cmb.Cmb, number: int, region: bool = False) -> list[_Face]:
    """The card mesh's flat wall faces (floors and ceilings left out); `region` for a climbable
    patch of an opaque card (vines.region_rooms)."""
    mesh = model.meshes[number]
    texture = model.textures[model.materials[mesh.material][0]]
    size = (texture.width, texture.height)
    shape = model.shapes[mesh.shape]
    if "tex0" not in model.arrays(shape):
        return []
    triangles = ground_uv.triangles(model, shape)
    corners = vines._corners(model, shape, size, triangles)
    out = []
    for numbers in vines._components([c.position for c in corners], triangles):
        if vines._sprite(corners, triangles, numbers, size, region):
            continue
        groups: list[tuple[tuple[float, float, float], list[int]]] = []
        for n in numbers:
            a, b, c = (corners[i] for i in triangles[n])
            normal = _cross(_sub(b.position, a.position), _sub(c.position, a.position))
            if _dot(normal, normal) < 1e-12:
                continue
            normal = _unit(normal)
            if _dot(normal, a.normal) + _dot(normal, b.normal) + _dot(normal, c.normal) < 0:
                normal = tuple(-x for x in normal)
            for face_normal, members in groups:
                if _dot(face_normal, normal) > FLAT:
                    members.append(n)
                    break
            else:
                groups.append((normal, [n]))
        for normal, members in groups:
            if abs(normal[1]) > 0.7:
                continue
            up = _unit((-normal[0] * normal[1], 1 - normal[1] * normal[1], -normal[2] * normal[1]))
            across = _cross(up, normal)
            origin = corners[triangles[members[0]][0]].position
            world, flat = [], []
            area_world = area_texels = 0.0
            for n in members:
                points = [corners[i] for i in triangles[n]]
                world.append(tuple(p.position for p in points))
                flat.append(tuple((_dot(_sub(p.position, origin), across), _dot(_sub(p.position, origin), up))
                                  for p in points))
                a, b, c = points
                area_world += math.sqrt(_dot(*(2 * [_cross(_sub(b.position, a.position),
                                                           _sub(c.position, a.position))]))) / 2
                area_texels += abs((b.texel[0] - a.texel[0]) * (c.texel[1] - a.texel[1])
                                   - (c.texel[0] - a.texel[0]) * (b.texel[1] - a.texel[1])) / 2
            if area_texels > 0:
                out.append(_Face(world, flat, normal, math.sqrt(area_world / area_texels)))
    return out


@dataclass
class _Vine:
    """A designed vine on a face: its points (s, y), radius and lift off the wall beyond its own
    stand-off, in world units, how much of it is hidden under another vine, 0 to 1, and its
    colour's share of the bark's."""
    points: list[tuple[float, float]]
    radii: list[float]
    lifts: list[float]
    shade: list[float]
    tint: float = 1.0


def _wave(seed: random.Random, size: float, length: float):
    """Two waves of their own, `size` wide, the slower `length` long."""
    first = (size, seed.uniform(0.8, 1.4) * length, seed.uniform(0, math.tau))
    second = (size * 0.3, seed.uniform(0.25, 0.4) * length, seed.uniform(0, math.tau))
    return lambda y: sum(a * math.sin(math.tau * y / w + p) for a, w, p in (first, second))


def _fold(x: float, low: float, high: float) -> float:
    """x kept within [low, high], easing in as a vine nears the face's side."""
    half = (high - low) / 2
    if half <= 0:
        return (low + high) / 2
    middle = (low + high) / 2
    return middle + half * math.tanh((x - middle) / half)


def _smooth(t: float) -> float:
    t = min(max(t, 0.0), 1.0)
    return t * t * (3 - 2 * t)


def _design(face: _Face, seed: random.Random) -> list[_Vine]:
    """The face's vines: thick trunks, vines and thin tendrils wandering up it on slants, some
    twisting round a trunk for a stretch, some splitting off another and rejoining it or tapering
    out; a thinner vine lies over a thicker one where they cross."""
    s0, y0, s1, y1 = face.bounds()
    width, height = s1 - s0, y1 - y0
    trunk = KINDS["trunk"][0] * face.units
    if width < FACE_LEAST * trunk or height < FACE_LEAST * trunk:
        return []
    step = STEP * KINDS["tendril"][0] * face.units
    ys = [y0 - trunk + k * step for k in range(int((height + 2 * trunk) / step) + 1)]
    paths = []
    for kind, (texels, per, least, drift, sway) in KINDS.items():
        radius = texels * face.units
        count = max(least, round(width / (per * face.units)))
        for _ in range(count):
            start = s0 + seed.uniform(0.05, 0.95) * width
            slant = seed.uniform(-drift, drift)
            wave = _wave(seed, sway * width, seed.uniform(0.5, 1.0) * height)
            lump = _wave(seed, LUMP, LUMP_LENGTH * radius * 3)
            low, high = s0 + radius, s1 - radius
            xs = [_fold(start + slant * (y - y0) + wave(y - y0), low, high) for y in ys]
            top = TRUNK_TOP if kind == "trunk" else 1.0
            radii = [radius * (1 - (1 - top) * _smooth((y - y0) / height)) * (1 + lump(y)) for y in ys]
            # Tendrils grow over part of the face and taper out at both ends.
            if kind == "tendril":
                a, b = sorted((seed.uniform(-0.2, 0.7), seed.uniform(0.5, 1.2)))
                ya, yb = y0 + a * height, y0 + b * height
                radii = [r * min(_smooth((y - ya) / (0.25 * (yb - ya))), _smooth((yb - y) / (0.25 * (yb - ya))))
                         for r, y in zip(radii, ys, strict=True)]
            paths.append([kind, xs, radii, [0.0] * len(ys), None])
    trunks = [p for p in paths if p[0] == "trunk"]
    others = [p for p in paths if p[0] != "trunk"]
    # Twists: a vine winds round a trunk over a stretch, in front of it and behind by turns.
    for path in seed.sample(others, min(len(others), max(1, round(TWISTS * len(paths))))):
        a = seed.uniform(0.0, 0.6) * height + y0
        b = a + seed.uniform(0.3, 0.5) * height
        # The trunk nearest it over the stretch, which it eases over to.
        stretch = [k for k, y in enumerate(ys) if a <= y <= b]
        host = min(trunks, key=lambda t: sum(abs(t[1][k] - path[1][k]) for k in stretch))
        turn = seed.uniform(0.29, 0.43) * height
        for k, y in enumerate(ys):
            w = min(_smooth((y - a) / (0.35 * (b - a))), _smooth((b - y) / (0.35 * (b - a))))
            if w <= 0:
                continue
            reach = host[2][k] + path[2][k]
            phase = math.tau * (y - a) / turn
            around = host[1][k] + reach * math.sin(phase)
            path[1][k] = path[1][k] * (1 - w) + around * w
            lifted = (host[2][k] * (1 + STAND) + path[2][k] * (1 - STAND)) * (0.5 + 0.5 * math.cos(phase))
            path[3][k] = max(path[3][k], lifted * w)
        path[0] = "twist"
        path[4] = id(host)
    # Splits: a vine leaves another with a smooth Y, wanders off and rejoins it or tapers out.
    for parent in seed.sample(paths, min(len(paths), max(1, round(SPLITS * len(paths))))):
        a = y0 + seed.uniform(0.0, 0.6) * height
        b = a + seed.uniform(0.25, 0.5) * height
        rejoin = seed.random() < 0.6
        away = seed.choice((-1, 1)) * seed.uniform(0.15, 0.3) * width
        xs, radii = [], []
        for k, y in enumerate(ys):
            t = (y - a) / (b - a)
            if t < 0 or t > 1:
                xs.append(parent[1][k])
                radii.append(0.0)
                continue
            out = _smooth(t / 0.4) * (_smooth((1 - t) / 0.4) if rejoin else 1.0)
            xs.append(_fold(parent[1][k] + away * out, s0 + parent[2][k], s1 - parent[2][k]))
            taper = 1.0 if rejoin else _smooth((1 - t) / 0.35)
            radii.append(parent[2][k] * 0.6 * max(taper, 0.0))
        paths.append(["split", xs, radii, [0.0] * len(ys), id(parent)])
    # A thinner vine lies over a thicker one where they cross; the one under darkens.
    order = sorted(range(len(paths)), key=lambda i: -max(paths[i][2]))
    shades = [[0.0] * len(ys) for _ in paths]
    for rank, i in enumerate(order):
        for j in order[:rank]:
            # A split lies in its parent and a twist winds round its trunk by their own rules.
            if paths[i][4] == id(paths[j]) or paths[j][4] == id(paths[i]):
                continue
            for k in range(len(ys)):
                ri, rj = paths[i][2][k], paths[j][2][k]
                if ri <= 0 or rj <= 0:
                    continue
                d = abs(paths[i][1][k] - paths[j][1][k]) / (ri + rj)
                if d >= 1.4:
                    continue
                bump = _smooth((1.4 - d) / 0.6)
                need = paths[j][3][k] + rj * (1 + STAND) + ri * (1 - STAND)
                paths[i][3][k] = max(paths[i][3][k], need * bump)
                shades[j][k] = max(shades[j][k], 0.5 * bump)
    # Lifts and paths eased along each vine, so it rises and turns smoothly.
    reach = max(1, round(2 * trunk / step))
    for path in paths:
        path[3] = _eased(path[3], reach)
        path[1] = _eased(path[1], 2)
    shades = [_eased(shade, reach) for shade in shades]
    out = []
    for (_, xs, radii, lifts, _), shade in zip(paths, shades, strict=True):
        # Each stretch where the vine is: a split's and a tendril's run only part of the way.
        run: list[int] = []
        for k in range(len(ys) + 1):
            if k < len(ys) and radii[k] > 0.05 * trunk:
                run.append(k)
                continue
            if len(run) > 2:
                out.append(_Vine([(xs[m], ys[m]) for m in run], [radii[m] for m in run], [lifts[m] for m in run],
                                 [shade[m] for m in run], 1 + seed.uniform(-TINT, TINT)))
            run = []
    return out


def _eased(values: list[float], reach: int) -> list[float]:
    """The values averaged over `reach` points each side, nearer ones weighing more."""
    out = []
    for i in range(len(values)):
        total = weight = 0.0
        for k in range(max(0, i - reach), min(len(values), i + reach + 1)):
            w = 1 - abs(k - i) / (reach + 1)
            total += w * values[k]
            weight += w
        out.append(total / weight)
    return out


def _ends(vine: _Vine, face: _Face, bark, normal_scale: float) -> list[list[tuple]]:
    """The vine's runs on the face (a vine leaving the face and coming back is two) as segment
    ends, END's fields."""
    runs, run = [], []
    for (s, y), radius, lift, shade in zip(vine.points, vine.radii, vine.lifts, vine.shade, strict=True):
        wall = face.place(s, y)
        if wall is None:
            if len(run) > 1:
                runs.append(run)
            run = []
            continue
        off = radius * STAND + lift
        centre = tuple(w + n * off for w, n in zip(wall, face.normal, strict=True))
        run.append((centre, radius, shade, off / radius))
    if len(run) > 1:
        runs.append(run)
    out = []
    for run in runs:
        last = len(run) - 1
        length = 0.0
        ends = []
        for i, (centre, radius, shade, off) in enumerate(run):
            if i:
                length += math.dist(centre, run[i - 1][0])
            along = _unit(_sub(run[min(i + 1, last)][0], run[max(i - 1, 0)][0]))
            colour = tuple(min(1.0, c * vine.tint) * (1 - shade) for c in bark)
            ends.append((*centre, radius, *along, normal_scale, *face.normal, length, *colour, off))
        out.append(_tipped(ends))
    return out


def _tipped(ends: list[tuple]) -> list[tuple]:
    """The run with each end rounded off: a point TIP radii on, at TIP_RADIUS of the radius."""
    def tip(end, way):
        radius = end[3]
        centre = tuple(c + way * a * radius * TIP for c, a in zip(end[0:3], end[4:7], strict=True))
        return (*centre, radius * TIP_RADIUS, *end[4:11], end[11] + way * radius * TIP, *end[12:15],
                end[15] / TIP_RADIUS)
    return [tip(ends[0], -1), *ends, tip(ends[-1], 1)]


def segments(data: bytes, pattern: str, normal_scale: float, seed: str, regions: str | None = None
             ) -> tuple[bytes, int, list[str]]:
    """A room's segments, packed, their count, and a line for each card mesh with any; `seed`
    names the room, so each room's design is its own and the same at every install; `regions`
    names the textures of climbable patches of opaque cards (vines.region_rooms)."""
    models = zsi.Room.parse(data).models()
    if not models:
        return b"", 0, []
    model = cmb.Cmb.parse(data[models[0]:])
    out = bytearray()
    count = 0
    lines = []
    for number in _climbing(model, pattern):
        texture = model.textures[model.materials[model.meshes[number].material][0]]
        image = _game_image(model, texture)[1]
        bark = tuple(c + (g - c) * GOLD for c, g in zip(_palette(image, BARK), GOLDEN, strict=True))
        made = designs = 0
        region = bool(regions and re.search(regions, texture.name))
        for index, face in enumerate(_faces(model, number, region)):
            designed = _design(face, random.Random(f"{seed}:{number}:{index}"))
            designs += len(designed)
            for vine in designed:
                for ends in _ends(vine, face, bark, normal_scale):
                    for a, b in pairwise(ends):
                        out += END.pack(*a) + END.pack(*b)
                        made += 1
        if made:
            lines.append(f"{texture.name} (mesh {number}): {designs} vines, {made} segments")
            count += made
    return bytes(out), count, lines


def marker(data: bytes, number: int) -> tuple[bytes, int, float]:
    """The marker in the card mesh `number`'s material of the room `data`, the byte distance from
    its positions to its normals, and its normals' scale."""
    models = zsi.Room.parse(data).models()
    model = cmb.Cmb.parse(data[models[0]:])
    mesh = model.meshes[number]
    shape = model.shapes[mesh.shape]
    arrays = set(model.arrays(shape))
    if not {"position", "normal", "tex0"} <= arrays:
        raise RuntimeError("a climbing card without positions, normals or texture coordinates")
    record = bytearray(model.material_entry(mesh.material))
    record[cmb.MATERIAL_CULL] = cmb.CULL_NONE
    vertices: dict[str, list[tuple[float, ...]]] = {name: [] for name in arrays}

    def vertex(position, normal):
        vertices["position"].append(position)
        vertices["normal"].append(normal)
        vertices["tex0"].append((0.5, 0.5))
        if "color" in vertices:
            vertices["color"].append((MARKER_GREY, MARKER_GREY, MARKER_GREY, 1.0))

    for ring in (0.0, 1.0):
        for k in range(SIDES + 1):
            angle = 2 * math.pi * k / SIDES
            c, s = math.cos(angle), math.sin(angle)
            vertex((c, s, ring), (c, s, 0.0))
    indices = []
    for k in range(SIDES):
        a, b, c, d = k, k + 1, SIDES + 1 + k, SIDES + 2 + k
        indices += [a, c, d, a, d, b]
    first = len(vertices["position"])
    for ring in (2.0, 3.0):
        for side in (-1.0, 1.0):
            vertex((side, 0.0, ring), (0.0, 0.0, 1.0))
    indices += [first, first + 2, first + 3, first, first + 3, first + 1]
    built = cmb.Cmb.parse(model.alone([(number, bytes(record), vertices, indices)]))
    # The bark is drawn by its own shader, not from the card's texture: the marker carries a
    # small grey one in its place, which the pack does not replace.
    if built.textures and built.textures[0].format in (etc1.ETC1, etc1.ETC1A4):
        grey = [(128, 128, 128, 255)] * (MARKER_TEXTURE * MARKER_TEXTURE)
        built = cmb.Cmb.parse(built.with_image(0, MARKER_TEXTURE, MARKER_TEXTURE, 1, etc1.encode(
            grey, MARKER_TEXTURE, MARKER_TEXTURE, built.textures[0].format == etc1.ETC1A4)))
    made = built.shapes[built.meshes[0].shape]
    position, normal = made.attribute("position"), made.attribute("normal")
    if position.scale != 1.0 or position.start != 0 or built.vatr["position"][0] > built.vatr["normal"][0]:
        raise RuntimeError("the marker's positions are not unscaled floats first in its vertex data")
    distance = built.vatr["normal"][0] + normal.start - built.vatr["position"][0] - position.start
    return built.data, distance, normal.scale


def files(rooms: dict[str, bytes], pattern: str | None, ids: dict[str, int], regions: str | None = None
          ) -> tuple[dict[str, bytes], list[str]]:
    """The romfs files of the rooms' vine walls, by path, and a line for each room and scene with
    any; `ids` are the scene ids by scene file."""
    if not pattern:
        return {}, []
    # The marker wears the material of the largest lit card (one with normals): one marker for
    # every scene, the bark's look its own shader's.
    template = None
    best = 0
    for _, data in sorted(rooms.items()):
        models = zsi.Room.parse(data).models()
        if not models:
            continue
        model = cmb.Cmb.parse(data[models[0]:])
        for number in _climbing(model, pattern):
            shape = model.shapes[model.meshes[number].shape]
            if not {"position", "normal", "tex0"} <= set(model.arrays(shape)):
                continue
            size = len(ground_uv.triangles(model, shape))
            if size > best:
                template, best = (data, number), size
    if template is None:
        return {}, []
    made, distance, scale = marker(*template)
    out = {MARKER_PATH: made}
    by_scene: dict[str, list[bytes]] = {}
    counts: dict[str, int] = {}
    lines = []
    for path, data in sorted(rooms.items()):
        packed, count, found = segments(data, pattern, scale, path, regions)
        if count:
            scene = stairs.scene_of(path)
            by_scene.setdefault(scene, []).append(packed)
            counts[scene] = counts.get(scene, 0) + count
            lines += [f"{path}: {line}" for line in found]
    for scene, parts in sorted(by_scene.items()):
        if scene not in ids:
            raise RuntimeError(f"{scene}: not in the game's scene table")
        body = b"".join(parts)
        out[f"vines/tubes/{ids[scene]}.bin"] = MAGIC + struct.pack("<II", counts[scene], distance) + body
        lines.append(f"{scene} (scene {ids[scene]}): {counts[scene]} segments, {len(body) + 12} bytes")
    return out, lines


def _used(model: cmb.Cmb, number: int, size: tuple[int, int]
          ) -> tuple[set[int], set[int], list[tuple[int, int, int, int]]]:
    """The texture's columns and rows the card's wall faces wear (each triangle's span, wrapped
    into one repeat), and the texel boxes its sprites (the floor's small plant cards) wear."""
    mesh = model.meshes[number]
    shape = model.shapes[mesh.shape]
    triangles = ground_uv.triangles(model, shape)
    corners = vines._corners(model, shape, size, triangles)
    columns: set[int] = set()
    rows: set[int] = set()
    sprites = []
    for numbers in vines._components([c.position for c in corners], triangles):
        if vines._sprite(corners, triangles, numbers, size):
            texels = [corners[i].texel for n in numbers for i in triangles[n]]
            low = [math.floor(min(t[axis] for t in texels)) % size[axis] for axis in (0, 1)]
            high = [low[axis] + math.ceil(max(t[axis] for t in texels) - min(t[axis] for t in texels))
                    for axis in (0, 1)]
            sprites.append((low[0], low[1], high[0], high[1]))
            continue
        for n in numbers:
            texels = [corners[i].texel for i in triangles[n]]
            for axis, found in ((0, columns), (1, rows)):
                low = math.floor(min(t[axis] for t in texels) + 1e-6)
                high = math.ceil(max(t[axis] for t in texels) - 1e-6)
                found.update(k % size[axis] for k in range(low, min(high, low + size[axis])))
    return columns, rows, sprites


def _cleared(image: Image.Image, used: tuple[set[int], set[int], list[tuple[int, int, int, int]]],
             bark: bool = True) -> Image.Image:
    """The card's texture with its painted vines (the `used` columns and rows) cleared to plain
    bark: the wall's colour with a faint grain running up it, repeating every quarter of the
    texture so the card's pieces, which meet a quarter apart, join. Without `bark` they are cleared
    to nothing, so the room's own wall behind the card shows. The sprites' boxes keep the game's
    art, so the floor's plant cards that wear the same texture stay plants."""
    wall = _palette(image, WALL)
    width, height = image.width * CARD_SCALE, image.height * CARD_SCALE
    out = image.resize((width, height), Image.BILINEAR)
    period_x, period_y = width / 4, height / 4
    pixels = out.load()
    columns, rows, sprites = used

    def sprite(x: int, y: int) -> bool:
        return any(x0 <= x < x1 and y0 <= y < y1 for x0, y0, x1, y1 in sprites)

    for y in range(height):
        if y // CARD_SCALE not in rows:
            continue
        for x in range(width):
            if x // CARD_SCALE not in columns or sprite(x // CARD_SCALE, y // CARD_SCALE):
                continue
            if not bark:
                pixels[x, y] = (0, 0, 0, 0)
                continue
            u, v = math.tau * x / period_x, math.tau * y / period_y
            grain = (0.5 * math.sin(3 * u + 0.8 * math.sin(v)) + 0.3 * math.sin(7 * u + 1.7 + 0.5 * math.sin(2 * v))
                     + 0.2 * math.sin(13 * u + 0.4 * math.sin(3 * v + 1.1)))
            shade = 1 + GRAIN * grain
            pixels[x, y] = tuple(min(255, round(255 * c * shade)) for c in wall) + (255,)
    return out


def card_images(rooms: dict[str, bytes], pattern: str, pack: TexturePack | None,
                bark: str | None = None) -> dict[str, bytes]:
    """Pack images, by file name, that clear the climbing cards' painted vines, so only the 3D vines
    show: to plain bark for the textures `bark` matches (the Deku Tree's, whose bark the vines
    grow out of), to nothing for the rest, whose cards hang over the room's own wall; the rest of
    each texture (other cards' sprites) is the game's."""
    if pack is None:
        return {}
    found: dict[str, tuple[Image.Image, tuple[set[int], set[int], list]]] = {}
    barked: dict[str, bool] = {}
    for _, data in sorted(rooms.items()):
        models = zsi.Room.parse(data).models()
        if not models:
            continue
        model = cmb.Cmb.parse(data[models[0]:])
        for number in _climbing(model, pattern):
            texture = model.textures[model.materials[model.meshes[number].material][0]]
            first, image = _game_image(model, texture)
            name = pack.name(image, first, texture.format)
            barked[name] = bool(bark and re.search(bark, texture.name))
            columns, rows, sprites = _used(model, number, (texture.width, texture.height))
            if name in found:
                kept = found[name][1]
                kept[0].update(columns)
                kept[1].update(rows)
                kept[2].extend(sprites)
            else:
                found[name] = (image, (columns, rows, sprites))
    out = {}
    for name, (image, used) in found.items():
        png = io.BytesIO()
        _cleared(image, used, barked[name]).save(png, "PNG")
        out[name] = png.getvalue()
    return out
