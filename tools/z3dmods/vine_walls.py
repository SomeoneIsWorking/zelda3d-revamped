"""The climbing vine cards under the ivy, and the scenes table (docs/plans/3d-vegetation.md).

The climbing_vines option (patch/oot3d/options.toml) shows a climbing wall as the pack's card
alone, its joins fixed (pack_fixes), or as ivy grown over it (ivy.py). Under the ivy the card's
painting is hidden by the pack's variant ivy.VARIANT, which the app selects while the ivy is drawn:
an alpha-tested card's painted vines are cleared to nothing (`cleared_images`), so the room's own
wall shows between the leaves, its floor sprites kept; an opaque card's climbable patch (the set's
vines "regions", vines.region_rooms) is painted over with the wall beside it (`region_wall`).

Files, in the romfs:
- `vines/scenes.bin`: a byte a scene id (vine_walls.cpp, SCENE_BYTES of them): HAS_IVY when ivy.py
  grew ivy there, HAS_HANG when it hung stems there (ivy.py's `hang`) and HAS_LAWN when lawn.py
  laid a lawn there (the patch draws the lawn's marker only there: elsewhere the core has no lawn
  to draw in its place and would draw the marker's one white tuft).
"""

from __future__ import annotations

import io
import math
import re

from PIL import Image, ImageDraw, ImageStat

from z3dmods import cmb, ground_uv, pica_texture, vines, zsi
from z3dmods.stairs import _cross, _dot, _sub, _unit
from z3dmods.texture_pack import TexturePack

SCENES_PATH = "vines/scenes.bin"
SCENE_BYTES = 256
HAS_IVY = 0x10
HAS_HANG = 0x20
HAS_LAWN = 0x40
# A card's faces steeper than this (|normal.y|) are floors or ceilings, not the climbable wall.
STEEP = 0.7


def _climbing(model: cmb.Cmb, pattern: str):
    for number, mesh in enumerate(model.meshes):
        slot = model.materials[mesh.material][0]
        if slot >= 0 and re.search(pattern, model.textures[slot].name):
            yield number


def _game_image(model: cmb.Cmb, texture: cmb.Texture) -> tuple[bytes, Image.Image]:
    first = bytes(model.texture_data(texture)[:pica_texture.level_size(texture.width, texture.height,
                                                                        texture.format)])
    return first, pica_texture.decode(first, texture.width, texture.height, texture.format).convert("RGBA")


def region_wall(image: Image.Image, size: tuple[int, int], boxes: list[tuple[float, float, float, float]],
                wall: Image.Image) -> Image.Image:
    """An opaque card's painting `image` (of a texture of `size`) with the climbable patch it
    paints inside `boxes` (as region_painting's) given way to `wall`, the painting of the plain
    wall the patch stands in (the set's vines "region_walls"), stretched over the boxes' extent;
    the rest as it was, and scaled to the painting's mean light there: the room lights the patch
    for its painting, so the rock is as light as the painting was. The ivy over the patch then
    stands on the same rock as the walls beside it, as lit."""
    sx, sy = image.width / size[0], image.height / size[1]
    left, top = min(b[0] for b in boxes), min(b[1] for b in boxes)
    right, bottom = max(b[2] for b in boxes), max(b[3] for b in boxes)
    extent = (round(left * sx), round(top * sy), round(right * sx), round(bottom * sy))
    out = image.convert("RGBA")
    alpha = out.getchannel("A")
    plain = wall.convert("RGB").resize((extent[2] - extent[0], extent[3] - extent[1]), Image.LANCZOS)
    region = out.convert("L").crop(extent)
    light = ImageStat.Stat(region).mean[0] / max(1.0, ImageStat.Stat(plain.convert("L")).mean[0])
    plain = plain.point(lambda v: min(255, round(v * light)))
    painted = out.convert("RGB")
    painted.paste(plain, extent[:2])
    out = Image.composite(painted, out.convert("RGB"), _inside(image.size, size, boxes)).convert("RGBA")
    out.putalpha(alpha)
    return out


def stacked(image: Image.Image, size: tuple[int, int], boxes: list[list[float]]) -> Image.Image:
    """The texel `boxes` of a painting `image` (of a texture of `size`), one under the other."""
    sx, sy = image.width / size[0], image.height / size[1]
    parts = [image.crop((round(x0 * sx), round(y0 * sy), round(x1 * sx), round(y1 * sy))) for x0, y0, x1, y1 in boxes]
    out = Image.new(image.mode, (max(part.width for part in parts), sum(part.height for part in parts)))
    top = 0
    for part in parts:
        out.paste(part, (0, top))
        top += part.height
    return out


def _inside(extent: tuple[int, int], size: tuple[int, int], boxes: list[tuple[float, float, float, float]]
            ) -> Image.Image:
    """The texel `boxes` of a texture of `size`, drawn 255 on an image of `extent`."""
    inside = Image.new("L", extent, 0)
    sx, sy = extent[0] / size[0], extent[1] / size[1]
    draw = ImageDraw.Draw(inside)
    for x0, y0, x1, y1 in boxes:
        draw.rectangle((x0 * sx, y0 * sy, x1 * sx - 1, y1 * sy - 1), fill=255)
    return inside


def region_boxes(rooms: dict[str, bytes], pattern: str) -> dict[str, list[tuple[float, float, float, float]]]:
    """The texel boxes each climbable patch's texture is worn over, wrapped into one repeat, by
    texture name (the rooms as vines.region_rooms cut them)."""
    out: dict[str, list[tuple[float, float, float, float]]] = {}
    for _, data in sorted(rooms.items()):
        models = zsi.Room.parse(data).models()
        if not models:
            continue
        model = cmb.Cmb.parse(data[models[0]:])
        for number in _climbing(model, pattern):
            texture = model.textures[model.materials[model.meshes[number].material][0]]
            size = (texture.width, texture.height)
            for texels in _wall_texels(model, number, size, True):
                xs = [t[0] for t in texels]
                ys = [t[1] for t in texels]
                dx = math.floor(min(xs) / size[0]) * size[0]
                dy = math.floor(min(ys) / size[1]) * size[1]
                out.setdefault(texture.name, []).append((min(xs) - dx, min(ys) - dy, max(xs) - dx, max(ys) - dy))
    return out


def _wall_texels(model: cmb.Cmb, number: int, size: tuple[int, int], region: bool = False
                 ) -> list[tuple[tuple[float, float], ...]]:
    """The texels of the card mesh's wall triangles (floors, ceilings and sprites left out), of a
    texture of `size`; `region` for a climbable patch of an opaque card (vines.region_rooms)."""
    mesh = model.meshes[number]
    shape = model.shapes[mesh.shape]
    if "tex0" not in model.arrays(shape):
        return []
    triangles = ground_uv.triangles(model, shape)
    corners = vines._corners(model, shape, size, triangles)
    out = []
    for numbers in vines._components([c.position for c in corners], triangles):
        if vines._sprite(corners, triangles, numbers, size, region):
            continue
        for n in numbers:
            a, b, c = (corners[i] for i in triangles[n])
            normal = _cross(_sub(b.position, a.position), _sub(c.position, a.position))
            if _dot(normal, normal) < 1e-12:
                continue
            normal = _unit(normal)
            if abs(normal[1]) > STEEP:
                continue
            out.append((a.texel, b.texel, c.texel))
    return out


def textures(rooms: dict[str, bytes], pattern: str) -> dict[str, tuple[cmb.Texture, bytes, Image.Image]]:
    """The climbing cards' textures by name: the texture, its first level's data, decoded."""
    out = {}
    for _, data in sorted(rooms.items()):
        models = zsi.Room.parse(data).models()
        if not models:
            continue
        model = cmb.Cmb.parse(data[models[0]:])
        for number in _climbing(model, pattern):
            texture = model.textures[model.materials[model.meshes[number].material][0]]
            if texture.name not in out:
                first, image = _game_image(model, texture)
                out[texture.name] = (texture, first, image)
    return out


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


def _cleared(image: Image.Image, used: tuple[set[int], set[int], list[tuple[int, int, int, int]]]) -> Image.Image:
    """The card's texture with its painted vines (the `used` columns and rows) cleared to nothing,
    so the room's own wall behind the card shows; the sprites' boxes keep the game's art, so the
    floor's plant cards that wear the same texture stay plants."""
    out = image.convert("RGBA")
    pixels = out.load()
    columns, rows, sprites = used

    def sprite(x: int, y: int) -> bool:
        return any(x0 <= x < x1 and y0 <= y < y1 for x0, y0, x1, y1 in sprites)

    for y in rows:
        for x in columns:
            if not sprite(x, y):
                pixels[x, y] = (0, 0, 0, 0)
    return out


def cleared_images(rooms: dict[str, bytes], pattern: str, pack: TexturePack) -> dict[str, bytes]:
    """Pack images, by file name, of the climbing cards (textures `pattern` names) with their
    painted vines cleared to nothing (`_cleared`); the rest of each texture is the game's."""
    found: dict[str, tuple[Image.Image, tuple[set[int], set[int], list]]] = {}
    for _, data in sorted(rooms.items()):
        models = zsi.Room.parse(data).models()
        if not models:
            continue
        model = cmb.Cmb.parse(data[models[0]:])
        for number in _climbing(model, pattern):
            texture = model.textures[model.materials[model.meshes[number].material][0]]
            first, image = _game_image(model, texture)
            name = pack.name(image, first, texture.format)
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
        _cleared(image, used).save(png, "PNG")
        out[name] = png.getvalue()
    return out


def scenes(ivy: set[int], hang: set[int], lawn: set[int]) -> bytes:
    """The scenes table: whether each scene id has ivy, hanging stems or a lawn."""
    out = bytearray(SCENE_BYTES)
    for scene in lawn:
        out[scene] |= HAS_LAWN
    for scene in ivy:
        out[scene] |= HAS_IVY
    for scene in hang:
        out[scene] |= HAS_HANG
    return bytes(out)
