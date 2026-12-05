"""The single-screen pause menus' own art (docs/plans/single-screen-menu-mockups.md), drawn as the
mockups draw it: one atlas of pieces in the top screen's points, the chrome every tab shares and
the parts placed over it (tab, cells, cursor, slot bar, button pills, clock digits).

The game draws it through its own pictures pointed at a texture the patch makes from the atlas's
small copy (`menu_atlas.hpp`, RGBA4); the texture pack replaces that copy with the atlas drawn at
PACK_SCALE pixels a point, so the menus are as sharp as the game's text at any resolution.
The header also carries the menus' geometry, so the patch places each part where the art
expects it.
"""

from __future__ import annotations

import io
import struct
from collections.abc import Callable
from dataclasses import dataclass
from pathlib import Path

from PIL import Image, ImageDraw, ImageFilter, ImageFont

from z3dmods import pica_texture

# The games whose patch draws these menus.
GAMES = ("mm3d",)
# The atlas in points; the guest's copy at GUEST_SCALE pixels a point, the pack's at PACK_SCALE.
ATLAS = 512
GUEST_SCALE = 0.25
PACK_SCALE = 4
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

# The header's tabs: their left edges, width and row; the L and R hints either side.
TAB_LEFT = 22
TAB_WIDTH = 52
TAB_GAP = 4
TAB_TOP = 8
TAB_HEIGHT = 16
TABS = 5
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
SLOT_ROW_PITCH = 27
SLOT_BADGE = 24
# A slot's button glyph: its middle down the cell and its half size; it hangs past the cell's foot.
GLYPH_Y = 19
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
STAFF_WIDTH = 150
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


def _box(d: ImageDraw.ImageDraw, s: float, box: tuple[float, float, float, float], radius: float,
         fill=None, outline=None, width: float = 1) -> None:
    d.rounded_rectangle(tuple(v * s for v in box), radius * s, fill=fill, outline=outline,
                        width=max(1, round(width * s)) if outline else 0)


def tab_left(index: int) -> int:
    return TAB_LEFT + index * (TAB_WIDTH + TAB_GAP)


def _chrome(d: ImageDraw.ImageDraw, s: float) -> None:
    d.rectangle((0, 0, 400 * s, 240 * s), fill=DARK)
    _box(d, s, (4, 4, 396, 236), 8, PAPER, GOLD, 2)
    hint = _font(9, 700, s)
    d.text((14 * s, 16 * s), "L", font=hint, fill=DIM, anchor="mm")
    d.text(((tab_left(TABS) + 4) * s, 16 * s), "R", font=hint, fill=DIM, anchor="mm")
    for i in range(TABS):
        _box(d, s, (tab_left(i), TAB_TOP, tab_left(i) + TAB_WIDTH, TAB_TOP + TAB_HEIGHT), 4, PAPER, INK, 1)
    d.line((10 * s, HEADER_RULE * s, 390 * s, HEADER_RULE * s), fill=GOLD, width=max(1, round(s)))
    d.line((10 * s, FOOTER_RULE * s, 390 * s, FOOTER_RULE * s), fill=GOLD, width=max(1, round(s)))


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


def _slot_bar(d: ImageDraw.ImageDraw, s: float) -> None:
    _box(d, s, (0, SLOT_ROW_PITCH + 4, 20, SLOT_ROW_PITCH + 14), 4, DIM)
    d.text((10 * s, (SLOT_ROW_PITCH + 9) * s), "LB+", font=_font(7, 700, s), fill=PAPER, anchor="mm")
    for row, buttons in enumerate(SLOT_ROWS):
        for column, button in enumerate(buttons):
            x, y = slot_place(row, column)
            _box(d, s, (x, y, x + SLOT_WIDTH, y + SLOT_HEIGHT), 3, CELL_FILL, CELL_EDGE, 1)
            d.ellipse(((x + 4) * s, (y + 2) * s, (x + 16) * s, (y + 14) * s), outline=EMPTY_EDGE, width=max(1, round(s)))
            _glyph(d, s, x + SLOT_WIDTH / 2, y + GLYPH_Y, button)


def _slot_ring(kind: str) -> Piece:
    """The ring around a slot's cell and the glyph hanging below it, RING outside both."""
    def draw(d: ImageDraw.ImageDraw, s: float) -> None:
        size = (round((SLOT_WIDTH + 2 * RING) * s), round((GLYPH_FOOT + 2 * RING) * s))
        shape = Image.new("L", size, 0)
        sd = ImageDraw.Draw(shape)
        _box(sd, s, (RING, RING, RING + SLOT_WIDTH, RING + SLOT_HEIGHT), 3, 255)
        _glyph_shape(sd, s, RING + SLOT_WIDTH / 2, RING + GLYPH_Y, kind, 255)
        grown = shape.filter(ImageFilter.MaxFilter(2 * round(RING * s) + 1))
        ring = grown.copy()
        ring.paste(0, mask=shape)
        d.bitmap((0, 0), ring, fill=GOLD)

    return Piece(f"slot_ring_{kind}", SLOT_WIDTH + 2 * RING, GLYPH_FOOT + 2 * RING, draw)


def _staff(d: ImageDraw.ImageDraw, s: float) -> None:
    for line in range(STAFF_LINES):
        y = (STAFF_TOP + line * STAFF_GAP) * s
        d.line((0, y, STAFF_WIDTH * s, y), fill=DIM, width=max(1, round(0.75 * s)))


def _pill(label: str) -> Piece:
    width = 12 if len(label) == 1 else 26

    def draw(d: ImageDraw.ImageDraw, s: float) -> None:
        _box(d, s, (0, 0, width, 12), 6, INK)
        d.text((width / 2 * s, 6 * s), label, font=_font(8, 700, s), fill=PAPER, anchor="mm")

    return Piece(f"pill_{label.lower()}", width, 12, draw)


def _digit(character: str, name: str) -> Piece:
    def draw(d: ImageDraw.ImageDraw, s: float) -> None:
        d.text((CLOCK_DIGIT / 2 * s, CLOCK_HEIGHT / 2 * s), character, font=_font(10, 600, s), fill=INK, anchor="mm")

    return Piece(name, CLOCK_DIGIT, CLOCK_HEIGHT, draw)


PIECES = (
    Piece("chrome", 400, 240, _chrome),
    # The chrome's top down to its header rule, for a tab over a screen the game draws (the Map).
    Piece("header", 400, HEADER_RULE + 2, _chrome),
    Piece("tab_on", TAB_WIDTH, TAB_HEIGHT, lambda d, s: _box(d, s, (0, 0, TAB_WIDTH, TAB_HEIGHT), 4, INK)),
    Piece("cell", CELL, CELL, lambda d, s: _box(d, s, (0.5, 0.5, CELL - 0.5, CELL - 0.5), 4, CELL_FILL, CELL_EDGE, 1)),
    Piece("cell_empty", CELL, CELL, lambda d, s: _box(d, s, (0.5, 0.5, CELL - 0.5, CELL - 0.5), 4, None, EMPTY_EDGE, 1)),
    Piece("cell_big", BIG_CELL, BIG_CELL,
          lambda d, s: _box(d, s, (0.5, 0.5, BIG_CELL - 0.5, BIG_CELL - 0.5), 5, CELL_FILL, CELL_EDGE, 1)),
    Piece("cursor", CELL + 2 * CURSOR_GROW, CELL + 2 * CURSOR_GROW,
          lambda d, s: _box(d, s, (1, 1, CELL + 2 * CURSOR_GROW - 1, CELL + 2 * CURSOR_GROW - 1), 5, None, GOLD, 2)),
    Piece("rule", 4, 4, lambda d, s: d.rectangle((0, 0, 4 * s, 4 * s), fill=GOLD)),
    Piece("slot_bar", 6 * SLOT_PITCH + SLOT_WIDTH, SLOT_ROW_PITCH + GLYPH_FOOT, _slot_bar),
    *(_slot_ring(kind) for kind in ("round", "pill", "square")),
    Piece("row_on", ROW_WIDTH, ROW_HEIGHT,
          lambda d, s: _box(d, s, (0.5, 0.5, ROW_WIDTH - 0.5, ROW_HEIGHT - 0.5), 4, HI, GOLD, 1)),
    Piece("dot_on", DOT, DOT,
          lambda d, s: d.ellipse((0.5 * s, 0.5 * s, (DOT - 0.5) * s, (DOT - 0.5) * s), fill=SONG_BLUE, outline=INK,
                                 width=max(1, round(0.75 * s)))),
    Piece("dot_off", DOT, DOT,
          lambda d, s: d.ellipse((0.5 * s, 0.5 * s, (DOT - 0.5) * s, (DOT - 0.5) * s), outline=INK,
                                 width=max(1, round(0.75 * s)))),
    Piece("staff", STAFF_WIDTH, 2 * STAFF_TOP + (STAFF_LINES - 1) * STAFF_GAP, _staff),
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
    _pill("Slot"), _pill("A"), _pill("B"), _pill("Y"),
    *(_digit(str(n), f"digit{n}") for n in range(10)),
    _digit(":", "colon"),
    _digit("/", "slash"),
)


@dataclass(frozen=True)
class Placed:
    piece: Piece
    x: int
    y: int


def _layout() -> list[Placed]:
    """Shelves left to right, top to bottom, PAD apart."""
    placed, x, y, shelf = [], 0, 0, 0
    for piece in PIECES:
        if x + piece.width > ATLAS:
            x, y, shelf = 0, y + shelf + PAD, 0
        placed.append(Placed(piece, x, y))
        x += piece.width + PAD
        shelf = max(shelf, piece.height)
    if y + shelf > ATLAS:
        raise ValueError("the menu atlas is full")
    return placed


def image(scale: float) -> Image.Image:
    atlas = Image.new("RGBA", (round(ATLAS * scale),) * 2, (0, 0, 0, 0))
    for at in _layout():
        piece = Image.new("RGBA", (round(at.piece.width * scale), round(at.piece.height * scale)), (0, 0, 0, 0))
        at.piece.draw(ImageDraw.Draw(piece), scale)
        edge = round(PAD / 2 * scale)
        left, top = round(at.x * scale) - edge, round(at.y * scale) - edge
        atlas.alpha_composite(_bled(piece, edge), (max(left, 0), max(top, 0)), (max(-left, 0), max(-top, 0)))
    return atlas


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


def _guest() -> tuple[Image.Image, bytes]:
    """The guest's copy and its `ctxb` file: one RGBA4 texture."""
    small = image(PACK_SCALE).resize((round(ATLAS * GUEST_SCALE),) * 2, Image.LANCZOS)
    pixels = pica_texture.encode_rgba4(small)
    header = bytearray(0x48)
    header[0:4] = b"ctxb"
    struct.pack_into("<IIIII", header, 4, len(header) + len(pixels), 1, 0, 0x18, len(header))
    header[0x18:0x1C] = b"tex "
    struct.pack_into("<II", header, 0x1C, 0x30, 1)
    struct.pack_into("<IIHHII", header, 0x24, len(pixels), 0x00010001, small.width, small.height,
                     pica_texture.RGBA4, 0)
    return small, bytes(header) + pixels


def pack_images(game: str, new_hash: bool) -> dict[str, bytes]:
    """The pack's replacement of the guest's copy, by its file name; none for another game."""
    if game not in GAMES:
        return {}
    small, data = _guest()
    pixels = data[0x48:]
    out = io.BytesIO()
    image(PACK_SCALE).save(out, "PNG")
    return {pica_texture.pack_name(pica_texture.decode(pixels, small.width, small.height, pica_texture.RGBA4),
                                   pixels, pica_texture.RGBA4, new_hash): out.getvalue()}


def generate(game: str, out: Path) -> Path | None:
    """`menu_atlas.hpp`: the guest's `ctxb`, each piece's texture rect and size, and the geometry;
    None for another game."""
    if game not in GAMES:
        return None
    _, data = _guest()
    lines = ["// Generated by tools/z3dmods/menu_atlas.py; do not edit.", "#pragma once", "",
             "#include <stdint.h>", "", f"namespace z3dmods::{game} {{", "",
             "// A piece's texture rect (its top left u, v and its width and height in texture units) and its",
             "// size in the top screen's points.",
             "struct AtlasPiece {", "  float u;", "  float v;", "  float uWidth;", "  float vHeight;",
             "  float width;", "  float height;", "};", ""]
    for at in _layout():
        p = at.piece
        name = "".join(part.capitalize() for part in p.name.split("_"))
        lines.append(f"inline constexpr AtlasPiece kAtlas{name} = {{{at.x / ATLAS}F, {at.y / ATLAS}F, "
                     f"{p.width / ATLAS}F, {p.height / ATLAS}F, {p.width}.0F, {p.height}.0F}};")
    lines += ["inline constexpr AtlasPiece kAtlasDigits[10] = {"
              + ", ".join(f"kAtlasDigit{n}" for n in range(10)) + "};"]
    lines += ["inline constexpr AtlasPiece kAtlasLanes[3] = {kAtlasLane1, kAtlasLane2, kAtlasLane3};",
              "inline constexpr AtlasPiece kAtlasDayHeads[3] = {kAtlasDayHead1, kAtlasDayHead2, kAtlasDayHead3};"]
    rings = [f"kAtlasSlotRing{_glyph_kind(button).capitalize()}" for row in SLOT_ROWS for button in row]
    lines += [f"// Each slot's ring, by slot.\ninline constexpr AtlasPiece kAtlasSlotRings[{len(rings)}] = {{"
              + ", ".join(rings) + "};"]
    lines += ["", f"inline constexpr float kMenuTabLeft = {TAB_LEFT}.0F;",
              f"inline constexpr float kMenuTabPitch = {TAB_WIDTH + TAB_GAP}.0F;",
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
