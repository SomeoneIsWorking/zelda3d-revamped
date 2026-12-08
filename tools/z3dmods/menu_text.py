"""Our own messages for the menus the patch draws: patch/<game>/menu_text.toml's `[[message]]`s,
each a name and its text in every language as gmsg.py markup ({25:x} draws a prompt icon). They are
numbered from the table's `first` (FIRST without one) in its order and added to each message file at install (text.py); the
patch gets a generated `menu_text.hpp` with each one's number (kMenuText<Name>). A `[[split]]` cuts
each of a range of the game's messages into its first line and the rest (text.Split), named
kMenuText<Name>Name and kMenuText<Name>Description, the first of each range. A `[[list]]` is
messages numbered from its `first` (kMenuText<Name>), each in every language, the second page of
a game message (`page_of`, text.PageOf) or a game message without its colours (`plain_of`). A `[[notes]]` is each ocarina song list entry's notes as
the game's prompt icons, read from the game's song table in its code (kMenuText<Name> + entry;
`rows` names the table's rows where the game has no song list of them),
and each note's icon alone (kMenuText<Name>Pitch + note). A `[[titles]]` is each Bombers' Notebook
event's title (kMenuText<Name> + event) without its counter (text.TitleOf), the events read from the
game's `file` (schedule.scd, decomp docs/ui.md "The notebook's data")."""

from __future__ import annotations

import struct
import tomllib
from collections.abc import Callable
from pathlib import Path

from z3dmods import symbols, text

# Past the game's last message (0x6132 in MM3D's US files), which keeps the files' numbers rising;
# a table's `first` sets its own (OoT3D's go to 0x8125).
FIRST = 0x7000
LANGUAGES = ("en", "fr", "es")


def _table(repo: Path, game: str) -> dict:
    path = repo / "patch" / game / "menu_text.toml"
    return tomllib.loads(path.read_text()) if path.exists() else {}


def load(repo: Path, game: str) -> list[dict]:
    """The table's messages in order; none for a game without one."""
    path = repo / "patch" / game / "menu_text.toml"
    messages = _table(repo, game).get("message", [])
    for message in messages:
        missing = [key for key in ("name", *LANGUAGES) if key not in message]
        if missing:
            raise ValueError(f"{path}: {message.get('name', '?')} wants {', '.join(missing)}")
    return messages


def first(repo: Path, game: str) -> int:
    """The number of the table's first `[[message]]`."""
    return _table(repo, game).get("first", FIRST)


def like(repo: Path, game: str) -> int:
    """The game's message whose entry bytes after its number ours copy (`like` in the table)."""
    return _table(repo, game)["like"]


def splits(repo: Path, game: str) -> tuple[text.Split, ...]:
    """The table's splits."""
    return tuple(text.Split(entry["source"], entry["count"], entry["name_first"], entry["description_first"])
                 for entry in _table(repo, game).get("split", []))


def _list_entry(name: str, entry: dict, language: str) -> str | text.PageOf | text.PlainOf:
    if "page_of" in entry:
        return text.PageOf(entry["page_of"])
    if "plain_of" in entry:
        return text.PlainOf(entry["plain_of"])
    if language not in entry:
        raise ValueError(f"{name}: an entry wants page_of, plain_of or {', '.join(LANGUAGES)}")
    return entry[language]


def _notes(repo: Path, game: str, entry: dict, code: bytes) -> list[tuple[int, str]]:
    """Each song list entry's notes: its row of gOcarinaSongButtons, a count then the notes, each
    drawn as `icons[note]`."""
    decomp = symbols.load(repo, game)
    size = decomp.define("OCARINA_SONG_BUTTONS_SIZE")
    songs = symbols.global_(decomp, "gOcarinaSongButtons") - symbols.CODE_BASE
    if "rows" in entry:
        rows = entry["rows"]
    else:
        base = decomp.define("OCARINA_LIST_SONG_BASE")
        listed = symbols.global_(decomp, "gOcarinaListSongs") - symbols.CODE_BASE
        rows = [code[listed + index] - base for index in range(decomp.define("OCARINA_LIST_SONGS"))]
    out = []
    for index, song in enumerate(rows):
        row = songs + song * size
        notes = code[row + 1: row + 1 + code[row]]
        out.append((entry["first"] + index, "".join(_icon(entry, note) for note in notes)))
    return out + [(entry["pitch_first"] + note, _icon(entry, note)) for note in range(len(entry["icons"]))]


def _icon(entry: dict, note: int) -> str:
    """A note's prompt icon in the message markup: GMSG's {25:x}, or `code`'s two hex digits (QM)."""
    if "code" in entry:
        return f"{{{entry['code']:02X}:{entry['icons'][note]:02x}}}"
    return f"{{25:{entry['icons'][note]:X}}}"


# schedule.scd's header: the event count's byte, then where the events start.
SCD_EVENT_COUNT = 4
SCD_EVENTS = 8


def _titles(repo: Path, game: str, entry: dict, read: Callable[[str], bytes]) -> list[tuple[int, text.TitleOf]]:
    decomp = symbols.load(repo, game)
    size = symbols.size(decomp, "ScheduleEvent")
    title = symbols.offset(decomp, "ScheduleEvent.title")
    data = read(entry["file"])
    return [(entry["first"] + index,
             text.TitleOf(struct.unpack_from("<I", data, SCD_EVENTS + index * size + title)[0]))
            for index in range(data[SCD_EVENT_COUNT])]


def added(repo: Path, game: str, language: str, code: bytes,
          read: Callable[[str], bytes]) -> list[tuple[int, str | text.PageOf | text.PlainOf | text.TitleOf]]:
    """(number, markup or a game message's page) of each message in `language`; `read` gives a
    file of the game's."""
    table = _table(repo, game)
    out: list[tuple[int, str | text.PageOf | text.PlainOf | text.TitleOf]] = [(first(repo, game) + index, message[language])
                                                for index, message in enumerate(load(repo, game))]
    for entry in table.get("list", []):
        out += [(entry["first"] + index, _list_entry(entry["name"], item, language))
                for index, item in enumerate(entry["entries"])]
    for entry in table.get("notes", []):
        out += _notes(repo, game, entry, code)
    for entry in table.get("titles", []):
        out += _titles(repo, game, entry, read)
    return out


def generate(repo: Path, game: str, out: Path) -> Path | None:
    """`menu_text.hpp`; None for a game without a table."""
    messages = load(repo, game)
    if not messages:
        return None
    lines = [f"// Generated by tools/z3dmods/menu_text.py from patch/{game}/menu_text.toml; do not edit.",
             "#pragma once", "", "#include <stdint.h>", "", f"namespace z3dmods::{game} {{", ""]
    lines += [f"inline constexpr int32_t kMenuText{message['name']} = 0x{first(repo, game) + index:04X};"
              for index, message in enumerate(messages)]
    for entry in [*_table(repo, game).get("list", []), *_table(repo, game).get("notes", []),
                  *_table(repo, game).get("titles", [])]:
        lines.append(f"inline constexpr int32_t kMenuText{entry['name']} = 0x{entry['first']:04X};")
        if "pitch_first" in entry:
            lines.append(f"inline constexpr int32_t kMenuText{entry['name']}Pitch = 0x{entry['pitch_first']:04X};")
    for entry in _table(repo, game).get("split", []):
        lines += [f"inline constexpr int32_t kMenuText{entry['name']}Name = 0x{entry['name_first']:04X};",
                  f"inline constexpr int32_t kMenuText{entry['name']}Description = 0x{entry['description_first']:04X};"]
    lines += ["", f"}} // namespace z3dmods::{game}", ""]
    out.mkdir(parents=True, exist_ok=True)
    header = out / "menu_text.hpp"
    header.write_text("\n".join(lines))
    return header
