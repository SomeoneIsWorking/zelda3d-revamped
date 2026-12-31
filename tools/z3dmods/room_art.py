"""The art of the pause menu that stands as the walls of a room (docs/plans/0155-n64-style-menus.md):
grey carved stone the patch colours page by page, and the parts laid on it. All of it is drawn here; none is
the N64 game's. menu_atlas.py puts the pieces in the menus' atlas.
"""

from __future__ import annotations

import math
from pathlib import Path

import numpy as np
from PIL import Image, ImageDraw, ImageFilter, ImageFont

FONT = Path(__file__).resolve().parents[2] / "sets" / "fonts" / "Jost[wght].ttf"

# A tile of the stone, which joins itself at every side.
STONE = 80
# The bevel round a raised or sunken part: its slices' side and the middle a side is stretched from.
BEVEL = 6
BEVEL_MIDDLE = 4
# Ocarina's cursor's corner and one of the four rings of Majora's, the frame round what is worn or held by a button, the plate a page is turned on, a
# song's note, the medallions' lines and the heart.
CORNER = 10
RING = 10
PICKED = 32
POINTER = (22, 26)
NOTE = (12, 16)
DIGIT = (9, 12)
WHEEL = 84
HEART = 32
# Majora's notebook: its paper's tile, a face's corner, an event's mark, the sticker, the arrow to more people, the
# time's pointer and a rounded corner of its boxes.
PAPER = 36
NOTE_CORNER = 9
MARK = 14
STICKER = (13, 24)
MORE = (12, 8)
TIME = (10, 8)
BOX_CORNER = 9


def _noise(side: int, cells: int, rng: np.random.Generator) -> np.ndarray:
    """Smooth noise over `cells` by `cells` squares that joins itself at its edges."""
    grid = rng.random((cells, cells))
    at = np.arange(side) * cells / side
    low = at.astype(int)
    part = at - low
    part = part * part * (3 - 2 * part)
    high = (low + 1) % cells
    rows = grid[low][:, low] * (1 - part) + grid[low][:, high] * part
    below = grid[high][:, low] * (1 - part) + grid[high][:, high] * part
    return rows * (1 - part[:, None]) + below * part[:, None]


def stone(scale: float) -> Image.Image:
    """Hewn stone lit from the top left, as light as a colour laid over it can take."""
    side = round(STONE * scale)
    rng = np.random.default_rng(64)
    height = np.zeros((side, side))
    for cells, weight in ((3, 1.4), (5, 1.0), (9, 0.4), (17, 0.14), (34, 0.05)):
        layer = _noise(side, cells, rng)
        # Folded, so the chisel's marks are creases rather than waves.
        height += weight * (1 - np.abs(2 * layer - 1)) ** 1.5
    slope_x = (np.roll(height, 1, 1) - np.roll(height, -1, 1)) * side / STONE
    slope_y = (np.roll(height, 1, 0) - np.roll(height, -1, 0)) * side / STONE
    light = 0.76 - 0.30 * np.tanh(1.3 * (slope_x + slope_y)) + 0.05 * (height - height.mean())
    grain = _noise(side, min(160, side // 2), rng) - 0.5
    values = np.clip((light + 0.05 * grain) * 255, 70, 255).astype(np.uint8)
    return Image.merge("RGBA", (*(Image.fromarray(values, "L"),) * 3, Image.new("L", (side, side), 255)))


def bevel(column: int, row: int):
    """One of the eight slices round a raised part: light where it faces up and left, dark where it faces away.
    Turned half round it is a sunken one."""
    def image(scale: float) -> Image.Image:
        side = 2 * BEVEL + BEVEL_MIDDLE
        size = round(side * scale)
        at = (np.arange(size) + 0.5) / scale
        x, y = np.meshgrid(at, at)
        edges = np.stack([x, y, side - x, side - y])
        nearest = edges.argmin(axis=0)
        depth = np.clip(1 - edges.min(axis=0) / (BEVEL - 1), 0, 1) ** 0.8
        lit = nearest < 2
        shade = np.where(nearest % 2 == 0, 0.75, 1.0)
        out = np.zeros((size, size, 4), np.uint8)
        out[..., :3] = np.where(lit[..., None], 255, 0)
        out[..., 3] = (depth * shade * np.where(lit, 120, 190)).astype(np.uint8)
        cuts = [round(v * scale) for v in (0, BEVEL, BEVEL + BEVEL_MIDDLE, side)]
        return Image.fromarray(out, "RGBA").crop((cuts[column], cuts[row], cuts[column + 1], cuts[row + 1]))

    return image


def shade(d: ImageDraw.ImageDraw, s: float) -> None:
    d.rectangle((0, 0, 4 * s, 4 * s), fill=(0, 0, 0, 165))


def corner(d: ImageDraw.ImageDraw, s: float) -> None:
    """The cursor's top left corner, a dark edge round a white one."""
    for grow, colour in ((1.0, (20, 20, 30, 255)), (0.0, (255, 255, 255, 255))):
        d.rectangle(((1 - grow) * s, (1 - grow) * s, (9 + grow) * s, (3 + grow) * s), fill=colour)
        d.rectangle(((1 - grow) * s, (1 - grow) * s, (3 + grow) * s, (9 + grow) * s), fill=colour)


def ring(d: ImageDraw.ImageDraw, s: float) -> None:
    """One of the cursor's four rings: white with a dark middle, in a glow."""
    middle = RING / 2
    for radius, colour in ((4.6, (255, 255, 255, 60)), (4.0, (255, 255, 255, 130)), (3.4, (255, 255, 255, 255)),
                           (1.4, (30, 30, 40, 255))):
        d.ellipse([(middle + way * radius) * s for way in (-1, -1, 1, 1)], fill=colour)


def picked(d: ImageDraw.ImageDraw, s: float) -> None:
    d.rounded_rectangle((0, 0, PICKED * s, PICKED * s), 3 * s, outline=(30, 30, 40, 255), width=round(2.6 * s))
    d.rounded_rectangle((0.6 * s, 0.6 * s, (PICKED - 0.6) * s, (PICKED - 0.6) * s), 2.6 * s,
                        outline=(255, 255, 255, 255), width=round(1.5 * s))


def pointer(d: ImageDraw.ImageDraw, s: float) -> None:
    """A plate whose left side comes to a point, lit from the top left."""
    width, height = POINTER
    tip, back = 8, width - 1
    outline = [(1, height / 2), (tip, 1), (back, 1), (back, height - 1), (tip, height - 1)]
    d.polygon([(x * s, y * s) for x, y in outline], fill=(70, 70, 70, 255))
    inner = [(3.2, height / 2), (tip + 0.8, 3), (back - 2, 3), (back - 2, height - 3), (tip + 0.8, height - 3)]
    d.polygon([(x * s, y * s) for x, y in [inner[0], inner[1], inner[2], (back - 2, height / 2)]], fill=(235, 235, 235, 255))
    d.polygon([(x * s, y * s) for x, y in [inner[0], (back - 2, height / 2), inner[3], inner[4]]], fill=(200, 200, 200, 255))


def digit(character: str):
    """A count's digit, white to be coloured, in a dark edge."""
    def draw(d: ImageDraw.ImageDraw, s: float) -> None:
        font = ImageFont.truetype(str(FONT), round(10.5 * s))
        font.set_variation_by_axes([800])
        d.text((DIGIT[0] / 2 * s, DIGIT[1] / 2 * s), character, font=font, fill=(255, 255, 255, 255), anchor="mm",
               stroke_width=round(1.0 * s), stroke_fill=(15, 15, 15, 255))

    return draw


def note(d: ImageDraw.ImageDraw, s: float) -> None:
    """A song's note, white to be coloured, in a dark edge."""
    for grow, colour in ((1.0, (25, 25, 25, 255)), (0.0, (255, 255, 255, 255))):
        d.ellipse(((1.2 - grow) * s, (10 - grow) * s, (7.2 + grow) * s, (14.6 + grow) * s), fill=colour)
        d.rectangle(((5.6 - grow) * s, (2 - grow) * s, (7.2 + grow) * s, 12.4 * s), fill=colour)
        flag = [(5.6, 1.6), (7.2, 1.6), (10.8, 6.0), (10.2, 9.6), (9.0, 7.0), (7.0, 5.6), (5.6, 5.6)]
        d.polygon([(x * s, y * s) for x, y in flag], fill=colour)
        if grow:
            d.line([(x * s, y * s) for x, y in [*flag, flag[0]]], fill=colour, width=round(2 * grow * s), joint="curve")


def wheel_place(index: int, radius: float) -> tuple[float, float]:
    """The place on the wheel, from its middle, of the medallion `index`, clockwise from the top."""
    turn = math.radians(60 * index)
    return radius * math.sin(turn), -radius * math.cos(turn)


def wheel(scale: float) -> Image.Image:
    """The groove from medallion to medallion and the three triangles in its middle."""
    size = round(WHEEL * scale)
    middle = WHEEL / 2

    def drawn(shift: float, colour: tuple[int, int, int, int]) -> Image.Image:
        layer = Image.new("RGBA", (size, size), (0, 0, 0, 0))
        d = ImageDraw.Draw(layer)
        ring = [((middle + x + shift) * scale, (middle + y + shift) * scale)
                for x, y in (wheel_place(n, 34) for n in range(6))]
        d.line([*ring, ring[0], ring[1]], fill=colour, width=round(2.4 * scale), joint="curve")
        rise = 8 * math.sqrt(3) / 2
        for left, top in ((middle - 4, middle - rise - 1), (middle - 8.6, middle), (middle + 0.6, middle)):
            tip = [(left + 4, top), (left + 8, top + rise), (left, top + rise)]
            d.polygon([((x + shift) * scale, (y + shift) * scale) for x, y in tip], fill=colour)
        return layer

    out = drawn(0.7, (255, 255, 255, 70))
    out.alpha_composite(drawn(0.0, (15, 15, 10, 210)))
    return out


def heart(full: bool):
    """The heart: sunk in the stone, or the piece that fills it, whole."""
    def image(scale: float) -> Image.Image:
        size = round(HEART * scale)
        at = (np.arange(size) + 0.5) / size * 2 - 1
        x, y = np.meshgrid(at * 1.18, -at * 1.18 + 0.12)
        inside = (x * x + y * y - 0.72) ** 3 - 1.35 * x * x * y ** 3
        mask = Image.fromarray(np.where(inside <= 0, 255, 0).astype(np.uint8), "L")
        soft = np.asarray(mask.filter(ImageFilter.GaussianBlur(2.2 * scale)), np.float32) / 255
        lit = np.clip((np.roll(soft, (round(scale), round(scale)), (0, 1)) - soft) * 3, -1, 1)
        out = np.zeros((size, size, 4), np.uint8)
        if full:
            # Rounded: light at the top left, dark at the foot.
            glow = np.clip(1 - np.hypot(x + 0.38, y - 0.42) / 0.55, 0, 1)
            red = np.clip(0.80 - 0.55 * lit + 0.25 * glow, 0, 1)
            other = np.clip(0.08 + 0.65 * glow ** 1.5 - 0.1 * lit, 0, 1)
            out[..., 0], out[..., 1], out[..., 2] = red * 255, other * 255, (other + 0.04).clip(0, 1) * 255
            out[..., 3] = np.asarray(mask)
            return Image.fromarray(out, "RGBA")
        shade = 0.45 + 0.55 * np.clip(-lit, -0.6, 1)
        light = lit > 0.25
        out[..., :3] = np.where(light[..., None], 255, 0)
        out[..., 3] = np.where(light, lit * 110, np.clip(shade, 0.2, 0.95) * 200) * (np.asarray(mask) / 255)
        return Image.fromarray(out, "RGBA")

    return image


def paper(scale: float) -> Image.Image:
    """Rough cream paper, which joins itself at every side."""
    side = round(PAPER * scale)
    rng = np.random.default_rng(3)
    height = sum(weight * _noise(side, cells, rng) for cells, weight in ((9, 1.0), (18, 0.8)))
    light = np.roll(height, 1, 0) + np.roll(height, 1, 1) - np.roll(height, -1, 0) - np.roll(height, -1, 1)
    shade = np.clip(1 + 0.035 * np.tanh(light * side / PAPER * 1.6), 0, 1.04)[..., None]
    out = np.clip(np.array((240, 236, 208)) * shade, 0, 255).astype(np.uint8)
    return Image.fromarray(np.dstack([out, np.full((side, side), 255, np.uint8)]), "RGBA")


def white(d: ImageDraw.ImageDraw, s: float) -> None:
    """To be coloured and stretched."""
    d.rectangle((0, 0, 4 * s, 4 * s), fill=(255, 255, 255, 255))


def note_corner(d: ImageDraw.ImageDraw, s: float) -> None:
    """A picked face's gold top left corner."""
    for grow, colour in ((0.8, (60, 40, 0, 255)), (0.0, (250, 180, 20, 255))):
        d.rectangle(((0.8 - grow) * s, (0.8 - grow) * s, (7.5 + grow) * s, (2.8 + grow) * s), fill=colour)
        d.rectangle(((0.8 - grow) * s, (0.8 - grow) * s, (2.8 + grow) * s, (7.5 + grow) * s), fill=colour)
    d.rectangle((0.8 * s, 0.8 * s, 7.5 * s, 2.8 * s), fill=(250, 180, 20, 255))


def coin(known: bool):
    """An event noted, and one that is over: a coin with an exclamation mark."""
    face, edge, ink = (((168, 168, 168, 255), (70, 70, 70, 255), (60, 60, 60, 255)) if known else
                       ((252, 220, 40, 255), (120, 80, 0, 255), (90, 50, 0, 255)))

    def draw(d: ImageDraw.ImageDraw, s: float) -> None:
        d.ellipse((1.5 * s, 1.5 * s, 12.5 * s, 12.5 * s), fill=edge)
        d.ellipse((2.5 * s, 2.5 * s, 11.5 * s, 11.5 * s), fill=face)
        d.polygon([(6.0 * s, 4 * s), (8.0 * s, 4 * s), (7.5 * s, 8 * s), (6.5 * s, 8 * s)], fill=ink)
        d.ellipse((6.2 * s, 8.6 * s, 7.8 * s, 10.2 * s), fill=ink)

    return draw


def mask_mark(d: ImageDraw.ImageDraw, s: float) -> None:
    """A mask got: a green face with a pointed chin."""
    for grow, colour in ((0.9, (10, 60, 40, 255)), (0.0, (130, 236, 178, 255))):
        d.ellipse(((2 - grow) * s, (1.2 - grow) * s, (12 + grow) * s, (9.6 + grow) * s), fill=colour)
        d.polygon([((2.3 - grow) * s, 6.5 * s), ((11.7 + grow) * s, 6.5 * s), (7 * s, (13 + grow * 0.9) * s)], fill=colour)
    ink = (10, 60, 40, 255)
    d.ellipse((3.8 * s, 4.4 * s, 6 * s, 7.2 * s), fill=ink)
    d.ellipse((8 * s, 4.4 * s, 10.2 * s, 7.2 * s), fill=ink)
    d.ellipse((6.2 * s, 9 * s, 7.8 * s, 10.6 * s), fill=ink)


def bow(d: ImageDraw.ImageDraw, s: float) -> None:
    """Another thing got: a red bow."""
    parts = ([(7, 6), (1, 2), (1, 9)], [(7, 6), (13, 2), (13, 9)], [(6.6, 6), (3, 13), (6.4, 12)], [(7.4, 6), (11, 13), (7.6, 12)])
    for width, colour in ((2.0, (70, 10, 0, 255)), (0.0, (232, 72, 40, 255))):
        for part in parts:
            corners = [(x * s, y * s) for x, y in part]
            d.polygon(corners, fill=colour)
            if width:
                d.line([*corners, corners[0]], fill=colour, width=round(width * s), joint="curve")
    d.ellipse((5 * s, 4 * s, 9 * s, 8 * s), fill=(232, 72, 40, 255), outline=(70, 10, 0, 255), width=max(1, round(0.7 * s)))


def sticker(d: ImageDraw.ImageDraw, s: float) -> None:
    """The Bombers' sticker beside a person who has been helped: a small red figure."""
    red, light = (224, 24, 24, 255), (255, 250, 240, 255)
    d.ellipse((1.5 * s, 0.5 * s, 11.5 * s, 10.5 * s), fill=red)
    d.rounded_rectangle((1 * s, 10 * s, 12 * s, 23.5 * s), 2.5 * s, fill=red)
    d.ellipse((3.6 * s, 3.2 * s, 5.8 * s, 5.4 * s), fill=light)
    d.ellipse((7.2 * s, 3.2 * s, 9.4 * s, 5.4 * s), fill=light)
    d.arc((3.8 * s, 3.8 * s, 9.2 * s, 8.8 * s), 20, 160, fill=light, width=max(1, round(s)))
    d.rectangle((5.4 * s, 12.5 * s, 7.6 * s, 21 * s), fill=light)


def more(d: ImageDraw.ImageDraw, s: float) -> None:
    """The blue arrow to the people above; turned over, below."""
    width, height = MORE
    d.polygon([(width / 2 * s, 0.5 * s), ((width - 0.5) * s, (height - 0.5) * s), (0.5 * s, (height - 0.5) * s)],
              fill=(40, 90, 220, 255))


def time_pointer(d: ImageDraw.ImageDraw, s: float) -> None:
    width, height = TIME
    d.polygon([(0.5 * s, 0.5 * s), ((width - 0.5) * s, 0.5 * s), (width / 2 * s, (height - 0.5) * s)],
              fill=(214, 40, 40, 255), outline=(90, 0, 0, 255))


def box_corner(d: ImageDraw.ImageDraw, s: float) -> None:
    """The top left corner of the white boxes."""
    side = BOX_CORNER * s
    d.pieslice((0, 0, 2 * side, 2 * side), 180, 270, fill=(255, 255, 255, 255))
