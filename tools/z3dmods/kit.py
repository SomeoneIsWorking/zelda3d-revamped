"""The kit: what the app's own setup (app/setup/) takes from this repository, as one folder. Files
keep their paths here, each TOML table written as JSON; `prebuilt/` holds each game's patch as built,
the decomp's names and the glyphs drawn, so the app needs no compiler, decomp or SVG reader."""

from __future__ import annotations

import json
import shutil
import tomllib
from pathlib import Path

from z3dmods import config, glyphs, hud, patch_build, play, stairs_stone, symbols
from z3dmods.config import Config
from z3dmods.install import GameSet


def _table(source: Path, target: Path) -> None:
    """Copies a table; a TOML one becomes JSON of the same name."""
    target.parent.mkdir(parents=True, exist_ok=True)
    if source.suffix == ".toml":
        table = tomllib.loads(source.read_text())
        target.with_suffix(".json").write_text(json.dumps(table, ensure_ascii=False, indent=1) + "\n")
    else:
        shutil.copyfile(source, target)


def _values(decomp: symbols.Decomp) -> dict[str, int]:
    """The decomp's defines that are whole numbers, evaluated."""
    values = {}
    for name in decomp.defines:
        try:
            values[name] = decomp.define(name)
        except (ValueError, SyntaxError, KeyError):
            # Text, a float or a macro: no table the setup reads names one.
            continue
    return values


def write(cfg: Config, out: Path) -> Path:
    """Writes the kit into `out`, which it replaces."""
    if out.exists():
        shutil.rmtree(out)
    for source in sorted(p for p in (cfg.repo / "sets").rglob("*") if p.is_file()):
        _table(source, out / source.relative_to(cfg.repo))
    for name in play.TITLES:
        game = GameSet.named(cfg.repo, name)
        for source in sorted((cfg.repo / "patch" / name).glob("*.toml")):
            _table(source, out / source.relative_to(cfg.repo))
        built = out / config.PREBUILT / name
        patch_build.save(patch_build.build(cfg.repo, name, game.payload, cfg.repo / "build" / "patch" / name), built)
        decomp = symbols.load(cfg.repo, name)
        names = {"functions": decomp.functions, "globals": decomp.globals, "offsets": decomp.offsets,
                 "sizes": decomp.sizes, "defines": _values(decomp)}
        (built / symbols.PACKAGED).write_text(json.dumps(names, indent=1) + "\n")
    for svgs in (cfg.glyph_set(), cfg.glyph_set().parent / hud.KEY_SET, cfg.hud_set(), stairs_stone.STONE_SVG.parent):
        glyphs.save(svgs, out / config.PREBUILT / glyphs.FOLDER)
    font = cfg.key_font()
    _table(font, out / "assets" / font.relative_to(cfg.port_assets))
    return out
