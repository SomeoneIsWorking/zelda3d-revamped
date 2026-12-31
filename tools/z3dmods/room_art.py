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
