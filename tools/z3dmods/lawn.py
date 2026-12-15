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
from collections.abc import Callable

import numpy as np
from PIL import ImageStat

from z3dmods import cmb, cores, etc1, grass, ground_uv, pica_texture, stairs, zsi

MARKER_PATH = "grass/marker.cmb"
# Ground (square world units) to a tuft.
TUFT_AREA = 400.0
TUFT = np.dtype([("x", "<f4"), ("y", "<f4"), ("z", "<f4"), ("color", "u1", 3), ("turn", "u1")])
TUFT_SIZE = TUFT.itemsize
# A tuft's root and colour, as tufts gives them.
TUFT_VALUES = 6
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
        texture = model.textures[slot]
        mean = _mean_rgb(model, texture)
        if not (mean and mean[1] > GREEN * mean[0] and mean[1] > GREEN * mean[2] and ground_uv.ground(model, texture)):
            continue
        if ground_uv.floor(model.vertices(shape, "position"), ground_uv.triangles(model, shape)):
            out.append(number)
    return out


def _model(data: bytes) -> cmb.Cmb | None:
    models = zsi.Room.parse(data).models()
    return cmb.Cmb.parse(data[models[0]:]) if models else None


def tufts(data: bytes, seed: str) -> np.ndarray:
    """The tufts over a room's lawns, one row each: x, y and z of its root, then its colour, the
    ground's vertex colour times its texture's mean colour."""
    model = _model(data)
    out = [np.empty((0, TUFT_VALUES))]
    pick = random.Random(seed)
    for number in lawns(model) if model else ():
        shape = model.shapes[model.meshes[number].shape]
        arrays = set(model.arrays(shape))
        positions = np.array(model.vertices(shape, "position"))
        colors = np.array(model.vertices(shape, "color")) if "color" in arrays else None
        mean = _mean_rgb(model, model.textures[model.materials[model.meshes[number].material][0]])
        triangles = ground_uv.triangles(model, shape)
        if not triangles:
            continue
        points = positions[np.array(triangles)]
        u, v = points[:, 1] - points[:, 0], points[:, 2] - points[:, 0]
        normals = zip(*((u[:, 1] * v[:, 2] - u[:, 2] * v[:, 1]).tolist(), (u[:, 2] * v[:, 0] - u[:, 0] * v[:, 2]).tolist(),
                        (u[:, 0] * v[:, 1] - u[:, 1] * v[:, 0]).tolist()), strict=True)
        faces = [(corners, abs(normal[1]) / 2) for corners, normal in zip(triangles, normals, strict=True)
                 if (area := math.hypot(*normal)) and abs(normal[1]) / area >= math.cos(STEEPEST)]
        if not faces:
            continue
        count = round(sum(seen for _, seen in faces) / TUFT_AREA)
        chosen, across = [], []
        for corners, _ in pick.choices(faces, weights=[seen for _, seen in faces], k=count):
            b1, b2 = pick.random(), pick.random()
            if b1 + b2 > 1:
                b1, b2 = 1 - b1, 1 - b2
            chosen.append(corners)
            across.append((b1, b2))
        if not chosen:
            continue
        index = np.array(chosen)
        b1, b2 = np.array(across).T[:, :, None]

        def at(values: np.ndarray, index: np.ndarray = index, b1: np.ndarray = b1, b2: np.ndarray = b2) -> np.ndarray:
            p, q, r = values[index[:, 0]], values[index[:, 1]], values[index[:, 2]]
            return p + b1 * (q - p) + b2 * (r - p)

        ground = at(colors)[:, :3] if colors is not None else np.ones((len(chosen), 3))
        out.append(np.hstack((at(positions), ground * np.array(mean))))
    return np.concatenate(out)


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


def table(scene: np.ndarray, seed: str) -> bytes:
    """A scene's table of its tufts (tufts' rows)."""
    pick = random.Random(seed)
    x, z = scene[:, 0], scene[:, 2]
    low_x, low_z = float(x.min()), float(z.min())
    columns = int((float(x.max()) - low_x) // CELL) + 1
    rows = int((float(z.max()) - low_z) // CELL) + 1
    cells = ((z - low_z) // CELL).astype(np.int64) * columns + ((x - low_x) // CELL).astype(np.int64)
    ordered = scene[np.argsort(cells, kind="stable")]
    starts = np.concatenate(([0], np.cumsum(np.bincount(cells, minlength=columns * rows))))
    out = bytearray(struct.pack("<IHHfff", len(ordered), columns, rows, low_x, low_z, CELL))
    out.extend(starts.astype("<u4").tobytes())
    records = np.empty(len(ordered), TUFT)
    for name, column in zip(("x", "y", "z"), ordered[:, :3].T, strict=True):
        records[name] = column
    records["color"] = np.minimum(255, np.round(255 * ordered[:, 3:] / MARKER_GREY))
    records["turn"] = [pick.randrange(256) for _ in range(len(ordered))]
    out.extend(records.tobytes())
    return bytes(out)


def _scene(item: tuple[str, list[tuple[str, bytes]]]) -> tuple[list[int], bytes, int]:
    """A scene's tufts over its rooms (path and data): counted room by room, its table and its
    tufts; an empty table without any."""
    scene, rooms = item
    found = [tufts(data, path) for path, data in rooms]
    laid = np.concatenate(found)
    return [len(room) for room in found], table(laid, scene) if len(laid) else b"", len(laid)


def files(rooms: dict[str, bytes], ids: dict[str, int]) -> tuple[dict[str, bytes], set[int], list[str]]:
    """The romfs files of the rooms' lawns, by path, the ids of the scenes with one, and a line for
    each; `ids` are the scene ids by scene file."""
    return files_later(rooms, ids)()


def files_later(rooms: dict[str, bytes], ids: dict[str, int]
                ) -> Callable[[], tuple[dict[str, bytes], set[int], list[str]]]:
    """files() begun now (cores.each_later), beside the install's other rooms; the returned call
    finishes it."""
    by_scene: dict[str, list[tuple[str, bytes]]] = {}
    for path, data in sorted(rooms.items()):
        by_scene.setdefault(stairs.scene_of(path), []).append((path, data))
    # Each scene's tufts are seeded by its rooms' paths alone: the scenes are made apart.
    laying = cores.each_later(_scene, by_scene.items())
    return lambda: _files(rooms, ids, by_scene, dict(zip(by_scene, laying(), strict=True)))


def _files(rooms: dict[str, bytes], ids: dict[str, int], by_scene: dict[str, list[tuple[str, bytes]]],
           made: dict) -> tuple[dict[str, bytes], set[int], list[str]]:
    counts = {path: count for scene, (counted, _, _) in made.items()
              for (path, _), count in zip(by_scene[scene], counted, strict=True)}
    template, most = None, 0
    for path, data in sorted(rooms.items()):
        if counts[path] > most:
            template, most = data, counts[path]
    if template is None:
        return {}, set(), []
    out = {MARKER_PATH: marker(template)}
    lines = []
    laid = sorted(scene for scene, (_, _, count) in made.items() if count)
    for scene in laid:
        if scene not in ids:
            raise RuntimeError(f"{scene}: not in the game's scene table")
        _, data, count = made[scene]
        out[f"grass/{ids[scene]}.bin"] = data
        lines.append(f"{scene} (scene {ids[scene]}): {count} tufts, {len(data)} bytes")
    return out, {ids[scene] for scene in laid}, lines

