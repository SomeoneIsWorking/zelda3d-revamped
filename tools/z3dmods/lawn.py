"""Lawn grass the z3d app's renderer draws over the rooms' grass (patch/oot3d/lawn_grass.cpp,
the core's video_core/lawn.h).

Tufts stand over the rooms' green repeating ground (an opaque floor mapped by ground_uv whose
texture is green), on faces gentler than STEEPEST, one to TUFT_AREA square units. A tuft's colour
is the ground's vertex colour where it stands times its texture's mean colour: the marker's
blades are MARKER_GREY on a white texture in the ground's material, and the renderer multiplies
the colour the game's shader makes of them by the tuft's, stored divided by MARKER_GREY.

Files, in the romfs:
- `grass/<scene id>.bin`, a scene's tufts for the app: u32 count, u16 columns, u16 rows, f32 x
  and z of the grid's corner, f32 cell side; a u32 a cell, rows of columns, its first tuft, and one
  past the last tuft; then the tufts sorted by cell, TUFT_SIZE bytes each: f32 x, y and z of the
  root, u8 red, green and blue, u8 turn about y in 256ths of a turn.
- `grass/marker.cmb`: one tuft of BLADES grey blades in the lawn's material, in a random order
  so the renderer's first blades of it are a thinner tuft of the same spread.
"""

from __future__ import annotations

import functools
import math
import random
import struct
from dataclasses import dataclass

from PIL import ImageStat

from z3dmods import cmb, etc1, grass, ground_uv, pica_texture, stairs, zsi

MARKER_PATH = "grass/marker.cmb"
# Ground (square world units) to a tuft.
TUFT_AREA = 400.0
TUFT = struct.Struct("<fffBBBB")
TUFT_SIZE = TUFT.size
# Blades a tuft, standing within this radius in world units.
BLADES = 80
RADIUS = 9.0
# A blade's height and root width, in world units.
HEIGHT = (5.0, 13.0)
WIDTH = (1.2, 2.4)
STEEPEST = math.radians(35)
# A table's cell side, in world units.
CELL = 128.0
# A green texture's green channel outweighs red and blue by this much.
GREEN = 1.1
FLAT_SIDE = 8
# The marker's blades are this grey, so the lit tips grass.blade makes stay under its clamp at 1;
# the tufts' colours are that much brighter.
MARKER_GREY = 1.0 / grass.TIP_LIGHT
_DECODED = (pica_texture.ETC1, pica_texture.ETC1A4, pica_texture.RGBA4)
_ARRAYS = {"position", "normal", "color", "tex0"}


@dataclass(frozen=True)
class Tuft:
    x: float
    y: float
    z: float
    # The ground's vertex colour times its texture's mean colour.
    color: tuple[float, float, float]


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
            out.append(Tuft(x, y, z, tuple(g * m for g, m in zip(ground, mean, strict=True))))
    return out


def _lawn_material(template: bytes) -> tuple[cmb.Cmb, int, set[str], bytearray]:
    """The template room's model, its first lawn mesh, that mesh's arrays and its material, both sides drawn."""
    model = _model(template)
    number = lawns(model)[0]
    mesh = model.meshes[number]
    record = bytearray(model.material_entry(mesh.material))
    record[cmb.MATERIAL_CULL] = cmb.CULL_NONE
    return model, number, set(model.arrays(model.shapes[mesh.shape])), record


def marker(template: bytes) -> bytes:
    """The marker: a tuft of grey blades at the origin, in the template room's lawn material."""
    model, number, arrays, record = _lawn_material(template)
    texture = model.textures[model.materials[model.meshes[number].material][0]]
    vertices: dict[str, list[tuple[float, ...]]] = {name: [] for name in arrays}
    indices: list[int] = []
    pick = random.Random(0)
    base = (MARKER_GREY, MARKER_GREY, MARKER_GREY, 1.0)
    up = (0.0, 1.0, 0.0) if "normal" in arrays else None
    for _ in range(BLADES):
        reach = RADIUS * math.sqrt(pick.random())
        turn = pick.uniform(0, 2 * math.pi)
        grass.blade(vertices, indices, pick, (reach * math.cos(turn), 0.0, reach * math.sin(turn)),
                    pick.uniform(*HEIGHT), WIDTH, (base, base), up, ((0.5, 0.5), (0.5, 0.5)))
    flat = etc1.encode([(255, 255, 255, 255)] * FLAT_SIDE * FLAT_SIDE, FLAT_SIDE, FLAT_SIDE,
                       texture.format == pica_texture.ETC1A4)
    alone = cmb.Cmb.parse(model.alone([(number, bytes(record), vertices, indices)]))
    return alone.with_image(0, FLAT_SIDE, FLAT_SIDE, 1, flat)


def table(scene: list[Tuft], seed: str) -> bytes:
    """A scene's table of its tufts."""
    pick = random.Random(seed)
    low_x = min(t.x for t in scene)
    low_z = min(t.z for t in scene)
    columns = int((max(t.x for t in scene) - low_x) // CELL) + 1
    rows = int((max(t.z for t in scene) - low_z) // CELL) + 1

    def cell(t: Tuft) -> int:
        return int((t.z - low_z) // CELL) * columns + int((t.x - low_x) // CELL)

    ordered = sorted(scene, key=cell)
    starts = [0] * (columns * rows + 1)
    for t in ordered:
        starts[cell(t) + 1] += 1
    for i in range(1, len(starts)):
        starts[i] += starts[i - 1]
    out = bytearray(struct.pack("<IHHfff", len(ordered), columns, rows, low_x, low_z, CELL))
    out.extend(struct.pack(f"<{len(starts)}I", *starts))
    for t in ordered:
        out.extend(TUFT.pack(t.x, t.y, t.z, *(min(255, round(255 * c / MARKER_GREY)) for c in t.color),
                             pick.randrange(256)))
    return bytes(out)


def files(rooms: dict[str, bytes], ids: dict[str, int]) -> tuple[dict[str, bytes], list[str]]:
    """The romfs files of the rooms' lawns, by path, and a line for each scene with one; `ids` are
    the scene ids by scene file."""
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
    out = {MARKER_PATH: marker(template)}
    lines = []
    for scene, found in sorted(by_scene.items()):
        if scene not in ids:
            raise RuntimeError(f"{scene}: not in the game's scene table")
        data = table(found, scene)
        out[f"grass/{ids[scene]}.bin"] = data
        lines.append(f"{scene} (scene {ids[scene]}): {len(found)} tufts, {len(data)} bytes")
    return out, lines
