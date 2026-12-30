"""The kit: what the app's own setup (app/setup/) takes from this repository, as one folder. Files
keep their paths here, each TOML table written as JSON; `prebuilt/` holds each game's patch as built,
the decomp's names and the glyphs drawn, so the app needs no compiler, decomp or SVG reader."""

from __future__ import annotations

import contextlib
import fcntl
import json
import shutil
import tomllib
from collections.abc import Iterator
from pathlib import Path

from z3dmods import (
    config,
    debug_places,
    games,
    glyphs,
    menu_atlas,
    options,
    patch_build,
    set_inputs,
    symbols,
)
from z3dmods.app_keys import AppKeys
from z3dmods.config import Config
from z3dmods.game_set import GameSet

# The menus' drawn sheet at the pack's size, and the file name each kind of pack finds it by.
MENU_ATLAS = "menu-atlas"
# Where each debug place's scene is in the game's code (debug_places.checks).
DEBUG_CHECKS = "debug-checks.json"
# The decomp's names of a game's exact build.
SYMBOLS = "symbols.json"
# The app's `--keys` listing.
KEYS = Path(config.PREBUILT) / "keys.txt"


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


def _menu_atlas(game: str, folder: Path) -> None:
    """Nothing for a game whose menus are drawn from its own art. `decoded` is the name in a pack that
    hashes a texture's pixels, `bytes` in one that hashes its bytes."""
    names = {}
    for kind, new_hash in (("decoded", False), ("bytes", True)):
        images = menu_atlas.pack_images(game, new_hash)
        # The same sheet as it is in a variant of the pack's: menu-atlas-<variant>.png.
        for suffix, made in (("", images.images), *((f"-{name}", made) for name, made in images.variants.items())):
            for name, png in made.items():
                names[kind] = name
                (folder / f"{MENU_ATLAS}{suffix}.png").write_bytes(png)
    if names:
        (folder / f"{MENU_ATLAS}.json").write_text(json.dumps(names, indent=1) + "\n")


def folder(cfg: Config) -> Path:
    """Where `z3dmods kit` makes the kit."""
    return cfg.repo / "build" / "kit"


def current(cfg: Config) -> Path:
    """The kit as it was last written, written now when it never was, or not to its end: the manifests come last."""
    made = folder(cfg)
    whole = all((made / config.PREBUILT / name / options.MANIFEST).exists() for name in games.TITLES)
    return made if whole else write(cfg, made)


@contextlib.contextmanager
def held(cfg: Config) -> Iterator[None]:
    """The checkout's kit for this process alone: an install that starts meanwhile waits, as it would write the kit
    anew under this one."""
    lock = folder(cfg).with_suffix(".lock")
    lock.parent.mkdir(parents=True, exist_ok=True)
    with lock.open("w") as file:
        fcntl.flock(file, fcntl.LOCK_EX)
        yield


def write(cfg: Config, out: Path, keys: str | None = None) -> Path:
    """Writes the kit into `out`, which it replaces. `keys` is the `--keys` listing of the app the kit
    goes with, this checkout's without it."""
    if out.exists():
        shutil.rmtree(out)
    for source in sorted(p for p in (cfg.repo / "sets").rglob("*") if p.is_file()):
        _table(source, out / source.relative_to(cfg.repo))
    for svgs in (*cfg.glyph_sets(), cfg.repo / glyphs.STONE):
        glyphs.save(svgs, out / config.PREBUILT / glyphs.FOLDER)
    # The keys as the app binds them, which the prompts' key caps are drawn for: a set made before
    # they changed is made again.
    (out / KEYS).write_text(AppKeys(cfg).listing if keys is None else keys)
    font = cfg.key_font()
    _table(font, out / "assets" / font.relative_to(cfg.port_assets))
    patches = {}
    for name in games.TITLES:
        for source in sorted((cfg.repo / "patch" / name).glob("*.toml")):
            _table(source, out / source.relative_to(cfg.repo))
        built = out / config.PREBUILT / name
        payload = GameSet.named(cfg.repo, name).payload
        patches[name] = patch_build.build(cfg.repo, name, payload, cfg.repo / "build" / "patch" / name)
        patch_build.save(patches[name], built)
        decomp = symbols.load(cfg.repo, name)
        names = {"functions": decomp.functions, "globals": decomp.globals, "offsets": decomp.offsets,
                 "sizes": decomp.sizes, "defines": _values(decomp)}
        (built / SYMBOLS).write_text(json.dumps(names, indent=1) + "\n")
        _menu_atlas(name, built)
        (built / DEBUG_CHECKS).write_text(json.dumps(debug_places.checks(cfg.repo, name), indent=1) + "\n")
    digests = {name: set_inputs.digest(cfg.repo, out, name, tuple(games.TITLES.keys() - {name})) for name in games.TITLES}
    for name, patch in patches.items():
        # A set always has every layer its options name (the setup writes each stairs layer's folder).
        layers = {layer.folder for option in options.load(cfg.repo, name) for layer in option.layers}
        (out / config.PREBUILT / name / options.MANIFEST).write_text(options.manifest(
            cfg.repo, name, patch.payload_start, layers, patch.link, digests[name], debug_places.listed(cfg.repo, name)))
    return out
