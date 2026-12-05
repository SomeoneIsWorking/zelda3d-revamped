"""A game's own text made for the PC: its bitmap font drawn again from an outline font, in the
font file for the game and as texture-pack images at the pack's scale, and the prompt words
of its messages reworded for our inputs. One table per game, sets/text/<game>.json:

- "font": the game's font file, the outline font (sets/fonts/), its weight and the scale of
  the pack's images. The image's name is the hash of the texture the game makes of the font
  (OoT3D: its static glyph texture, patch/oot3d/font_atlas.cpp; MM3D: each sheet).
- "outlined_fonts": the game's outlined bitmap fonts (OoT3D's file-select date), each with the
  same keys; their files stay as they are and only their glyph texture is drawn again
  (outlined_font.py).
- "messages": one table a language, applied in order: the message file, the language (QM:
  its index in the file; GMSG files hold one each) and "edits", a file beside the table with
  the language's own edits: each a regular expression over the message's markup (qm.py,
  gmsg.py) and what to put; "only" or "except" name messages by number. An edit that changes
  nothing is an error."""

from __future__ import annotations

import io
import json
import re
from dataclasses import dataclass
from collections.abc import Callable
from pathlib import Path

from PIL import Image

from z3dmods import gmsg, gzf, outlined_font, pica_texture, qbf, qm, text_font

FONTS = "fonts"


def _png(alpha: Image.Image) -> bytes:
    """A 4-bit alpha texture's replacement: black under the glyphs' coverage, as the game's decodes."""
    blank = Image.new("L", alpha.size)
    buffer = io.BytesIO()
    Image.merge("RGBA", (blank, blank, blank, alpha)).save(buffer, "PNG")
    return buffer.getvalue()


def _name(alpha: Image.Image, new_hash: bool) -> str:
    """The pack's file name for a 4-bit alpha texture."""
    blank = Image.new("L", alpha.size)
    decoded = Image.merge("RGBA", (blank, blank, blank, alpha))
    return pica_texture.pack_name(decoded, pica_texture.encode_a4(alpha), pica_texture.A4, new_hash)


def _draw(outline: text_font.Outline, cells: dict[int, text_font.Cell], scale: int):
    """Every glyph of the bitmap font with an advance: drawn from the outline, or its own cell
    enlarged where the outline font lacks the character."""
    small, large = {}, {}
    for code, cell in cells.items():
        drawn = outline.draw(code) if cell.advance else None
        if drawn is None:
            large[code] = text_font.enlarged(cell.image, scale)
        else:
            small[code] = (drawn.left, drawn.advance, drawn.small)
            large[code] = drawn.large
    return small, large


def _qbf_font(data: bytes, outline_path: Path, weight: int | None, scale: int, new_hash: bool):
    font = qbf.Font.parse(data)
    cells = {g.code: text_font.Cell(g.left, g.advance, font.cells[g.cell]) for g in font.glyphs
             if g.cell < len(font.cells)}
    outline = text_font.Outline(outline_path, weight, cells, scale)
    small, large = _draw(outline, cells, scale)
    redrawn = font.redrawn(small)
    by_cell = {g.cell: large[g.code] for g in font.glyphs if g.code in large}
    blank = Image.new("L", (font.cell_width * scale, font.cell_height * scale))
    big = tuple(by_cell.get(i, blank) for i in range(len(font.cells)))
    texture = qbf.static_texture(redrawn)
    return redrawn.build(), {_name(texture, new_hash): _png(qbf.static_texture(redrawn, big))}, outline.fit()


def _gzf_font(data: bytes, outline_path: Path, weight: int | None, scale: int, new_hash: bool):
    font = gzf.Font.parse(data)
    cells = {g.code: text_font.Cell(g.left, g.advance, font.cell(g)) for g in font.glyphs}
    outline = text_font.Outline(outline_path, weight, cells, scale)
    small, large = _draw(outline, cells, scale)
    redrawn = font.redrawn(small)
    sheets = [Image.new("L", (sheet.width * scale, sheet.height * scale)) for sheet in font.sheets]
    for glyph in font.glyphs:
        sheets[glyph.sheet].paste(large[glyph.code], font.box(glyph, scale)[:2])
    textures = {_name(sheet, new_hash): _png(big) for sheet, big in zip(redrawn.sheets, sheets)}
    return redrawn.build(), textures, outline.fit()


def _edit(markup: str, number: int, edits: list[dict], used: list[int]) -> str:
    for index, edit in enumerate(edits):
        name = f"{number:04X}"
        if name in edit.get("except", ()) or ("only" in edit and name not in edit["only"]):
            continue
        markup, count = re.subn(edit["find"], edit["put"], markup)
        used[index] += count
    return markup


def _check(edits: list[dict], used: list[int]) -> None:
    for edit, count in zip(edits, used):
        if not count:
            raise ValueError(f"the edit {edit['find']!r} changes no message")


def _qm_messages(data: bytes, language: int, edits: list[dict]) -> tuple[bytes, int]:
    messages = qm.Messages.parse(data)
    used = [0] * len(edits)
    changed = 0
    for number, _, texts in messages.entries:
        text = texts.get(language)
        if text is None:
            continue
        markup = qm.to_markup(text)
        edited = _edit(markup, number, edits, used)
        if edited != markup:
            if qm.from_markup(markup) != text:
                raise ValueError(f"message 0x{number:04X} does not read back from its markup")
            texts[language] = qm.from_markup(edited)
            changed += 1
    _check(edits, used)
    return messages.build(), changed


def _reads(text: bytes) -> bool:
    try:
        gmsg.to_markup(text)
    except (UnicodeDecodeError, ValueError):
        return False
    return True


@dataclass(frozen=True)
class Split:
    """Each message from `source` to `source + count` cut at its first line break: its first line
    as `name + n`, the rest as `description + n`, both without colour codes and the closing ones."""

    source: int
    count: int
    name: int
    description: int


# Codes a split part leaves out: colour (3A), instant text (37) and the box's end (2C).
_SPLIT_DROPPED = re.compile(r"\{(?:3A:[0-9A-F]+|37|2C|00)\}")


def _split(markup: str) -> tuple[str, str]:
    name, _, description = _SPLIT_DROPPED.sub("", markup).partition("\n")
    return name.strip(), description


@dataclass(frozen=True)
class PageOf:
    """The second page of one of the game's messages (after its first page break), without colour
    codes and the box's own codes: a "You learned" message's description."""

    source: int


@dataclass(frozen=True)
class PlainOf:
    """One of the game's messages without its colour codes."""

    source: int


@dataclass(frozen=True)
class TitleOf:
    """One of the game's messages without its colour codes and its counter, " ({1E})", which the
    game fills in before printing it: a notebook event's title."""

    source: int


_COUNTER = re.compile(r"\s*\(\{1E\}\)")


# Codes a page leaves out besides a split's: the box's opening (27, 28) and its waits (31).
_PAGE_DROPPED = re.compile(r"\{(?:27|28|31:[0-9A-F]+)\}")


def _page(markup: str) -> str:
    pages = _PAGE_DROPPED.sub("", _SPLIT_DROPPED.sub("", markup)).split("{02}")
    if len(pages) < 2:
        raise ValueError("the message has no second page")
    return pages[1].strip()


def _resolve(text: str | PageOf | PlainOf | TitleOf, file: dict[int, str]) -> str:
    if isinstance(text, PageOf):
        return _page(file[text.source])
    if isinstance(text, PlainOf):
        return _SPLIT_DROPPED.sub("", file[text.source])
    if isinstance(text, TitleOf):
        return _COUNTER.sub("", _SPLIT_DROPPED.sub("", file[text.source]))
    return text


@dataclass(frozen=True)
class Added:
    """Messages of our own for one language: (number, markup or a page of the game's) past the
    file's last, and the splits' parts; the game's message whose entry bytes they copy."""

    messages: list[tuple[int, str | PageOf | PlainOf | TitleOf]]
    like: int
    splits: tuple[Split, ...] = ()

    def all(self, file: dict[int, str]) -> list[tuple[int, str]]:
        """Ours with the pages and the splits' parts of the file's messages (number -> markup), by
        number."""
        ours = [(number, _resolve(text, file)) for number, text in self.messages]
        for split in self.splits:
            for n in range(split.count):
                if split.source + n in file:
                    name, description = _split(file[split.source + n])
                    ours += [(split.name + n, name), (split.description + n, description)]
        return sorted(ours)


def _gmsg_messages(data: bytes, edits: list[dict], added: Added | None) -> tuple[bytes, int]:
    messages = gmsg.Messages.parse(data)
    used = [0] * len(edits)
    changed = 0
    for index, (number, rest, text) in enumerate(messages.entries):
        try:
            markup = gmsg.to_markup(text)
        except (UnicodeDecodeError, ValueError):
            continue
        edited = _edit(markup, number, edits, used)
        if edited != markup:
            if gmsg.from_markup(markup) != text:
                raise ValueError(f"message 0x{number:04X} does not read back from its markup")
            messages.entries[index] = (number, rest, gmsg.from_markup(edited))
            changed += 1
    _check(edits, used)
    ours = added.all({number: gmsg.to_markup(text) for number, _, text in messages.entries
                      if _reads(text)}) if added is not None else []
    if ours:
        first = ours[0][0]
        if any(number >= first for number, _, _ in messages.entries):
            raise ValueError(f"the file already has a message from 0x{first:04X} on")
        if any(a >= b for (a, _), (b, _) in zip(ours, ours[1:])):
            raise ValueError("our messages' numbers do not rise")
        rest = next(entry_rest for number, entry_rest, _ in messages.entries if number == added.like)
        messages.entries += [(number, rest, gmsg.from_markup(markup + "{00}")) for number, markup in ours]
    return messages.build(), changed


def _reads(text: bytes) -> bool:
    try:
        gmsg.to_markup(text)
    except (UnicodeDecodeError, ValueError):
        return False
    return True


def build(read: Callable[[str], bytes], table: Path, new_hash: bool,
          added: Callable[[str], Added] | None = None) -> tuple[dict[str, bytes], dict[str, bytes]]:
    """The game's files to replace (RomFS path -> bytes) and the pack's images (file name -> PNG).
    `read` gives a file of the game as the set has it; `added` gives our own messages for a
    message file's "language"."""
    document = json.loads(table.read_text())
    files: dict[str, bytes] = {}
    textures: dict[str, bytes] = {}
    font = document.get("font")
    if font:
        make = {".qbf": _qbf_font, ".gzf": _gzf_font}[Path(font["file"]).suffix]
        files[font["file"]], textures, fit = make(read(font["file"]), table.parent.parent / FONTS / font["outline"],
                                                  font.get("weight"), font["scale"], new_hash)
        print(f"{font['file']}: {font['outline']} at {fit}")
    for outlined in document.get("outlined_fonts", []):
        redrawn = outlined_font.Redrawn(qbf.Font.parse(read(outlined["file"])),
                                        table.parent.parent / FONTS / outlined["outline"], outlined.get("weight"),
                                        outlined["scale"])
        textures |= redrawn.textures(new_hash)
        print(f"{outlined['file']}: glyph texture drawn from {outlined['outline']}")
    for messages in document.get("messages", []):
        path = messages["file"]
        edits = json.loads((table.parent / messages["edits"]).read_text())["edits"]
        data = files[path] if path in files else read(path)
        try:
            if path.endswith(".qm"):
                files[path], changed = _qm_messages(data, messages["language"], edits)
            else:
                language = messages.get("language")
                files[path], changed = _gmsg_messages(data, edits,
                                                      added(language) if added and language else None)
        except ValueError as error:
            raise ValueError(f"{messages['edits']}: {error}") from error
        print(f"{path}: {changed} messages reworded by {messages['edits']}")
    return files, textures
