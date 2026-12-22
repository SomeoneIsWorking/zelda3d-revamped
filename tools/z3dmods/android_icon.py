"""The launcher icon's two layers for Android, drawn from app/icon/z3d.svg: its art alone over a clear
ground, and its plate. Some launchers draw both unmasked, so the plate's shape is in the background."""

from __future__ import annotations

import tempfile
import xml.etree.ElementTree as ET
from pathlib import Path

from PIL import Image

from z3dmods import glyphs

SVG = "http://www.w3.org/2000/svg"
# An adaptive icon's layer is 108dp, drawn here at the densest screen's 4 pixels a dp; the launcher
# masks it to the middle 72dp.
LAYER = 108
PIXELS = 4 * LAYER
MASKED = 72
# The plate stands 1/16 of the layer in, its corners rounded by this share of its side.
INSET = LAYER / 16
CORNER = 0.22
DENSITY = "mipmap-xxxhdpi"


def _layer(icon: Path, plate: bool, png: Path) -> None:
    ET.register_namespace("", SVG)
    drawing = ET.parse(icon).getroot()
    side = float(drawing.attrib["viewBox"].split()[2])
    layer = ET.Element(f"{{{SVG}}}svg", {"viewBox": f"0 0 {LAYER} {LAYER}"})
    for child in list(drawing):
        if child.tag == f"{{{SVG}}}defs":
            layer.append(child)
            drawing.remove(child)
    ground = drawing.find(f"{{{SVG}}}rect")
    if ground is None:
        raise RuntimeError(f"{icon} has no plate")
    drawing.remove(ground)
    if plate:
        width = LAYER - 2 * INSET
        ET.SubElement(layer, ground.tag, {"x": str(INSET), "y": str(INSET), "width": str(width), "height": str(width),
                                          "rx": str(width * CORNER), "fill": ground.attrib["fill"]})
    else:
        margin = (LAYER - MASKED) / 2
        art = ET.SubElement(layer, f"{{{SVG}}}g", {"transform": f"translate({margin} {margin}) scale({MASKED / side})"})
        art.extend(list(drawing))
    with tempfile.TemporaryDirectory() as folder:
        svg = Path(folder) / f"{png.stem}.svg"
        ET.ElementTree(layer).write(svg)
        large = Path(folder) / f"{png.stem}.png"
        glyphs.draw(svg, large)
        png.parent.mkdir(parents=True, exist_ok=True)
        Image.open(large).convert("RGBA").resize((PIXELS, PIXELS), Image.Resampling.LANCZOS).save(png)


def save(icon: Path, resources: Path) -> None:
    """Draws both layers of `icon` into the Android resource folder `resources`."""
    _layer(icon, True, resources / DENSITY / "ic_launcher_background.png")
    _layer(icon, False, resources / DENSITY / "ic_launcher_foreground.png")
