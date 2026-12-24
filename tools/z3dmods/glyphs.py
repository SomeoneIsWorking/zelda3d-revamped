"""port-assets' pad glyphs, and our stone stairs' stone (sets/stairs/), as images: each SVG drawn
once, large, by ImageMagick, into the kit (kit.py): the app reads no SVG.
"""

from __future__ import annotations

import shutil
import subprocess
from pathlib import Path

# The side of a drawn glyph, well above the largest a menu texture takes.
SIDE = 1024
FOLDER = "glyphs"
# Our stone stairs' stone (app/setup/models/stone_texture.hpp), in the checkout.
STONE = Path("sets") / "stairs"


def draw(svg: Path, png: Path, side: int = SIDE) -> None:
    """librsvg draws it: rsvg-convert itself where it is installed, else ImageMagick, whose SVG
    reader is librsvg on Fedora. Homebrew's ImageMagick has no librsvg, and its own reader paints
    a gradient fill black (the key cap)."""
    png.parent.mkdir(parents=True, exist_ok=True)
    rsvg = shutil.which("rsvg-convert")
    if rsvg is not None:
        subprocess.run([rsvg, "--width", str(side), "--height", str(side), "--keep-aspect-ratio",
                        "--output", str(png), str(svg)], check=True)
        return
    magick = shutil.which("magick")
    if magick is None:
        raise RuntimeError("rsvg-convert and magick are missing: brew install librsvg (macOS), "
                           "sudo dnf install ImageMagick (Fedora), sudo apt install imagemagick (Debian/Ubuntu)")
    if "RSVG" not in subprocess.run([magick, "-list", "format"], capture_output=True, text=True, check=True).stdout:
        raise RuntimeError("this ImageMagick draws SVG without librsvg, which gets gradients wrong: "
                           "install rsvg-convert (brew install librsvg)")
    subprocess.run([magick, "-background", "none", "-density", "1200", str(svg), "-resize", f"{side}x{side}",
                    # The drawing's date would make every kit another one (set_inputs.py). The format is
                    # named because an AppImage's .DirIcon has no ending to tell it by.
                    "-strip", "-define", "png:exclude-chunks=date,time", f"png:{png}"], check=True)


def _name(svg: Path) -> Path:
    return Path(svg.parent.name) / f"{svg.stem}.png"


def save(glyph_set: Path, folder: Path) -> None:
    """Draws every glyph of `glyph_set` for the kit, under `folder`."""
    for svg in sorted(glyph_set.glob("*.svg")):
        draw(svg, folder / _name(svg))
