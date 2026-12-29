"""What the tools read of a game's set."""

from __future__ import annotations

import json
from dataclasses import dataclass
from pathlib import Path


@dataclass(frozen=True)
class GameSet:
    """What the tools read of sets/<name>.json; the setup reads the whole (app/setup/install/game_set.hpp)."""
    name: str
    title_id: str
    # The edition the set is made for, and its whole decrypted dumps: {"size", "crc32"} each.
    dump: str
    dumps: list[dict]
    # The mod its patch is laid out over, for a game with one, and the texture pack, among the player's downloads.
    base: dict | None
    textures: dict | None
    # Standalone Azahar's settings the set needs; the app applies its own.
    azahar_global: dict
    # Where the patch's payload starts: the page after the .bss of the code it lies on.
    payload: int

    @classmethod
    def named(cls, repo: Path, name: str) -> GameSet:
        raw = json.loads((repo / "sets" / f"{name}.json").read_text())
        return cls(name, raw["title_id"], raw["dump"], raw["dumps"], raw.get("base"), raw.get("textures"), raw.get("azahar_global", {}),
                   int(raw["payload"], 16))
