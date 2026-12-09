"""Climbing vine walls the z3d app's renderer draws in relief: the "Inflated" choice of the
climbing_vines option and its default (patch/oot3d/options.toml; the core's
VideoCore::VineStyle::Relief, patch/oot3d/vine_walls.cpp). The designed bark vines, its "Custom"
choice, are vine_tubes.py.

A wall's card paints a web of vines on an alpha-tested texture over the tree's wall. Its painting is
inflated as it is: each opaque texel stands out of the card by a round profile of its distance d to
the painting's edge, `LIFT * RADIUS * sqrt(1 - (1 - d / RADIUS)^2)`, capped at d = RADIUS: an
ellipse LIFT times as tall as it is wide, so a vine stands off the wall about as far as it is wide
and its side is steep enough to show as a round silhouette when the wall is seen at a slant, and a
thick mass of them is a rounded cushion. The relief is a mesh of square cells of the
card's texture (CELL texels a side, merged up to MERGED where the whole cell stands at RADIUS) over
the texels the painting covers; a clear texel has none, so the tree's wall shows between the vines
as the card shows it. The renderer draws each cell with the card's own texture and colour, alpha
tested as the card is, shaded from a normal map of the same relief (with the painting's shading as
a little grain, its creases darker and darkest where a vine meets the wall, CONTACT) that the install
gives the card's texture as a pack normal map (`maps`), and casts its shadow onto the wall behind the
card (`WALL`, measured per triangle), multiplied onto it.
The card is drawn as the game draws it, under the relief. Collision is not touched.

The painting inflated is the pack's image with its fixes (pack_fixes, the joins of the card's
pieces), or the game's own texture without a pack.

A texture that is not square is inflated stretched to a square of its longer side: the renderer
steps a cell's texture coordinates as far across as down, so the cells are square in that frame.

Files, in the romfs:
- `vines/relief/marker<n>.cmb`: two cells, each the corners (x, y) of the unit square at z 0 (the
  relief) and 1 (its shadow), the second's at z 2 and 3, in the material of a climbing card: the
  first card of each scene whose first card wears a texture no earlier scene's does, numbered
  from 1. The renderer draws a scene's cells with its marker's texture, so a scene's cards share
  one texture's art (the Deku Tree's three are one painting at two sizes, with and without its
  sprite column; the Forest Temple's two are one).
- `vines/scenes.bin`: a byte a scene id (vine_walls.cpp, SCENE_BYTES of them): its marker's number
  in the low bits (MARKER_BITS, 0 for none), HAS_IVY when ivy.py grew ivy there and HAS_HANG when it
  hung stems there (ivy.py's `hang`).
- `vines/relief/<scene id>.bin`: MAGIC, u32 instance count, u32 the byte distance from the marker's
  positions to its normals in its vertex data; then each instance, two cells (VideoCore::
  VineInstance), each 16 f32: the card's point at the cell's first corner and the wall's distance
  behind it; the cell's edge along the texture's columns and the first corner's u; its edge along
  the rows and the first corner's v; then four words of bits (`_bits`): the first two corners'
  heights off the card and the last two's (12 bits each up to HEIGHT_RANGE world units, in the
  order first, across, down, far), the card's vertex colour (8 bits each), and the cell's u step,
  negative when the way out of the card is the rows across the columns.
"""

from __future__ import annotations

import io
import math
import random
import re
import struct
from dataclasses import dataclass

from PIL import Image, ImageChops, ImageDraw, ImageFilter, ImageMath

from z3dmods import cmb, ground_uv, pica_texture, stairs, vines, zsi
from z3dmods.stairs import _cross, _dot, _sub, _unit

MARKER_PATH = "vines/relief/marker{}.cmb"
SCENES_PATH = "vines/scenes.bin"
SCENE_BYTES = 256
MARKER_BITS = 0x0F
# A table's distance to its marker's normals when the marker has none: past any vertex array.
NO_NORMALS = 0x80000000
HAS_IVY = 0x10
HAS_HANG = 0x20
MAGIC = b"VIN1"
MARKER_GREY = 0.5
CELL_FORMAT = struct.Struct("<16f")
# The vines' round profile: how far in from the painting's edge it rounds (texels of the card's
# texture; most stems are 6 to 10 wide), and how much taller than wide it is.
RADIUS = 5.0
LIFT = 1.8
# The relief's cells, texels a side: the finest, and the largest merged where all stands at RADIUS.
CELL = 2
MERGED = 8
# A merged cell's corners give every height inside it within this many texels.
FIT = 0.3
# Heights are packed 12 bits each up to this many world units.
HEIGHT_RANGE = 16.0
# The painting's own shading as grain in the normal map: its height in texels.
GRAIN = 0.6
# Creases: how much darker where the relief lies below its surroundings, per texel below.
CREASE = 0.25
# Contact: the relief's foot, up to this share of its full height, darkened towards the wall.
CONTACT = 0.35
# The wall behind a card: looked for this far (world units) behind each triangle, else this far.
WALL_REACH = 8.0
WALL = 1.5
# A card's faces steeper than this (|normal.y|) are floors or ceilings: no relief.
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


@dataclass
class Maps:
    """A climbing texture's relief, in its painting's pixels (`scale` to a texel): the round height
    (0 to 255 for 0 to LIFT * RADIUS texels), which CELL squares hold any of the painting, and the normal
    map the renderer shades it from."""
    scale: int
    size: tuple[int, int]
    # The painting's own size, which the normal map is drawn at.
    painted: tuple[int, int]
    height: Image.Image
    covered: Image.Image
    normals: Image.Image

    def height_at(self, x: float, y: float) -> float:
        """The relief's height, in texels, at texel (x, y), the texture repeating."""
        width, height = self.height.size
        px = round(x * self.scale) % width
        py = round(y * self.scale) % height
        return self.height.getpixel((px, py)) / 255 * LIFT * RADIUS

    def cell(self, column: int, row: int) -> bool:
        """Whether CELL square (column, row) holds any of the painting, the texture repeating."""
        width, height = self.covered.size
        return self.covered.getpixel((column % width, row % height)) > 0


def _eroded(mask: Image.Image, step: int) -> Image.Image:
    """A 0/255 mask eroded a pixel: a square, then a cross, in turn, so the distance it counts is
    near to round."""
    if step % 2 == 0:
        return mask.filter(ImageFilter.MinFilter(3))
    out = mask
    for dx, dy in ((1, 0), (-1, 0), (0, 1), (0, -1)):
        out = ImageChops.darker(out, ImageChops.offset(mask, dx, dy))
    return out


def maps(image: Image.Image, size: tuple[int, int]) -> Maps:
    """The relief of a climbing card's painting `image` for a texture of `size` texels, square:
    a texture longer one way is stretched to a square of its longer side."""
    painted = image.size
    scale = max(1, round(max(image.width / size[0], image.height / size[1])))
    side = max(size)
    size = (side, side)
    if image.width != side * scale or image.height != side * scale:
        image = image.resize((side * scale, side * scale), Image.Resampling.LANCZOS)
    reach = round(RADIUS * scale)
    mask = image.getchannel("A").point(lambda a: 255 if a >= 128 else 0)
    # The distance in pixels to the painting's edge, up to the profile's radius: how many
    # erosions each pixel outlasts.
    distance = mask.point(lambda a: 1 if a else 0)
    eroded = mask
    for step in range(1, reach):
        eroded = _eroded(eroded, step)
        distance = ImageChops.add(distance, eroded.point(lambda a: 1 if a else 0))
    profile = [round(255 * math.sqrt(max(0.0, 1 - (1 - min(d, reach) / reach) ** 2))) for d in range(256)]
    rounded = distance.point(profile)
    smooth = ImageChops.multiply(rounded.filter(ImageFilter.GaussianBlur(scale * 0.4)), mask)
    # The painting's shading, small against large, as grain on the relief.
    light = image.convert("L")
    fine = light.filter(ImageFilter.GaussianBlur(scale * 0.15))
    broad = light.filter(ImageFilter.GaussianBlur(scale * 1.5))
    unit = LIFT * RADIUS * scale / 255
    surface = ImageMath.lambda_eval(
        lambda e: e["float"](e["h"]) * unit + (e["float"](e["f"]) - e["float"](e["b"])) * (GRAIN * scale / 64)
        * e["float"](e["m"]) / 255,
        h=smooth, f=fine, b=broad, m=mask)

    def shifted(dx: int, dy: int) -> Image.Image:
        return ImageChops.offset(surface, dx, dy)

    # Slopes across the columns and down the rows, pixel for pixel.
    slope_x = ImageMath.lambda_eval(lambda e: (e["a"] - e["b"]) / 2, a=shifted(-1, 0), b=shifted(1, 0))
    slope_y = ImageMath.lambda_eval(lambda e: (e["a"] - e["b"]) / 2, a=shifted(0, -1), b=shifted(0, 1))
    length = ImageMath.lambda_eval(lambda e: (e["x"] * e["x"] + e["y"] * e["y"] + 1) ** 0.5, x=slope_x, y=slope_y)

    def channel(expression) -> Image.Image:
        return ImageMath.lambda_eval(expression, x=slope_x, y=slope_y, n=length).convert("L")

    red = channel(lambda e: 127.5 - 127.5 * e["x"] / e["n"])
    green = channel(lambda e: 127.5 - 127.5 * e["y"] / e["n"])
    blue = channel(lambda e: 127.5 + 127.5 / e["n"])
    # Creases: lower than the relief round them, darker.
    around = smooth.filter(ImageFilter.GaussianBlur(scale * 2))
    below = ImageChops.subtract(around, smooth, scale=1 / (CREASE * LIFT * RADIUS))
    # The foot of each vine, where it meets the wall, in its contact shadow.
    foot = smooth.point(lambda h: round(255 * min(1.0, h / (CONTACT * 255)) ** 0.7))
    open_sky = ImageChops.multiply(ImageChops.invert(below), foot)
    flat = Image.new("L", image.size, 128)
    normals = Image.merge("RGBA", (Image.composite(red, flat, mask), Image.composite(green, flat, mask),
                                   Image.composite(blue, Image.new("L", image.size, 255), mask), open_sky))
    block = CELL * scale
    return Maps(scale, size, painted, smooth, mask.reduce(block), normals)


# A climbable patch's painting (an opaque card's, vines.region_rooms): its vines and leaves are
# the texels this saturated and bright, the wall behind them darker and greyer.
REGION_SATURATION = 0.28
REGION_LIGHT = 40


def region_painting(image: Image.Image, size: tuple[int, int], boxes: list[tuple[float, float, float, float]]
                    ) -> Image.Image:
    """An opaque card's painting `image` (of a texture of `size`) with alpha where it paints vines
    inside `boxes` (texel boxes the climbable patch wears, x0, y0, x1, y1), so it inflates as an
    alpha-tested card's would; clear elsewhere."""
    rgb = image.convert("RGB")
    out = rgb.convert("RGBA")
    out.putalpha(ImageChops.multiply(_region_vines(rgb), _inside(image.size, size, boxes)))
    return out


# A climbable patch's plain wall (region_wall): the wall's colour is its unpainted texels' blurred
# this far (texels of the game's texture), with a grain this strong at these sizes (texels).
REGION_WALL_BLUR = 8.0
REGION_WALL_GRAIN = 0.12
REGION_WALL_GRAIN_SIZES = (0.75, 2.25)


def region_wall(image: Image.Image, size: tuple[int, int], boxes: list[tuple[float, float, float, float]]
                ) -> Image.Image:
    """An opaque card's painting `image` (of a texture of `size`) with the vines it paints inside
    `boxes` (as region_painting's) given way to the plain wall, the rest as it was: each box filled
    with the colour of the wall between its painted vines, blurred (REGION_WALL_BLUR), and a faint
    grain, so the ivy over the climbable patch stands on a bare wall."""
    rgb = image.convert("RGB")
    inside = _inside(image.size, size, boxes)
    scale = min(image.width / size[0], image.height / size[1])
    wall = rgb.convert("RGBA")
    wall.putalpha(ImageChops.multiply(ImageChops.invert(_region_vines(rgb)), inside))
    # Premultiplied, the blur averages the wall's texels alone.
    wall = wall.convert("RGBa").filter(ImageFilter.GaussianBlur(REGION_WALL_BLUR * scale)).convert("RGBA")
    pick = random.Random(0)
    grain = Image.new("L", image.size, 255)
    for texels in REGION_WALL_GRAIN_SIZES:
        cells = (max(1, round(image.width / (texels * scale))), max(1, round(image.height / (texels * scale))))
        noise = Image.new("L", cells)
        noise.putdata([round(255 * (1 - REGION_WALL_GRAIN * pick.random())) for _ in range(cells[0] * cells[1])])
        grain = ImageChops.multiply(grain, noise.resize(image.size, Image.BICUBIC))
    # The grain only darkens: the wall is lifted by its mean first.
    lift = 1 / (1 - REGION_WALL_GRAIN / 2) ** len(REGION_WALL_GRAIN_SIZES)
    plain = ImageChops.multiply(wall.convert("RGB").point(lambda v: min(255, round(v * lift))),
                                Image.merge("RGB", (grain, grain, grain)))
    out = Image.composite(plain, rgb, inside).convert("RGBA")
    out.putalpha(image.getchannel("A") if image.mode == "RGBA" else Image.new("L", image.size, 255))
    return out


def _region_vines(rgb: Image.Image) -> Image.Image:
    """Where a climbable patch's painting `rgb` paints vines and leaves (REGION_SATURATION,
    REGION_LIGHT), 255, else 0."""
    _, saturation, value = rgb.convert("HSV").split()
    vines_alpha = ImageChops.multiply(saturation.point(lambda s: 255 if s >= REGION_SATURATION * 255 else 0),
                                      value.point(lambda v: 255 if v >= REGION_LIGHT else 0))
    return vines_alpha.filter(ImageFilter.MedianFilter(3))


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
            for triangle in _triangles(model, number, size, True):
                xs = [t[0] for t in triangle.texels]
                ys = [t[1] for t in triangle.texels]
                dx = math.floor(min(xs) / size[0]) * size[0]
                dy = math.floor(min(ys) / size[1]) * size[1]
                out.setdefault(texture.name, []).append((min(xs) - dx, min(ys) - dy, max(xs) - dx, max(ys) - dy))
    return out


@dataclass
class _Triangle:
    """A wall triangle of a card: its corners' points, texels and colours, its way out, and the
    world's step along the texture's columns and rows (per texel)."""
    positions: tuple[tuple[float, float, float], ...]
    texels: tuple[tuple[float, float], ...]
    colors: tuple[tuple[float, ...], ...]
    normal: tuple[float, float, float]
    across: tuple[float, float, float]
    down: tuple[float, float, float]

    def point(self, x: float, y: float) -> tuple[float, float, float]:
        """The card's point at texel (x, y) of this triangle's plane."""
        dx, dy = x - self.texels[0][0], y - self.texels[0][1]
        return tuple(self.positions[0][k] + self.across[k] * dx + self.down[k] * dy for k in range(3))

    def weights(self, x: float, y: float) -> tuple[float, float, float]:
        (ax, ay), (bx, by), (cx, cy) = self.texels
        d = (by - cy) * (ax - cx) + (cx - bx) * (ay - cy)
        w0 = ((by - cy) * (x - cx) + (cx - bx) * (y - cy)) / d
        w1 = ((cy - ay) * (x - cx) + (ax - cx) * (y - cy)) / d
        return w0, w1, 1 - w0 - w1


def _triangles(model: cmb.Cmb, number: int, size: tuple[int, int], region: bool = False) -> list[_Triangle]:
    """The card mesh's wall triangles (floors, ceilings and sprites left out), in texels of a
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
            if _dot(normal, a.normal) + _dot(normal, b.normal) + _dot(normal, c.normal) < 0:
                normal = tuple(-x for x in normal)
            if abs(normal[1]) > STEEP:
                continue
            # World per texel: [b - a, c - a] = [across, down] [tb - ta, tc - ta].
            (ux, uy), (vx, vy) = _sub(b.texel, a.texel), _sub(c.texel, a.texel)
            det = ux * vy - vx * uy
            if abs(det) < 1e-9:
                continue
            e1, e2 = _sub(b.position, a.position), _sub(c.position, a.position)
            across = tuple((e1[k] * vy - e2[k] * uy) / det for k in range(3))
            down = tuple((e2[k] * ux - e1[k] * vx) / det for k in range(3))
            out.append(_Triangle((a.position, b.position, c.position), (a.texel, b.texel, c.texel),
                                 (a.color, b.color, c.color), normal, across, down))
    return out


class _Behind:
    """The room's own geometry but the cards, for the wall behind each card triangle."""

    def __init__(self, model: cmb.Cmb, cards: set[int]) -> None:
        self.triangles = []
        for number, mesh in enumerate(model.meshes):
            if number in cards:
                continue
            shape = model.shapes[mesh.shape]
            positions = model.vertices(shape, "position")
            for tri in ground_uv.triangles(model, shape):
                points = tuple(tuple(positions[i]) for i in tri)
                low = tuple(min(p[k] for p in points) for k in range(3))
                high = tuple(max(p[k] for p in points) for k in range(3))
                self.triangles.append((points, low, high))

    def distance(self, start: tuple[float, float, float], way: tuple[float, float, float]) -> float:
        """How far from `start` along `way` the room's geometry is, WALL past WALL_REACH."""
        end = tuple(start[k] + way[k] * WALL_REACH for k in range(3))
        low = tuple(min(start[k], end[k]) for k in range(3))
        high = tuple(max(start[k], end[k]) for k in range(3))
        best = None
        for (a, b, c), tlow, thigh in self.triangles:
            if any(thigh[k] < low[k] or tlow[k] > high[k] for k in range(3)):
                continue
            e1, e2 = _sub(b, a), _sub(c, a)
            p = _cross(way, e2)
            det = _dot(e1, p)
            if abs(det) < 1e-9:
                continue
            s = _sub(start, a)
            u = _dot(s, p) / det
            q = _cross(s, e1)
            v = _dot(way, q) / det
            t = _dot(e2, q) / det
            if u >= 0 and v >= 0 and u + v <= 1 and 0.01 < t <= WALL_REACH and (best is None or t < best):
                best = t
        return WALL if best is None else best


def _cells(triangle: _Triangle, relief: Maps) -> list[tuple[float, float, int]]:
    """The triangle's cells, (texel x, texel y, texels a side): CELL squares whose middle lies in
    the triangle and that hold any of the painting, merged up to MERGED where every square of the
    block does and the block's corners' heights give all heights inside it within FIT."""
    xs = [t[0] for t in triangle.texels]
    ys = [t[1] for t in triangle.texels]
    found: set[tuple[int, int]] = set()
    for column in range(math.floor(min(xs) / CELL), math.ceil(max(xs) / CELL)):
        for row in range(math.floor(min(ys) / CELL), math.ceil(max(ys) / CELL)):
            if min(triangle.weights((column + 0.5) * CELL, (row + 0.5) * CELL)) < -1e-6:
                continue
            if relief.cell(column, row):
                found.add((column, row))
    heights: dict[tuple[int, int], float] = {}

    def height(column: int, row: int) -> float:
        if (column, row) not in heights:
            heights[(column, row)] = relief.height_at(column * CELL, row * CELL)
        return heights[(column, row)]

    def flat(column: int, row: int, span: int) -> bool:
        corners = [height(column + i * span, row + j * span) for j in (0, 1) for i in (0, 1)]
        for j in range(span + 1):
            for i in range(span + 1):
                s, t = i / span, j / span
                guess = (corners[0] * (1 - s) * (1 - t) + corners[1] * s * (1 - t) + corners[2] * (1 - s) * t
                         + corners[3] * s * t)
                if abs(guess - height(column + i, row + j)) > FIT:
                    return False
        return True

    out = []
    taken: set[tuple[int, int]] = set()
    span = MERGED // CELL
    while span > 1:
        for column, row in sorted(found):
            if column % span or row % span:
                continue
            block = [(column + i, row + j) for i in range(span) for j in range(span)]
            if all(key in found and key not in taken for key in block) and flat(column, row, span):
                taken.update(block)
                out.append((column * CELL, row * CELL, span * CELL))
        span //= 2
    out += [(column * CELL, row * CELL, CELL) for column, row in sorted(found) if (column, row) not in taken]
    return out


def _bits(value: int) -> float:
    """24 bits of `value` as a float's, a whole number's exponent above them so no shader takes it
    for a NaN or flushes it to zero."""
    return struct.unpack("<f", struct.pack("<I", 0x3F000000 | (value & 0xFFFFFF)))[0]


def _heights(low: float, high: float) -> float:
    return _bits(round(min(max(low / HEIGHT_RANGE, 0.0), 1.0) * 4095)
                 | round(min(max(high / HEIGHT_RANGE, 0.0), 1.0) * 4095) << 12)


def cells(data: bytes, pattern: str, reliefs: dict[str, Maps], regions: str | None = None
          ) -> tuple[list[bytes], list[str]]:
    """A room's cells, each packed, and a line for each card mesh with any; `reliefs` by texture
    name. A card whose texture `regions` names is a climbable patch of an opaque card
    (vines.region_rooms): it is its own wall."""
    models = zsi.Room.parse(data).models()
    if not models:
        return [], []
    model = cmb.Cmb.parse(data[models[0]:])
    numbers = list(_climbing(model, pattern))
    if not numbers:
        return [], []
    behind = _Behind(model, set(numbers))
    out = []
    lines = []
    for number in numbers:
        texture = model.textures[model.materials[model.meshes[number].material][0]]
        relief = reliefs.get(texture.name)
        if relief is None:
            continue
        made = 0
        region = bool(regions and re.search(regions, texture.name))
        triangles = _triangles(model, number, relief.size, region)
        for triangle in triangles:
            middle = tuple(sum(p[k] for p in triangle.positions) / 3 for k in range(3))
            wall = 0.0 if region else behind.distance(tuple(middle[k] - triangle.normal[k] * 0.01 for k in range(3)),
                                                      tuple(-x for x in triangle.normal))
            units = math.sqrt(math.sqrt(_dot(triangle.across, triangle.across) * _dot(triangle.down, triangle.down)))
            # The way out of the card is the columns across the rows, or against them.
            flip = 1.0 if _dot(_cross(triangle.across, triangle.down), triangle.normal) > 0 else -1.0
            for x, y, side in _cells(triangle, relief):
                weights = triangle.weights(x + side / 2, y + side / 2)
                color = [min(255, max(0, round(255 * sum(w * c[k] for w, c in zip(weights, triangle.colors, strict=True)))))
                         for k in range(3)]
                heights = [relief.height_at(x + i * side, y + j * side) * units for j in (0, 1) for i in (0, 1)]
                out.append(CELL_FORMAT.pack(
                    *triangle.point(x, y), wall,
                    *(c * side for c in triangle.across), x / relief.size[0],
                    *(c * side for c in triangle.down), 1 - y / relief.size[1],
                    _heights(heights[0], heights[1]), _heights(heights[2], heights[3]),
                    _bits(color[0] | color[1] << 8 | color[2] << 16), flip * side / relief.size[0]))
                made += 1
        if made:
            lines.append(f"{texture.name} (mesh {number}): {len(triangles)} triangles, {made} cells")
    return out, lines


def marker(data: bytes, number: int) -> tuple[bytes, int]:
    """The marker in the card mesh `number`'s material of the room `data` and the byte distance
    from its positions to its normals; NO_NORMALS for a card without normals (an unlit one), whose
    marker has none either."""
    models = zsi.Room.parse(data).models()
    model = cmb.Cmb.parse(data[models[0]:])
    mesh = model.meshes[number]
    shape = model.shapes[mesh.shape]
    arrays = set(model.arrays(shape))
    if not {"position", "tex0"} <= arrays:
        raise RuntimeError("a climbing card without positions or texture coordinates")
    record = bytearray(model.material_entry(mesh.material))
    record[cmb.MATERIAL_CULL] = cmb.CULL_NONE
    vertices: dict[str, list[tuple[float, ...]]] = {name: [] for name in arrays}
    for lift in (0.0, 1.0, 2.0, 3.0):
        for y in (0.0, 1.0):
            for x in (0.0, 1.0):
                vertices["position"].append((x, y, lift))
                if "normal" in vertices:
                    vertices["normal"].append((0.0, 0.0, 1.0))
                vertices["tex0"].append((0.5, 0.5))
                if "color" in vertices:
                    vertices["color"].append((MARKER_GREY, MARKER_GREY, MARKER_GREY, 1.0))
    indices = [i + 4 * square for square in range(4) for i in (0, 1, 3, 0, 3, 2)]
    built = cmb.Cmb.parse(model.alone([(number, bytes(record), vertices, indices)]))
    made = built.shapes[built.meshes[0].shape]
    position = made.attribute("position")
    if position.scale != 1.0 or position.start != 0 or any(start < built.vatr["position"][0]
                                                           for start, _ in built.vatr.values()):
        raise RuntimeError("the marker's positions are not unscaled floats first in its vertex data")
    if "normal" not in arrays:
        return built.data, NO_NORMALS
    normal = made.attribute("normal")
    distance = built.vatr["normal"][0] + normal.start - built.vatr["position"][0] - position.start
    return built.data, distance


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


def files(rooms: dict[str, bytes], pattern: str | None, ids: dict[str, int],
          reliefs: dict[str, Maps], regions: str | None = None) -> tuple[dict[str, bytes], dict[int, int], list[str]]:
    """The romfs files of the rooms' vine walls, by path, each scene's marker number by scene id,
    and a line for each room and scene with any; `ids` are the scene ids by scene file, `reliefs`
    the climbing textures' by name."""
    if not pattern or not reliefs:
        return {}, {}, []
    out: dict[str, bytes] = {}
    by_scene: dict[str, list[bytes]] = {}
    # Each scene's first climbing card (room and mesh), whose texture its marker wears.
    first: dict[str, tuple[bytes, int, str]] = {}
    lines = []
    for path, data in sorted(rooms.items()):
        made, found = cells(data, pattern, reliefs, regions)
        if not made:
            continue
        scene = stairs.scene_of(path)
        by_scene.setdefault(scene, []).extend(made)
        lines += [f"{path}: {line}" for line in found]
        if scene not in first:
            model = cmb.Cmb.parse(data[zsi.Room.parse(data).models()[0]:])
            number = next(n for n in _climbing(model, pattern)
                          if model.textures[model.materials[model.meshes[n].material][0]].name in reliefs)
            first[scene] = (data, number, model.textures[model.materials[model.meshes[number].material][0]].name)
    markers: dict[str, tuple[int, int]] = {}
    numbers: dict[int, int] = {}
    for scene, made in sorted(by_scene.items(), key=lambda item: ids.get(item[0], -1)):
        if scene not in ids:
            raise RuntimeError(f"{scene}: not in the game's scene table")
        if ids[scene] >= SCENE_BYTES:
            raise RuntimeError(f"{scene}: scene id {ids[scene]} past the scenes table's {SCENE_BYTES}")
        data, number, name = first[scene]
        if name not in markers:
            if len(markers) == MARKER_BITS:
                raise RuntimeError(f"more than {MARKER_BITS} climbing textures with markers of their own")
            built, distance = marker(data, number)
            markers[name] = (len(markers) + 1, distance)
            out[MARKER_PATH.format(markers[name][0])] = built
        numbers[ids[scene]], distance = markers[name]
        # Two cells an instance; an odd one out is drawn twice.
        pairs = (len(made) + 1) // 2
        body = b"".join(made) + (made[-1] if len(made) % 2 else b"")
        out[f"vines/relief/{ids[scene]}.bin"] = MAGIC + struct.pack("<II", pairs, distance) + body
        lines.append(f"{scene} (scene {ids[scene]}): {len(made)} cells, {len(body) + 12} bytes, marker "
                     f"{markers[name][0]} ({name})")
    return out, numbers, lines


def scenes(markers: dict[int, int], ivy: set[int], hang: set[int]) -> bytes:
    """The scenes table: each scene id's relief marker number, and whether it has ivy or hanging
    stems."""
    out = bytearray(SCENE_BYTES)
    for scene, number in markers.items():
        out[scene] |= number
    for scene in ivy:
        out[scene] |= HAS_IVY
    for scene in hang:
        out[scene] |= HAS_HANG
    return bytes(out)


def normal_map(relief: Maps) -> bytes:
    """The relief's normal map at its painting's own size."""
    png = io.BytesIO()
    normals = relief.normals
    if normals.size != relief.painted:
        normals = normals.resize(relief.painted, Image.Resampling.LANCZOS)
    normals.save(png, "PNG")
    return png.getvalue()
