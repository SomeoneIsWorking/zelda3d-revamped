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

Files, in the romfs:
- `vines/relief/marker.cmb`: two cells, each the corners (x, y) of the unit square at z 0 (the relief)
  and 1 (its shadow), the second's at z 2 and 3, in the first climbing card's material.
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
import re
import struct
from dataclasses import dataclass

from PIL import Image, ImageChops, ImageFilter, ImageMath

from z3dmods import cmb, ground_uv, pica_texture, stairs, vines, zsi
from z3dmods.stairs import _cross, _dot, _sub, _unit

MARKER_PATH = "vines/relief/marker.cmb"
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
    """The relief of a climbing card's painting `image` for a texture of `size` texels."""
    scale = max(1, round(image.width / size[0]))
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
    return Maps(scale, size, smooth, mask.reduce(block), normals)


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


def _triangles(model: cmb.Cmb, number: int) -> list[_Triangle]:
    """The card mesh's wall triangles (floors, ceilings and sprites left out)."""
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
        if vines._sprite(corners, triangles, numbers, size):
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


def cells(data: bytes, pattern: str, reliefs: dict[str, Maps]) -> tuple[list[bytes], list[str]]:
    """A room's cells, each packed, and a line for each card mesh with any; `reliefs` by texture
    name."""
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
        if relief.size[0] != relief.size[1]:
            raise RuntimeError(f"{texture.name}: a climbing card's texture that is not square")
        made = 0
        triangles = _triangles(model, number)
        for triangle in triangles:
            middle = tuple(sum(p[k] for p in triangle.positions) / 3 for k in range(3))
            wall = behind.distance(tuple(middle[k] - triangle.normal[k] * 0.01 for k in range(3)),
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
    from its positions to its normals."""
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
    for lift in (0.0, 1.0, 2.0, 3.0):
        for y in (0.0, 1.0):
            for x in (0.0, 1.0):
                vertices["position"].append((x, y, lift))
                vertices["normal"].append((0.0, 0.0, 1.0))
                vertices["tex0"].append((0.5, 0.5))
                if "color" in vertices:
                    vertices["color"].append((MARKER_GREY, MARKER_GREY, MARKER_GREY, 1.0))
    indices = [i + 4 * square for square in range(4) for i in (0, 1, 3, 0, 3, 2)]
    built = cmb.Cmb.parse(model.alone([(number, bytes(record), vertices, indices)]))
    made = built.shapes[built.meshes[0].shape]
    position, normal = made.attribute("position"), made.attribute("normal")
    if position.scale != 1.0 or position.start != 0 or built.vatr["position"][0] > built.vatr["normal"][0]:
        raise RuntimeError("the marker's positions are not unscaled floats first in its vertex data")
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
          reliefs: dict[str, Maps]) -> tuple[dict[str, bytes], list[str]]:
    """The romfs files of the rooms' vine walls, by path, and a line for each room and scene with
    any; `ids` are the scene ids by scene file, `reliefs` the climbing textures' by name."""
    if not pattern or not reliefs:
        return {}, []
    template = None
    for _, data in sorted(rooms.items()):
        models = zsi.Room.parse(data).models()
        if not models:
            continue
        model = cmb.Cmb.parse(data[models[0]:])
        numbers = list(_climbing(model, pattern))
        if numbers:
            template = (data, numbers[0])
            break
    if template is None:
        return {}, []
    made, distance = marker(*template)
    out = {MARKER_PATH: made}
    by_scene: dict[str, list[bytes]] = {}
    lines = []
    for path, data in sorted(rooms.items()):
        made, found = cells(data, pattern, reliefs)
        if made:
            by_scene.setdefault(stairs.scene_of(path), []).extend(made)
            lines += [f"{path}: {line}" for line in found]
    for scene, made in sorted(by_scene.items()):
        if scene not in ids:
            raise RuntimeError(f"{scene}: not in the game's scene table")
        # Two cells an instance; an odd one out is drawn twice.
        pairs = (len(made) + 1) // 2
        body = b"".join(made) + (made[-1] if len(made) % 2 else b"")
        out[f"vines/relief/{ids[scene]}.bin"] = MAGIC + struct.pack("<II", pairs, distance) + body
        lines.append(f"{scene} (scene {ids[scene]}): {len(made)} cells, {len(body) + 12} bytes")
    return out, lines


def normal_map(relief: Maps) -> bytes:
    png = io.BytesIO()
    relief.normals.save(png, "PNG")
    return png.getvalue()
