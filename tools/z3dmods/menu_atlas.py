"""The single-screen pause menus' own art (docs/plans/single-screen-menu-mockups.md), drawn as the
mockups draw it: one atlas of pieces in the top screen's points, the chrome every tab shares and
the parts placed over it (tab, cells, cursor, slot bar, clock digits).

The game draws it through its own pictures pointed at a texture the patch makes from the atlas's
small copy (`menu_atlas.hpp`, RGBA4); the texture pack replaces that copy with the atlas drawn at
the game's pack scale, pixels a point, so the menus are as sharp as the game's text. Each piece is
drawn SUPERSAMPLE times larger and reduced, so its curves and edges are smooth rather than stepped.
The pack scale is the app's highest render scale (10x, a 4K screen's 9x and more), so the atlas is
never enlarged on screen; to keep it small its frame is nine slices and a backdrop the patch
stretches, not one screen-sized piece. OoT3D's button glyphs are the message text's prompt sheet's
(device-aware: the pack's keyboard image while the keyboard is in use), not drawn here.
The header also carries the menus' geometry, so the patch places each part where the art
expects it.
"""

from __future__ import annotations

import io
from collections.abc import Callable
from dataclasses import dataclass
from pathlib import Path

import numpy as np
from PIL import Image, ImageChops, ImageDraw, ImageFont

from z3dmods import ctxb, pica_texture, room_art

# The games whose patch draws these menus.
GAMES = ("mm3d", "oot3d")
# The guest's copy of the atlas at GUEST_SCALE pixels a point.
GUEST_SCALE = 0.25
# A piece's drawing passes no more pixels than this: a piece so large is supersampled less.
SUPERSAMPLE_PIXELS = 24_000_000
# Points between pieces, so a piece's edge never samples its neighbour.
PAD = 4

INK = (58, 40, 28, 255)
PAPER = (236, 224, 196, 255)
DARK = (44, 30, 22, 255)
GOLD = (214, 170, 70, 255)
DIM = (150, 130, 105, 255)
HI = (250, 240, 214, 255)
CELL_FILL = (245, 236, 212, 255)
CELL_EDGE = (200, 180, 140, 255)
EMPTY_EDGE = (210, 195, 165, 255)
FACE = {"A": (90, 160, 90, 255), "B": (190, 70, 60, 255), "X": (70, 110, 190, 255), "Y": (210, 170, 50, 255)}

FONT = Path(__file__).resolve().parents[2] / "sets" / "fonts" / "Jost[wght].ttf"

# The header's tabs: the first one's left edge and their row; the L and R hints either side.
TAB_LEFT = 22
TAB_TOP = 8
TAB_HEIGHT = 16
HEADER_RULE = 29
FOOTER_RULE = 220
# The grid's cells: first cell's corner, pitch and size.
GRID_LEFT = 12
GRID_TOP = 36
CELL = 27
CELL_PITCH = 30
BIG_CELL = 40
CURSOR_GROW = 2
# The eleven slots (docs/plans/pc-controls-hud.md): Y, B, RB and the D-pad, then LB with A, B, X, Y.
SLOT_ROWS = (("Y", "B", "RB", "^", ">", "v", "<"), ("A", "B", "X", "Y"))
SLOT_WIDTH = 20
SLOT_HEIGHT = 24
SLOT_PITCH = 22
SLOT_ROW_PITCH = 29
SLOT_BADGE = 24
# A slot's button glyph: its middle down the cell, clear of the item over it, and its half size; it
# hangs past the cell's foot.
GLYPH_Y = 21
GLYPH_HALF = 6
GLYPH_FOOT = GLYPH_Y + GLYPH_HALF + 1
# The selected slot's ring: its width outside the cell and the glyph's foot.
RING = 2
CLOCK_DIGIT = 7
CLOCK_HEIGHT = 12
# The Songs tab: a row of the list, its dot, and the staff of five lines.
ROW_WIDTH = 212
ROW_HEIGHT = 14
DOT = 6
# A note of a song on touch, white for the page to tint (patch/common/coloured_notes.hpp).
NOTE_WIDTH = 12
NOTE_HEIGHT = 16
NOTE_EDGE = (36, 26, 20)
# Stretched to the staff's width by the patch: its lines are the same all along.
STAFF_WIDTH = 8
STAFF_LINES = 5
STAFF_TOP = 3
STAFF_GAP = 6
SONG_BLUE = (70, 110, 190, 255)
# The notebook: a done step's stamp and a failed one's mark; the days' lanes and headers, as the
# mockup colours them; an event's bar, the cursor's outline on one and the current time's line.
STAMP = (176, 52, 44, 255)
DAY_LANES = ((164, 196, 240, 255), (246, 228, 160, 255), (240, 182, 200, 255))
DAY_HEADS = ((108, 143, 200, 255), (200, 180, 108, 255), (200, 124, 150, 255))
DAY_WIDTH = 100
DAY_HEAD_HEIGHT = 12
BAR = (66, 108, 176, 255)
BAR_HEIGHT = 5


def _font(points: float, weight: int, scale: float) -> ImageFont.FreeTypeFont:
    font = ImageFont.truetype(str(FONT), max(1, round(points * scale)))
    font.set_variation_by_axes([weight])
    return font


@dataclass(frozen=True)
class Piece:
    name: str
    width: int
    height: int
    draw: Callable[[ImageDraw.ImageDraw, float], None]
    # What it is while the screen is played by touch, where that differs: no button's name.
    touch: Callable[[ImageDraw.ImageDraw, float], None] | None = None
    # And with a PlayStation pad, where it names a button.
    playstation: Callable[[ImageDraw.ImageDraw, float], None] | None = None
    # One colour the patch stretches: read this far inside its edges, or the clear texels beside it
    # show as a lighter band at the edges of what it fills.
    inset: int = 0
    # Made whole at `scale` pixels a point rather than by `draw`.
    image: Callable[[float], Image.Image] | None = None


def _box(d: ImageDraw.ImageDraw, s: float, box: tuple[float, float, float, float], radius: float,
         fill=None, outline=None, width: float = 1) -> None:
    d.rounded_rectangle(tuple(v * s for v in box), radius * s, fill=fill, outline=outline,
                        width=max(1, round(width * s)) if outline else 0)


# The frame: the backdrop, the paper panel inset PANEL_INSET from the screen's edges, its
# corners' and edges' slices PANEL_CORNER wide around a stretched middle, and the gold rules.
PANEL_INSET = 4
PANEL_RADIUS = 8
PANEL_BORDER = 2
PANEL_CORNER = 10
PANEL_MIDDLE = 4
RULE_LEFT = 10
RULE_RIGHT = 390


def _panel_slice(column: int, row: int) -> Piece:
    """One of the panel's nine slices: a small panel drawn whole and cut, column and row 0 to 2."""
    side = 2 * PANEL_CORNER + PANEL_MIDDLE
    cuts = (0, PANEL_CORNER, PANEL_CORNER + PANEL_MIDDLE, side)
    left, top = cuts[column], cuts[row]
    width, height = cuts[column + 1] - left, cuts[row + 1] - top

    def draw(d: ImageDraw.ImageDraw, s: float) -> None:
        _box(d, s, (-left, -top, side - left, side - top), PANEL_RADIUS, PAPER, GOLD, PANEL_BORDER)

    names = (("tl", "t", "tr"), ("l", "c", "r"), ("bl", "b", "br"))
    return Piece(f"panel_{names[row][column]}", width, height, draw)


# A PlayStation pad's marks where an Xbox one has these letters, as lines on a button 72 wide (the circle is
# drawn as one), and their colours.
PLAYSTATION_MARKS = {
    "A": ("#8DB4F2", (((22.5, 22.5), (49.5, 49.5)), ((49.5, 22.5), (22.5, 49.5)))),
    "B": ("#FF6B6B", ()),
    "X": ("#F29AC8", (((22, 22), (50, 22), (50, 50), (22, 50), (22, 22)),)),
    "Y": ("#4FD6A8", (((36, 17.5), (53.5, 47.5), (18.5, 47.5), (36, 17.5)),)),
}


def _glyph_kind(button: str) -> str:
    return "square" if button in "^>v<" else "pill" if button == "RB" else "round"


def _glyph_shape(d: ImageDraw.ImageDraw, s: float, cx: float, cy: float, kind: str, fill) -> None:
    """The glyph's outline filled: the D-pad's square, RB's pill or a face button's disc."""
    h = GLYPH_HALF
    if kind == "square":
        _box(d, s, (cx - h, cy - h, cx + h, cy + h), 2, fill)
    elif kind == "pill":
        _box(d, s, (cx - h - 2, cy - h + 1, cx + h + 2, cy + h - 1), 4, fill)
    else:
        d.ellipse(((cx - h) * s, (cy - h) * s, (cx + h) * s, (cy + h) * s), fill=fill)


def _playstation_mark(d: ImageDraw.ImageDraw, s: float, cx: float, cy: float, button: str) -> None:
    """The mark of the button that sits where an Xbox pad has `button`, in port-assets' gamepad-playstation's shapes."""
    colour, lines = PLAYSTATION_MARKS[button]
    unit, width = 2 * GLYPH_HALF / 72, max(1, round(6.6 * 2 * GLYPH_HALF / 72 * s))
    if button == "B":
        r = 16 * unit * s + width / 2
        d.ellipse((cx * s - r, cy * s - r, cx * s + r, cy * s + r), outline=colour, width=width)
        return
    for line in lines:
        points = [((cx + (x - 36) * unit) * s, (cy + (y - 36) * unit) * s) for x, y in line]
        d.line(points, fill=colour, width=width)
        for x, y in points:
            d.ellipse((x - width / 2, y - width / 2, x + width / 2, y + width / 2), fill=colour)


def _playstation_glyph(d: ImageDraw.ImageDraw, s: float, cx: float, cy: float, button: str) -> None:
    kind = _glyph_kind(button)
    if kind == "square":
        _glyph(d, s, cx, cy, button)
        return
    _glyph_shape(d, s, cx, cy, kind, INK)
    if kind == "pill":
        d.text((cx * s, cy * s), "R1", font=_font(7, 700, s), fill=PAPER, anchor="mm")
        return
    _playstation_mark(d, s, cx, cy, button)


def _glyph(d: ImageDraw.ImageDraw, s: float, cx: float, cy: float, button: str) -> None:
    kind = _glyph_kind(button)
    _glyph_shape(d, s, cx, cy, kind, INK if kind != "round" else FACE[button])
    if kind == "square":
        t = 3.5
        points = {"^": [(0, -t), (t, t * 0.7), (-t, t * 0.7)], "v": [(0, t), (t, -t * 0.7), (-t, -t * 0.7)],
                  ">": [(t, 0), (-t * 0.7, t), (-t * 0.7, -t)], "<": [(-t, 0), (t * 0.7, t), (t * 0.7, -t)]}[button]
        d.polygon([((cx + x) * s, (cy + y) * s) for x, y in points], fill=PAPER)
        return
    if kind == "pill":
        d.text((cx * s, cy * s), "RB", font=_font(7, 700, s), fill=PAPER, anchor="mm")
        return
    d.text((cx * s, cy * s), button, font=_font(8, 700, s), fill=PAPER, anchor="mm")


def slot_place(row: int, column: int) -> tuple[int, int]:
    """A slot's corner in the slot bar."""
    return (SLOT_BADGE if row else 0) + column * SLOT_PITCH, row * SLOT_ROW_PITCH


# The chord's badge left of the second row, "LB+" or "L1+": its box in the slot bar.
CHORD_BADGE = (0, SLOT_ROW_PITCH + 4, 20, SLOT_ROW_PITCH + 14)


def _chord_badge(d: ImageDraw.ImageDraw, s: float, top: float, words: str = "LB+") -> None:
    x0, y0, x1, y1 = CHORD_BADGE
    _box(d, s, (x0, top, x1, top + y1 - y0), 4, DIM)
    d.text(((x0 + x1) / 2 * s, (top + (y1 - y0) / 2) * s), words, font=_font(7, 700, s), fill=PAPER,
           anchor="mm")


def _slot_cell(d: ImageDraw.ImageDraw, s: float, x: float = 0, y: float = 0) -> None:
    """A slot's cell with its empty ring, its corner at (x, y)."""
    _box(d, s, (x, y, x + SLOT_WIDTH, y + SLOT_HEIGHT), 3, CELL_FILL, CELL_EDGE, 1)
    d.ellipse(((x + 4) * s, (y + 1.5) * s, (x + 16) * s, (y + 13.5) * s), outline=EMPTY_EDGE, width=max(1, round(s)))


def _slot_bar(d: ImageDraw.ImageDraw, s: float, words: str = "LB+", glyph=_glyph) -> None:
    """The slots' cells and the chord's badge, each its pad button drawn under it (MM3D). OoT3D
    draws its cells one by one (slot_cell, slot_chord): the keyboard shows only its eight, and the
    patch labels each from the prompt sheet."""
    _chord_badge(d, s, CHORD_BADGE[1], words)
    for row, buttons in enumerate(SLOT_ROWS):
        for column, button in enumerate(buttons):
            x, y = slot_place(row, column)
            _slot_cell(d, s, x, y)
            glyph(d, s, x + SLOT_WIDTH / 2, y + GLYPH_Y, button)


# The keyboard's slots, on its keys 1 to 8.
KEYBOARD_SLOTS = 8


def _slot_key(number: int) -> Piece:
    """A slot's cell with its key's cap at its foot (MM3D's keyboard)."""
    def draw(d: ImageDraw.ImageDraw, s: float) -> None:
        _slot_cell(d, s)
        _glyph_shape(d, s, SLOT_WIDTH / 2, GLYPH_Y, "square", INK)
        d.text((SLOT_WIDTH / 2 * s, GLYPH_Y * s), str(number), font=_font(9, 700, s), fill=PAPER, anchor="mm")

    return Piece(f"slot_key{number}", SLOT_WIDTH, GLYPH_FOOT, draw)


def _slot_bar_touch(d: ImageDraw.ImageDraw, s: float) -> None:
    """The slots' cells alone: a finger presses the cell."""
    for row, buttons in enumerate(SLOT_ROWS):
        for column in range(len(buttons)):
            _slot_cell(d, s, *slot_place(row, column))


def _slot_ring_touch(d: ImageDraw.ImageDraw, s: float) -> None:
    """The ring around a slot's cell with nothing hanging below it."""
    _box(d, s, (RING / 2, RING / 2, SLOT_WIDTH + 1.5 * RING, SLOT_HEIGHT + 1.5 * RING), 4, None, GOLD, RING)


def _slot_ring_box(d: ImageDraw.ImageDraw, s: float) -> None:
    """The ring around a slot's cell and the glyph hanging below it, RING outside both, as one
    rounded box: the glyph is a prompt sheet's cell of any shape (a key cap, a face button)."""
    _box(d, s, (RING / 2, RING / 2, SLOT_WIDTH + 1.5 * RING, GLYPH_FOOT + 1.5 * RING), 4, None, GOLD, RING)


def _grown(shape: Image.Image, by: int) -> Image.Image:
    """`shape` grown by a square reaching `by` pixels each way: what MaxFilter gives, whose cost rises
    with the square's size, here from copies moved twice as far each time."""
    width, height = shape.size
    for x, y in ((1, 0), (0, 1)):
        reach = 0
        while reach < by:
            step = min(by - reach, 2 * reach + 1)
            back = shape.crop((-x * step, -y * step, width - x * step, height - y * step))
            on = shape.crop((x * step, y * step, width + x * step, height + y * step))
            shape = ImageChops.lighter(ImageChops.lighter(shape, back), on)
            reach += step
    return shape


def _slot_ring(kind: str) -> Piece:
    """The ring around a slot's cell and the glyph hanging below it, RING outside both."""
    def draw(d: ImageDraw.ImageDraw, s: float) -> None:
        size = (round((SLOT_WIDTH + 2 * RING) * s), round((GLYPH_FOOT + 2 * RING) * s))
        shape = Image.new("L", size, 0)
        sd = ImageDraw.Draw(shape)
        _box(sd, s, (RING, RING, RING + SLOT_WIDTH, RING + SLOT_HEIGHT), 3, 255)
        _glyph_shape(sd, s, RING + SLOT_WIDTH / 2, RING + GLYPH_Y, kind, 255)
        grown = _grown(shape, round(RING * s))
        ring = grown.copy()
        ring.paste(0, mask=shape)
        d.bitmap((0, 0), ring, fill=GOLD)

    return Piece(f"slot_ring_{kind}", SLOT_WIDTH + 2 * RING, GLYPH_FOOT + 2 * RING, draw, _slot_ring_touch)


def _staff(d: ImageDraw.ImageDraw, s: float) -> None:
    for line in range(STAFF_LINES):
        y = (STAFF_TOP + line * STAFF_GAP) * s
        d.line((0, y, STAFF_WIDTH * s, y), fill=DIM, width=max(1, round(0.75 * s)))


def _digit(character: str, name: str) -> Piece:
    def draw(d: ImageDraw.ImageDraw, s: float) -> None:
        d.text((CLOCK_DIGIT / 2 * s, CLOCK_HEIGHT / 2 * s), character, font=_font(10, 600, s), fill=INK, anchor="mm")

    return Piece(name, CLOCK_DIGIT, CLOCK_HEIGHT, draw)


def _tabs(width: int) -> tuple[Piece, Piece]:
    """A game's tab, lit and not."""
    return (Piece("tab_on", width, TAB_HEIGHT, lambda d, s: _box(d, s, (0, 0, width, TAB_HEIGHT), 4, INK)),
            Piece("tab_off", width, TAB_HEIGHT, lambda d, s: _box(d, s, (0, 0, width, TAB_HEIGHT), 4, PAPER, INK, 1)))


HEART = 18


def _heart(d: ImageDraw.ImageDraw, s: float, edge, fill) -> None:
    """Two discs over a wedge, in `edge` and again a point smaller in `fill`."""
    for inset, colour in ((0.0, edge), (1.2, fill)):
        r = 4.7 - inset
        for cx in (5.0, HEART - 5.0):
            d.ellipse(((cx - r) * s, (6 - r) * s, (cx + r) * s, (6 + r) * s), fill=colour)
        # From the discs' sides to the foot, along their tangents.
        side, foot = 5.0 - r * 0.78, HEART - 1.0 - inset * 1.3
        shoulder = 6 + r * 0.62
        d.polygon([(x * s, y * s) for x, y in
                   ((side, shoulder), (HEART / 2, foot), (HEART - side, shoulder), (HEART / 2, 4 + inset))], fill=colour)


# Both games' pieces.
def _note(d: ImageDraw.ImageDraw, s: float) -> None:
    """A quaver: its edge, then the same shape inside it, white."""
    for fill, grow in ((NOTE_EDGE, 0.9), ("white", 0.0)):
        d.ellipse(((1.4 - grow) * s, (10.4 - grow) * s, (7.4 + grow) * s, (15.0 + grow) * s), fill=fill)
        d.rectangle(((6.0 - grow) * s, (1.4 - grow) * s, (7.4 + grow) * s, (12.8 + grow) * s), fill=fill)
        d.polygon([(x * s, y * s) for x, y in ((6.6, 1.4 - grow), (11.0 + grow, 5.6), (10.4 + grow, 8.6 + grow),
                                               (9.2, 6.8 + grow), (6.6, 5.6 + grow))], fill=fill)


COMMON = (
    Piece("dark", 4, 4, lambda d, s: d.rectangle((0, 0, 4 * s, 4 * s), fill=DARK),
          inset=1),
    *(_panel_slice(column, row) for row in range(3) for column in range(3)),
    Piece("cell", CELL, CELL, lambda d, s: _box(d, s, (0.5, 0.5, CELL - 0.5, CELL - 0.5), 4, CELL_FILL, CELL_EDGE, 1)),
    Piece("cell_empty", CELL, CELL, lambda d, s: _box(d, s, (0.5, 0.5, CELL - 0.5, CELL - 0.5), 4, None, EMPTY_EDGE, 1)),
    Piece("cell_big", BIG_CELL, BIG_CELL,
          lambda d, s: _box(d, s, (0.5, 0.5, BIG_CELL - 0.5, BIG_CELL - 0.5), 5, CELL_FILL, CELL_EDGE, 1)),
    Piece("cursor", CELL + 2 * CURSOR_GROW, CELL + 2 * CURSOR_GROW,
          lambda d, s: _box(d, s, (1, 1, CELL + 2 * CURSOR_GROW - 1, CELL + 2 * CURSOR_GROW - 1), 5, None, GOLD, 2)),
    Piece("rule", 4, 4, lambda d, s: d.rectangle((0, 0, 4 * s, 4 * s), fill=GOLD)),
    Piece("row_on", ROW_WIDTH, ROW_HEIGHT,
          lambda d, s: _box(d, s, (0.5, 0.5, ROW_WIDTH - 0.5, ROW_HEIGHT - 0.5), 4, HI, GOLD, 1)),
    Piece("dot_on", DOT, DOT,
          lambda d, s: d.ellipse((0.5 * s, 0.5 * s, (DOT - 0.5) * s, (DOT - 0.5) * s), fill=SONG_BLUE, outline=INK,
                                 width=max(1, round(0.75 * s)))),
    Piece("dot_off", DOT, DOT,
          lambda d, s: d.ellipse((0.5 * s, 0.5 * s, (DOT - 0.5) * s, (DOT - 0.5) * s), outline=INK,
                                 width=max(1, round(0.75 * s)))),
    Piece("note", NOTE_WIDTH, NOTE_HEIGHT, _note),
    Piece("staff", STAFF_WIDTH, 2 * STAFF_TOP + (STAFF_LINES - 1) * STAFF_GAP, _staff),
    *(_digit(str(n), f"digit{n}") for n in range(10)),
    _digit(":", "colon"),
    _digit("/", "slash"),
)

def _made(name: str, width: int, height: int, image: Callable[[float], Image.Image]) -> Piece:
    return Piece(name, width, height, lambda d, s: None, image=image)


def _room(own: tuple[Piece, ...]) -> tuple[Piece, ...]:
    """The menu that stands as a room's walls (room_art.py), with the game's own parts of it."""
    names = (("tl", "t", "tr"), ("l", None, "r"), ("bl", "b", "br"))
    sides = (room_art.BEVEL, room_art.BEVEL_MIDDLE, room_art.BEVEL)
    return (
        _made("room_stone", room_art.STONE, room_art.STONE, room_art.stone),
        *(_made(f"room_bevel_{name}", sides[column], sides[row], room_art.bevel(column, row))
          for row, line in enumerate(names) for column, name in enumerate(line) if name),
        Piece("room_shade", 4, 4, room_art.shade, inset=1),
        Piece("room_picked", room_art.PICKED, room_art.PICKED, room_art.picked),
        Piece("room_pointer", *room_art.POINTER, room_art.pointer),
        Piece("room_note", *room_art.NOTE, room_art.note),
        *(Piece(f"room_digit{n}", *room_art.DIGIT, room_art.digit(str(n))) for n in range(10)),
        _made("room_heart", room_art.HEART, room_art.HEART, room_art.heart(full=False)),
        _made("room_heart_full", room_art.HEART, room_art.HEART, room_art.heart(full=True)),
        *own,
    )


MM3D = (
    *_room((Piece("room_ring", room_art.RING, room_art.RING, room_art.ring),
            Piece("room_colon", *room_art.DIGIT, room_art.digit(":")))),
    _made("note_paper", room_art.PAPER, room_art.PAPER, room_art.paper),
    Piece("note_white", 4, 4, room_art.white, inset=1),
    Piece("note_corner", room_art.NOTE_CORNER, room_art.NOTE_CORNER, room_art.note_corner),
    Piece("note_coin", room_art.MARK, room_art.MARK, room_art.coin(known=True)),
    Piece("note_coin_done", room_art.MARK, room_art.MARK, room_art.coin(known=False)),
    Piece("note_mask", room_art.MARK, room_art.MARK, room_art.mask_mark),
    Piece("note_bow", room_art.MARK, room_art.MARK, room_art.bow),
    Piece("note_sticker", *room_art.STICKER, room_art.sticker),
    Piece("note_more", *room_art.MORE, room_art.more),
    Piece("note_time", *room_art.TIME, room_art.time_pointer),
    Piece("note_box", room_art.BOX_CORNER, room_art.BOX_CORNER, room_art.box_corner),
    *_tabs(45),
    # The pieces of heart: the heart empty, and full to be cut in quarters.
    Piece("heart_empty", HEART, HEART, lambda d, s: _heart(d, s, EMPTY_EDGE, CELL_FILL)),
    Piece("heart_full", HEART, HEART, lambda d, s: _heart(d, s, INK, STAMP)),
    Piece("slot_bar", 6 * SLOT_PITCH + SLOT_WIDTH, SLOT_ROW_PITCH + GLYPH_FOOT, _slot_bar, _slot_bar_touch,
          lambda d, s: _slot_bar(d, s, "L1+", _playstation_glyph)),
    *(_slot_key(number) for number in range(1, KEYBOARD_SLOTS + 1)),
    *(_slot_ring(kind) for kind in ("round", "pill", "square")),
    Piece("dot_stamp", DOT, DOT, lambda d, s: d.ellipse((0, 0, DOT * s, DOT * s), fill=STAMP)),
    Piece("dot_failed", DOT, DOT,
          lambda d, s: (d.ellipse((0, 0, DOT * s, DOT * s), fill=DIM),
                        d.line((1.5 * s, (DOT - 1.5) * s, (DOT - 1.5) * s, 1.5 * s), fill=PAPER,
                               width=max(1, round(s))))),
    *(Piece(f"lane{n + 1}", 4, 4, lambda d, s, c=colour: d.rectangle((0, 0, 4 * s, 4 * s), fill=c))
      for n, colour in enumerate(DAY_LANES)),
    *(Piece(f"day_head{n + 1}", DAY_WIDTH, DAY_HEAD_HEIGHT,
            lambda d, s, c=colour: _box(d, s, (0, 0, DAY_WIDTH, DAY_HEAD_HEIGHT), 4, c))
      for n, colour in enumerate(DAY_HEADS)),
    Piece("bar", 8, BAR_HEIGHT, lambda d, s: _box(d, s, (0, 0, 8, BAR_HEIGHT), 1, BAR)),
    Piece("bar_cursor", 12, BAR_HEIGHT + 4,
          lambda d, s: _box(d, s, (0.75, 0.75, 11.25, BAR_HEIGHT + 3.25), 2, None, STAMP, 1.5)),
    Piece("now", 4, 4, lambda d, s: d.rectangle((0, 0, 4 * s, 4 * s), fill=STAMP)),
)

OOT3D = (
    *_room((Piece("room_corner", room_art.CORNER, room_art.CORNER, room_art.corner),
            _made("room_wheel", room_art.WHEEL, room_art.WHEEL, room_art.wheel))),
    *_tabs(52),
    Piece("slot_cell", SLOT_WIDTH, SLOT_HEIGHT, _slot_cell),
    Piece("slot_chord", CHORD_BADGE[2] - CHORD_BADGE[0], CHORD_BADGE[3] - CHORD_BADGE[1],
          lambda d, s: _chord_badge(d, s, 0), playstation=lambda d, s: _chord_badge(d, s, 0, "L1+")),
    Piece("slot_ring", SLOT_WIDTH + 2 * RING, GLYPH_FOOT + 2 * RING, _slot_ring_box),
    # The ground of a count on a cell's corner, for one digit and for two.
    *(Piece(f"count{digits}", width, 10,
            lambda d, s, w=width: _box(d, s, (0.5, 0.5, w - 0.5, 9.5), 2.5, PAPER, CELL_EDGE, 1))
      for digits, width in ((1, 9), (2, 14))),
)


@dataclass(frozen=True)
class Atlas:
    """A game's atlas: its pieces, the points between its header's tabs, its side in points, the
    pack's pixels a point and how many times larger each piece is drawn before it is reduced (its
    anti-aliasing)."""

    pieces: tuple[Piece, ...]
    tab_gap: int
    side: int = 256
    pack_scale: int = 10
    supersample: int = 4

    @property
    def tab_width(self) -> int:
        return next(piece.width for piece in self.pieces if piece.name == "tab_on")


ATLASES = {"mm3d": Atlas(COMMON + MM3D, 3), "oot3d": Atlas(COMMON + OOT3D, 4)}


@dataclass(frozen=True)
class Placed:
    piece: Piece
    x: int
    y: int


def _layout(atlas: Atlas) -> list[Placed]:
    """Each piece as high as it goes, the tallest first, in the first free place PAD apart from the ones before."""
    placed: list[Placed] = []
    # A piece takes its PAD to the right and below with it, which may lie outside the atlas.
    side = atlas.side + PAD
    taken = np.zeros((side, side), int)
    for piece in sorted(atlas.pieces, key=lambda piece: (-piece.height, -piece.width)):
        width, height = piece.width + PAD, piece.height + PAD
        sums = np.pad(taken, ((1, 0), (1, 0))).cumsum(0).cumsum(1)
        filled = sums[height:, width:] - sums[:-height, width:] - sums[height:, :-width] + sums[:-height, :-width]
        free = np.argwhere(filled == 0)
        if not len(free):
            raise ValueError(f"the menu atlas is full at {piece.name}")
        y, x = (int(at) for at in free[0])
        placed.append(Placed(piece, x, y))
        taken[y:y + height, x:x + width] = 1
    return placed


def _drawn(piece: Piece, scale: float, supersample: int, look: str) -> Image.Image:
    """The piece, as `look` (a Piece field) has it, or as it is where it has none, at `scale` pixels a point, drawn larger and reduced for smooth edges."""
    size = (round(piece.width * scale), round(piece.height * scale))
    if piece.image is not None:
        return piece.image(scale).resize(size, Image.LANCZOS)
    times = supersample
    while times > 1 and size[0] * size[1] * times * times > SUPERSAMPLE_PIXELS:
        times -= 1
    large = Image.new("RGBA", (size[0] * times, size[1] * times), (0, 0, 0, 0))
    (getattr(piece, look) or piece.draw)(ImageDraw.Draw(large), scale * times)
    if times == 1:
        return large
    # Reduced with premultiplied colour, so the transparent edge's black does not darken it.
    premultiplied = large.convert("RGBa").reduce(times)
    return premultiplied.convert("RGBA")


def image(atlas: Atlas, scale: float, look: str = "draw") -> Image.Image:
    out = Image.new("RGBA", (round(atlas.side * scale),) * 2, (0, 0, 0, 0))
    for at in _layout(atlas):
        piece = _drawn(at.piece, scale, atlas.supersample, look)
        edge = round(PAD / 2 * scale)
        left, top = round(at.x * scale) - edge, round(at.y * scale) - edge
        out.alpha_composite(_bled(piece, edge), (max(left, 0), max(top, 0)), (max(-left, 0), max(-top, 0)))
    return _clear_coloured(out)


def _clear_coloured(image: Image.Image) -> Image.Image:
    """The image with each clear pixel beside a drawn one in that one's colour. A texture's filter
    mixes a pixel's colour in whatever its alpha, so black there darkens every edge that is drawn
    at another size than the sheet's."""
    pixels = np.array(image)
    # Two pixels out: the filter reads one, and the pack's image is drawn down to a quarter.
    for _ in range(2):
        drawn = pixels[..., :3].any(axis=2) | (pixels[..., 3] > 0)
        total = np.zeros((*drawn.shape, 3), np.uint16)
        count = np.zeros(drawn.shape, np.uint16)
        for axis, step in ((0, 1), (0, -1), (1, 1), (1, -1)):
            # Rolled round the sheet's border, whose pixels are clear on both sides.
            near = np.roll(drawn, step, axis)
            total += np.roll(pixels[..., :3], step, axis) * near[..., None]
            count += near
        reached = ~drawn & (count > 0)
        pixels[reached, :3] = total[reached] // count[reached][:, None]
    return Image.fromarray(pixels, "RGBA")


def _bled(piece: Image.Image, edge: int) -> Image.Image:
    """The piece with its outer pixels repeated `edge` wide, so a stretched piece's filtering
    samples its own edge rather than the gap."""
    w, h = piece.size
    out = Image.new("RGBA", (w + 2 * edge, h + 2 * edge), (0, 0, 0, 0))
    out.paste(piece.resize((w + 2 * edge, h + 2 * edge), Image.NEAREST), (0, 0))
    out.paste(piece.crop((0, 0, w, 1)).resize((w, edge)), (edge, 0))
    out.paste(piece.crop((0, h - 1, w, h)).resize((w, edge)), (edge, h + edge))
    out.paste(piece.crop((0, 0, 1, h)).resize((edge, h)), (0, edge))
    out.paste(piece.crop((w - 1, 0, w, h)).resize((edge, h)), (w + edge, edge))
    out.paste(piece, (edge, edge))
    return out


def _guest(atlas: Atlas, large: Image.Image) -> tuple[Image.Image, bytes]:
    """The guest's copy of the pack's image and its `ctxb` file: one RGBA4 texture."""
    small = large.resize((round(atlas.side * GUEST_SCALE),) * 2, Image.LANCZOS)
    return small, ctxb.single(pica_texture.encode_rgba4(small), small.width, small.height, pica_texture.RGBA4)


# The pack's variants (app/src/prompt_art.hpp) an atlas can look different in, each a field of Piece.
VARIANTS = ("touch", "playstation")


@dataclass(frozen=True)
class PackImages:
    """The pack's replacement of the guest's copy by its file name, and the same for each of the pack's
    variants the atlas looks different in."""

    images: dict[str, bytes]
    variants: dict[str, dict[str, bytes]]


def _png(image: Image.Image) -> bytes:
    out = io.BytesIO()
    image.save(out, "PNG", compress_level=1)
    return out.getvalue()


def pack_images(game: str, new_hash: bool) -> PackImages:
    """Empty for a game without an atlas."""
    if game not in GAMES:
        return PackImages({}, {})
    atlas = ATLASES[game]
    large = image(atlas, atlas.pack_scale)
    small, data = _guest(atlas, large)
    pixels = data[0x48:]
    name = pica_texture.pack_name(pica_texture.decode(pixels, small.width, small.height, pica_texture.RGBA4),
                                  pixels, pica_texture.RGBA4, new_hash)
    looks = [look for look in VARIANTS if any(getattr(piece, look) for piece in atlas.pieces)]
    return PackImages({name: _png(large)}, {look: {name: _png(image(atlas, atlas.pack_scale, look))} for look in looks})


def generate(game: str, out: Path) -> Path | None:
    """`menu_atlas.hpp`: the guest's `ctxb`, each piece's texture rect and size, and the geometry;
    None for another game."""
    if game not in GAMES:
        return None
    atlas = ATLASES[game]
    _, data = _guest(atlas, image(atlas, atlas.pack_scale))
    lines = ["// Generated by tools/z3dmods/menu_atlas.py; do not edit.", "#pragma once", "",
             "#include <stdint.h>", "", f"namespace z3dmods::{game} {{", "",
             "// A piece's texture rect (its top left u, v and its width and height in texture units) and its",
             "// size in the top screen's points.",
             "struct AtlasPiece {", "  float u;", "  float v;", "  float uWidth;", "  float vHeight;",
             "  float width;", "  float height;", "};", ""]
    side = atlas.side
    names = {p.name for p in atlas.pieces}
    for at in sorted(_layout(atlas), key=lambda at: atlas.pieces.index(at.piece)):
        p = at.piece
        name = "".join(part.capitalize() for part in p.name.split("_"))
        lines.append(f"inline constexpr AtlasPiece kAtlas{name} = {{{(at.x + p.inset) / side}F, "
                     f"{(at.y + p.inset) / side}F, {(p.width - 2 * p.inset) / side}F, "
                     f"{(p.height - 2 * p.inset) / side}F, {p.width}.0F, {p.height}.0F}};")
    lines += ["inline constexpr AtlasPiece kAtlasDigits[10] = {"
              + ", ".join(f"kAtlasDigit{n}" for n in range(10)) + "};"]
    if "lane1" in names:
        lines += ["inline constexpr AtlasPiece kAtlasLanes[3] = {kAtlasLane1, kAtlasLane2, kAtlasLane3};",
                  "inline constexpr AtlasPiece kAtlasDayHeads[3] = {kAtlasDayHead1, kAtlasDayHead2, kAtlasDayHead3};"]
    if "room_stone" in names:
        lines += ["inline constexpr AtlasPiece kAtlasRoomDigits[10] = {"
                  + ", ".join(f"kAtlasRoomDigit{n}" for n in range(10)) + "};"]
    if "slot_ring_round" in names:
        rings = [f"kAtlasSlotRing{_glyph_kind(button).capitalize()}" for row in SLOT_ROWS for button in row]
        lines += [f"// Each slot's ring, by slot.\ninline constexpr AtlasPiece kAtlasSlotRings[{len(rings)}] = {{"
                  + ", ".join(rings) + "};",
                  "// The keyboard's slots.",
                  f"inline constexpr AtlasPiece kAtlasSlotKeys[{KEYBOARD_SLOTS}] = {{"
                  + ", ".join(f"kAtlasSlotKey{n}" for n in range(1, KEYBOARD_SLOTS + 1)) + "};"]
    lines += ["// The frame's panel, its slices' corner side and the rules' ends; a slot's glyph's middle",
              "// down its cell and its side.",
              f"inline constexpr float kMenuPanelInset = {PANEL_INSET}.0F;",
              f"inline constexpr float kMenuPanelCorner = {PANEL_CORNER}.0F;",
              f"inline constexpr float kMenuRuleLeft = {RULE_LEFT}.0F;",
              f"inline constexpr float kMenuRuleRight = {RULE_RIGHT}.0F;",
              f"inline constexpr float kMenuSlotGlyphY = {GLYPH_Y}.0F;",
              f"inline constexpr float kMenuSlotGlyphSize = {2 * GLYPH_HALF + 2}.0F;",
              f"inline constexpr float kMenuTabWidth = {atlas.tab_width}.0F;"]
    lines += ["", f"inline constexpr float kMenuTabLeft = {TAB_LEFT}.0F;",
              f"inline constexpr float kMenuTabPitch = {atlas.tab_width + atlas.tab_gap}.0F;",
              f"inline constexpr float kMenuTabTop = {TAB_TOP}.0F;",
              f"inline constexpr float kMenuHeaderRule = {HEADER_RULE}.0F;",
              f"inline constexpr float kMenuFooterRule = {FOOTER_RULE}.0F;",
              f"inline constexpr float kMenuGridLeft = {GRID_LEFT}.0F;",
              f"inline constexpr float kMenuGridTop = {GRID_TOP}.0F;",
              f"inline constexpr float kMenuCellPitch = {CELL_PITCH}.0F;",
              f"inline constexpr float kMenuCursorGrow = {CURSOR_GROW}.0F;",
              f"inline constexpr float kMenuSlotPitch = {SLOT_PITCH}.0F;",
              f"inline constexpr float kMenuSlotRowPitch = {SLOT_ROW_PITCH}.0F;",
              f"inline constexpr float kMenuSlotBadge = {SLOT_BADGE}.0F;",
              f"inline constexpr float kMenuSlotRing = {RING}.0F;",
              f"inline constexpr float kMenuClockDigit = {CLOCK_DIGIT}.0F;",
              f"inline constexpr float kMenuStaffTop = {STAFF_TOP}.0F;",
              f"inline constexpr float kMenuStaffGap = {STAFF_GAP}.0F;",
              f"inline constexpr float kMenuDayWidth = {DAY_WIDTH}.0F;", "",
              f"alignas(128) inline constexpr uint8_t kMenuAtlasCtxb[{len(data)}] = {{"]
    for i in range(0, len(data), 24):
        lines.append("    " + ", ".join(f"0x{b:02X}" for b in data[i:i + 24]) + ",")
    lines += ["};", "", f"}} // namespace z3dmods::{game}", ""]
    out.mkdir(parents=True, exist_ok=True)
    header = out / "menu_atlas.hpp"
    header.write_text("\n".join(lines))
    return header
