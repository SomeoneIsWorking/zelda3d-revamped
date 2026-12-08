"""The rooms an install makes (floors mapped, grounds faded, grass, lawns, stepped stairs and the
stone's pack images), kept in the app's data folder between installs by a digest of what they are
made from: the set (which pins the base mod and the texture pack by hash, and the dump by its code),
the stairs' layers, the decomp's tables and these tools. One entry is kept for each game.
"""

from __future__ import annotations

import hashlib
import json
import pickle
from dataclasses import asdict, dataclass, field
from pathlib import Path

FOLDER = Path("cache") / "rooms"


@dataclass
class Rooms:
    # Rooms whose ground changed, by romfs path.
    grounds: dict[str, bytes]
    # Each stairs layer's folder, its stepped rooms by romfs path.
    layers: dict[str, dict[str, bytes]]
    # The stone steps' images and the vine cards' cleared textures for the texture pack, by file name.
    stone_images: dict[str, bytes]
    # The pack's variants' images (variants/<name>/), by variant, then by file name.
    variant_images: dict[str, dict[str, bytes]] = field(default_factory=dict)


def digest(repo: Path, game: object, layers: tuple, decomp: object | None) -> str:
    """`game` is the GameSet, `layers` its stairs layers, `decomp` the tables the rules read."""
    tools = Path(__file__).parent
    # The pack's fixes: the vine walls' relief is inflated from a fixed image (vine_walls).
    files = sorted([*tools.rglob("*.py"), *(repo / "sets").glob("*.json"), *(repo / "sets" / "stairs").rglob("*"),
                    *(repo / "sets" / "pack-fixes").glob("*.toml")])
    lines = [f"{hashlib.sha256(path.read_bytes()).hexdigest()}  {path.name}" for path in files if path.is_file()]
    lines += [repr(game), repr(layers),
              json.dumps(asdict(decomp), sort_keys=True) if decomp is not None else ""]
    return hashlib.sha256("\n".join(lines).encode()).hexdigest()


def _path(app_data: Path, title_id: str, key: str) -> Path:
    return app_data / FOLDER / f"{title_id}-{key[:16]}.pickle"


def load(app_data: Path, title_id: str, key: str) -> Rooms | None:
    path = _path(app_data, title_id, key)
    if not path.exists():
        return None
    with path.open("rb") as stored:
        return pickle.load(stored)


def save(app_data: Path, title_id: str, key: str, rooms: Rooms) -> None:
    """Stores `rooms` as the game's one entry."""
    path = _path(app_data, title_id, key)
    path.parent.mkdir(parents=True, exist_ok=True)
    for old in path.parent.glob(f"{title_id}-*.pickle"):
        old.unlink()
    partial = path.with_suffix(".partial")
    with partial.open("wb") as stored:
        pickle.dump(rooms, stored, protocol=pickle.HIGHEST_PROTOCOL)
    partial.replace(path)
