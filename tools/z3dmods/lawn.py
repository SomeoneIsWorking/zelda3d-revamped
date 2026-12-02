"""Lawn grass the patched game draws itself near the camera (patch/oot3d/lawn_grass.cpp).

Tufts stand over the rooms' green repeating ground (an opaque floor mapped by ground_uv whose
texture is green), on faces gentler than STEEPEST, one to TUFT_AREA square units. Each wears one
colour of a palette the whole game shares: the ground's vertex colour where the tuft stands and
its texture's mean colour. The tufts' models, one a palette colour, draw in the ground's own
material with that vertex colour on a flat texture of that mean, so the material's combiner
makes of them what it makes of the ground.

Files, in the romfs:
- `grass/scenes.bin`: u32 count, then for each scene id its table's size (0 for none) and the
  system arena block each of its first ROOMS rooms takes loaded, all u32: three times the room's
  largest installed file (decomp docs/notes/arena.md).
- `grass/<scene id>.bin`, a scene's table: u32 count, u16 columns, u16 rows, f32 x and z of the
  grid's corner, f32 cell side; a u32 a cell, rows of columns, its first tuft, and one past the
  last tuft; then the tufts sorted by cell, TUFT_SIZE bytes each: u8 x and z within the cell in
  256ths of it, s16 y, u8 colour (high nibble) and turn about y in 16ths (low nibble).
- `grass/tufts.bin`: u32 count, a u32 offset and u32 size a model, then the models' CMBs.
"""

from __future__ import annotations

import functools
import math
import random
import struct
from dataclasses import dataclass

from PIL import ImageStat

from z3dmods import cmb, etc1, grass, ground_uv, pica_texture, stairs, zsi

SCENES_PATH = "grass/scenes.bin"
MODELS_PATH = "grass/tufts.bin"
# Ground (square world units) to a tuft, and the most bytes a scene's table takes of the system
# arena, about a sixth of what Hyrule Field leaves free.
TUFT_AREA = 400.0
MOST_BYTES = 0x100000
TUFT_SIZE = 5
# Blades a tuft, standing within this radius in world units.
BLADES = 80
RADIUS = 9.0
# A blade's height and root width, in world units.
HEIGHT = (5.0, 13.0)
WIDTH = (1.2, 2.4)
STEEPEST = math.radians(35)
# Colours of the palette, a nibble's worth.
PALETTE = 16
TURNS = 16
# A table's cell side, in world units.
CELL = 128.0
# A green texture's green channel outweighs red and blue by this much.
GREEN = 1.1
FLAT_SIDE = 8
_DECODED = (pica_texture.ETC1, pica_texture.ETC1A4, pica_texture.RGBA4)
_ARRAYS = {"position", "normal", "color", "tex0"}
_FIT_SAMPLE = 20000
_FIT_ROUNDS = 12


@dataclass(frozen=True)
class Tuft:
    x: float
    y: float
    z: float
    # The ground's vertex colour, then its texture's mean colour.
    color: tuple[float, float, float, float, float, float]


def _mean_rgb(model: cmb.Cmb, texture: cmb.Texture) -> tuple[float, float, float] | None:
    """The mean colour of the game's image of the texture, each channel 0 to 1."""
    pixels = model.texture_data(texture)
    if pixels is None or texture.format not in _DECODED:
        return None
    level = pixels[:pica_texture.level_size(texture.width, texture.height, texture.format)]
    return _mean_of(bytes(level), texture.width, texture.height, texture.format)


# Rooms share their ground textures.
@functools.cache
def _mean_of(level: bytes, width: int, height: int, form: int) -> tuple[float, float, float]:
    red, green, blue = ImageStat.Stat(pica_texture.decode(level, width, height, form).convert("RGB")).mean
    return red / 255, green / 255, blue / 255


def lawns(model: cmb.Cmb) -> list[int]:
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
        mean = _mean_rgb(model, texture)
        if mean and mean[1] > GREEN * mean[0] and mean[1] > GREEN * mean[2] and ground_uv.ground(model, texture):
            out.append(number)
    return out


def _model(data: bytes) -> cmb.Cmb | None:
    models = zsi.Room.parse(data).models()
    return cmb.Cmb.parse(data[models[0]:]) if models else None


def tufts(data: bytes, seed: str) -> list[Tuft]:
    """The tufts over a room's lawns."""
    model = _model(data)
    out: list[Tuft] = []
    pick = random.Random(seed)
    for number in lawns(model) if model else ():
        shape = model.shapes[model.meshes[number].shape]
        arrays = set(model.arrays(shape))
        positions = model.vertices(shape, "position")
        colors = model.vertices(shape, "color") if "color" in arrays else None
        mean = _mean_rgb(model, model.textures[model.materials[model.meshes[number].material][0]])
        faces = []
        for corners in ground_uv.triangles(model, shape):
            a, b, c = (positions[i] for i in corners)
            u = [b[k] - a[k] for k in range(3)]
            v = [c[k] - a[k] for k in range(3)]
            normal = (u[1] * v[2] - u[2] * v[1], u[2] * v[0] - u[0] * v[2], u[0] * v[1] - u[1] * v[0])
            area = math.hypot(*normal)
            if area and abs(normal[1]) / area >= math.cos(STEEPEST):
                faces.append((corners, abs(normal[1]) / 2))
        if not faces:
            continue
        count = round(sum(seen for _, seen in faces) / TUFT_AREA)
        for corners, _ in pick.choices(faces, weights=[seen for _, seen in faces], k=count):
            b1, b2 = pick.random(), pick.random()
            if b1 + b2 > 1:
                b1, b2 = 1 - b1, 1 - b2

            def at(values, corners=corners, b1=b1, b2=b2) -> tuple[float, ...]:
                p, q, r = (values[i] for i in corners)
                return tuple(x + b1 * (y - x) + b2 * (z - x) for x, y, z in zip(p, q, r, strict=True))

            x, y, z = at(positions)
            ground = at(colors)[:3] if colors else (1.0, 1.0, 1.0)
            out.append(Tuft(x, y, z, (*ground, *mean)))
    return out


def palette(colors: list[tuple[float, ...]], count: int = PALETTE) -> list[tuple[float, ...]]:
    """`count` colours that stand for `colors` (k-means from luminance quantiles)."""
    sample = random.Random(0).sample(colors, min(len(colors), _FIT_SAMPLE))
    ordered = sorted(sample, key=sum)
    centres = [ordered[(2 * i + 1) * len(ordered) // (2 * count)] for i in range(count)]
    for _ in range(_FIT_ROUNDS):
        groups: list[list[tuple[float, ...]]] = [[] for _ in centres]
        for color in sample:
            groups[nearest(centres, color)].append(color)
        centres = [tuple(sum(c[k] for c in group) / len(group) for k in range(len(group[0]))) if group else centre
                   for group, centre in zip(groups, centres, strict=True)]
    return centres


def nearest(centres: list[tuple[float, ...]], color: tuple[float, ...]) -> int:
    return min(range(len(centres)), key=lambda i: sum((a - b) ** 2 for a, b in zip(centres[i], color, strict=True)))


def models(template: bytes, colors: list[tuple[float, ...]]) -> bytes:
    """The models file: a tuft in each colour, in the material of the template room's first lawn."""
    model = _model(template)
    number = lawns(model)[0]
    mesh = model.meshes[number]
    arrays = set(model.arrays(model.shapes[mesh.shape]))
    record = bytearray(model.material_entry(mesh.material))
    record[cmb.MATERIAL_CULL] = cmb.CULL_NONE
    texture = model.textures[model.materials[mesh.material][0]]
    up = (0.0, 1.0, 0.0) if "normal" in arrays else None
    out = []
    for color in colors:
        vertices: dict[str, list[tuple[float, ...]]] = {name: [] for name in arrays}
        indices: list[int] = []
        pick = random.Random(len(out))
        rgba = (*color[:3], 1.0)
        texel = (*(round(255 * c) for c in color[3:]), 255)
        flat = etc1.encode([texel] * FLAT_SIDE * FLAT_SIDE, FLAT_SIDE, FLAT_SIDE,
                           texture.format == pica_texture.ETC1A4)
        for _ in range(BLADES):
            reach = RADIUS * math.sqrt(pick.random())
            turn = pick.uniform(0, 2 * math.pi)
            grass.blade(vertices, indices, pick, (reach * math.cos(turn), 0.0, reach * math.sin(turn)),
                        pick.uniform(*HEIGHT), WIDTH, (rgba, rgba), up, ((0.5, 0.5), (0.5, 0.5)))
        alone = cmb.Cmb.parse(model.alone([(number, bytes(record), vertices, indices)]))
        out.append(alone.with_image(0, FLAT_SIDE, FLAT_SIDE, 1, flat))
    head = bytearray(struct.pack("<I", len(out)))
    at = 4 + 8 * len(out)
    body = bytearray()
    for data in out:
        # Each model on a boundary a file of its own would start on.
        body.extend(bytes(-(at + len(body)) % cmb.TEXTURE_ALIGN))
        head.extend(struct.pack("<II", at + len(body), len(data)))
        body.extend(data)
    return bytes(head + body)


def table(scene: list[Tuft], colors: list[tuple[float, ...]], seed: str) -> bytes:
    """A scene's table of its tufts, thinned evenly to MOST_BYTES."""
    pick = random.Random(seed)
    low_x = min(t.x for t in scene)
    low_z = min(t.z for t in scene)
    columns = int((max(t.x for t in scene) - low_x) // CELL) + 1
    rows = int((max(t.z for t in scene) - low_z) // CELL) + 1

    def cell(t: Tuft) -> int:
        return int((t.z - low_z) // CELL) * columns + int((t.x - low_x) // CELL)

    head = struct.calcsize("<IHHfff") + 4 * (columns * rows + 1)
    most = (MOST_BYTES - head) // TUFT_SIZE
    if len(scene) > most:
        scene = pick.sample(scene, most)

    ordered = sorted(scene, key=cell)
    starts = [0] * (columns * rows + 1)
    for t in ordered:
        starts[cell(t) + 1] += 1
    for i in range(1, len(starts)):
        starts[i] += starts[i - 1]
    out = bytearray(struct.pack("<IHHfff", len(ordered), columns, rows, low_x, low_z, CELL))
    out.extend(struct.pack(f"<{len(starts)}I", *starts))
    for t in ordered:
        x = min(255, int((t.x - low_x) % CELL * 256 / CELL))
        z = min(255, int((t.z - low_z) % CELL * 256 / CELL))
        out.extend(struct.pack("<BBhB", x, z, round(t.y), nearest(colors, t.color) << 4 | pick.randrange(TURNS)))
    return bytes(out)


# A loaded room's system arena block, to its file (decomp docs/notes/arena.md), and the rooms a
# scene's entry lists.
ROOM_BLOCK = 3
ROOMS = 16


def scenes(entries: dict[int, tuple[int, list[int]]]) -> bytes:
    """The scenes file: u32 count, then for each scene id its table's size and its rooms' blocks."""
    count = max(entries) + 1
    out = bytearray(struct.pack("<I", count))
    for i in range(count):
        size, blocks = entries.get(i, (0, []))
        out.extend(struct.pack(f"<I{ROOMS}I", size, *blocks, *[0] * (ROOMS - len(blocks))))
    return bytes(out)


def files(rooms: dict[str, bytes], installed: dict[str, int],
          ids: dict[str, int]) -> tuple[dict[str, bytes], list[str]]:
    """The romfs files of the rooms' lawns, by path, and a line for each scene with one; `installed`
    are the largest room files the install writes, by path, and `ids` the scene ids by scene file."""
    by_scene: dict[str, list[Tuft]] = {}
    template, most = None, 0
    for path, data in sorted(rooms.items()):
        found = tufts(data, path)
        if found:
            by_scene.setdefault(stairs.scene_of(path), []).extend(found)
        if len(found) > most:
            template, most = data, len(found)
    if template is None:
        return {}, []
    colors = palette([t.color for scene in by_scene.values() for t in scene])
    out = {MODELS_PATH: models(template, colors)}
    lines = []
    sizes = {}
    for scene, found in sorted(by_scene.items()):
        if scene not in ids:
            raise RuntimeError(f"{scene}: not in the game's scene table")
        data = table(found, colors, scene)
        out[f"grass/{ids[scene]}.bin"] = data
        kept = struct.unpack_from("<I", data)[0]
        blocks = [0] * ROOMS
        for path, size in installed.items():
            if stairs.scene_of(path) == scene:
                if stairs.room_of(path) >= ROOMS:
                    raise RuntimeError(f"{path}: past the {ROOMS} rooms a lawn scene lists")
                blocks[stairs.room_of(path)] = ROOM_BLOCK * size
        sizes[ids[scene]] = (len(data), blocks)
        lines.append(f"{scene} (scene {ids[scene]}): {kept} tufts of {len(found)}, {len(data)} bytes")
    out[SCENES_PATH] = scenes(sizes)
    return out, lines
