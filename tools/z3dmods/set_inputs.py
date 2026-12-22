"""What of ours a game's set is made from, as one digest: the kit's files (kit.py) and the setup that
reads them (app/setup/). The kit writes it into the set's options manifest, which the setup puts in
the set; the app sets a game up again when its kit's is another.
"""

from __future__ import annotations

import hashlib
from pathlib import Path

from z3dmods import config

# The manifest's key for the digest (app/src/set_install.cpp kInputs).
KEY = "inputs"


def digest(repo: Path, kit: Path, game: str, others: tuple[str, ...]) -> str:
    """`kit` is whole but for the manifests; what belongs to `others`, the other games, is left out."""
    apart = {folder / name for folder in (Path("patch"), Path(config.PREBUILT)) for name in others}
    lines = []
    for root in (kit, repo / "app" / "setup"):
        for path in sorted(p for p in root.rglob("*") if p.is_file()):
            name = path.relative_to(root)
            if root != kit or not apart.intersection(name.parents):
                lines.append(f"{hashlib.sha256(path.read_bytes()).hexdigest()}  {name.as_posix()}\n")
    return hashlib.sha256("".join(lines).encode()).hexdigest()
