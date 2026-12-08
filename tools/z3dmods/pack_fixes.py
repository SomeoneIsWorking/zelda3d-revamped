"""Texture pack images whose art is off the game's layout of the texture, moved back onto it.

A pack image replaces a game texture by name, and the game samples it at the game's own
coordinates: art the pack drew elsewhere shows on the wrong faces. A set's texture entry names a
table (`fixes`, under `sets/pack-fixes/`) of such images, each by its path in the pack (`file`),
with knots in the game's texels, `[pack, game]`: the pack's column (`columns`) or row (a `band`'s
`rows`) at the first lies at the second. Between knots the pack's art is stretched straight. A band
moves the rows of the game's columns `from` to `to` (default: the right edge); a later band lies
over the earlier ones there, blended into them across its `feather` texels at each side. The
columns are moved before the rows. A `copy` then paints a box of the moved image (`from`, `[left,
top, right, bottom]` in the game's texels, read before any copy) over another (`to`), turned a
quarter clockwise `turn` times first, recoloured to `tone` (`[r, g, b]`, its mean) and sharpened by
`sharpen` percent over a texel if given, and laid over it at `blend` (default 1): for faces whose
art the pack drew as something else. The game texture's size is the file name's
(`tex1_<w>x<h>_...`). Each image is rebuilt from the pack's own file on every install, keeping its
alpha; colour and alpha are resampled apart, since the pack's alpha is low (under 10 on the chest's
wood) and premultiplied colour would keep a tenth of its levels. The install leaves the pack's copy
out (Azahar keeps one texture per hash)."""

from __future__ import annotations

import io
import re
import tomllib
from bisect import bisect_right
from dataclasses import dataclass
from itertools import pairwise
from pathlib import Path

from PIL import Image, ImageFilter, ImageStat

_SIZE = re.compile(r"tex1_(\d+)x(\d+)_")


def _pack_at(knots: list[list[float]], game: float) -> float:
    """The pack's coordinate the knots put at the game's `game`."""
    games = [knot[1] for knot in knots]
    index = min(max(bisect_right(games, game) - 1, 0), len(knots) - 2)
    (pack0, game0), (pack1, game1) = knots[index], knots[index + 1]
    return pack0 + (game - game0) * (pack1 - pack0) / (game1 - game0)


@dataclass(frozen=True)
class _Band:
    start: float
    end: float
    feather: float
    rows: list[list[float]]

    def weight(self, column: float) -> float:
        if not self.start <= column <= self.end:
            return 0.0
        if self.feather == 0:
            return 1.0
        return min(1.0, (column - self.start) / self.feather, (self.end - column) / self.feather)


def _row_at(bands: list[_Band], column: float, row: float) -> float:
    """The pack's row (after the columns moved) the bands put at the game's `row` in `column`."""
    source = row
    for band in bands:
        weight = band.weight(column)
        source += weight * (_pack_at(band.rows, row) - source)
    return source


def _fixed(image: Image.Image, entry: dict, width: int, height: int) -> Image.Image:
    scale = image.width / width
    columns = entry.get("columns", [[0, 0], [width, width]])
    bands = [_Band(band["from"], band.get("to", width), band.get("feather", 0), band["rows"])
             for band in entry.get("band", [])]
    xs = {0.0, float(width)} | {float(knot[1]) for knot in columns}
    for band in bands:
        xs |= {band.start, band.start + band.feather, band.end - band.feather, band.end}
    ys = {0.0, float(height)} | {float(knot[1]) for band in bands for knot in band.rows}
    xs, ys = sorted(x for x in xs if 0 <= x <= width), sorted(y for y in ys if 0 <= y <= height)
    # Each cell's corners are taken just inside it, so a band's hard edge belongs to one side.
    inside = 1e-6
    mesh = []
    for left, right in pairwise(xs):
        box_left, box_right = round(left * scale), round(right * scale)
        if box_left == box_right:
            continue
        near, far = left + inside, right - inside
        for top, bottom in pairwise(ys):
            box_top, box_bottom = round(top * scale), round(bottom * scale)
            if box_top == box_bottom:
                continue
            corners = [(near, top), (near, bottom), (far, bottom), (far, top)]
            quad = []
            for column, row in corners:
                quad += [_pack_at(columns, column) * scale, _row_at(bands, column, row) * scale]
            mesh.append(((box_left, box_top, box_right, box_bottom), tuple(quad)))
    moved = _apart(image, lambda part: part.transform(part.size, Image.Transform.MESH, mesh,
                                                       Image.Resampling.BICUBIC))
    unpainted = moved.copy()
    for copy in entry.get("copy", []):
        source = [round(value * scale) for value in copy["from"]]
        target = [round(value * scale) for value in copy["to"]]
        size = (target[2] - target[0], target[3] - target[1])
        turns = copy.get("turn", 0) % 4
        piece = unpainted.crop(source)
        if turns:
            piece = piece.transpose((None, Image.Transpose.ROTATE_270, Image.Transpose.ROTATE_180,
                                     Image.Transpose.ROTATE_90)[turns])
        piece = _apart(piece, lambda part, size=size: part.resize(size, Image.Resampling.LANCZOS))
        if "tone" in copy:
            piece = _toned(piece, copy["tone"])
        if "sharpen" in copy:
            sharpen = ImageFilter.UnsharpMask(round(scale), copy["sharpen"], 0)
            piece = Image.merge("RGBA", (*piece.convert("RGB").filter(sharpen).split(),
                                         piece.getchannel("A")))
        if "blend" in copy:
            piece = Image.blend(moved.crop(target), piece, copy["blend"])
        moved.paste(piece, target[:2])
    return moved


def _toned(image: Image.Image, tone: list[float]) -> Image.Image:
    """An RGBA image recoloured to `tone` at its mean, each texel as light against it as before."""
    light = image.convert("L")
    mean = ImageStat.Stat(light).mean[0] or 1.0
    channels = [light.point(lambda value, scale=target / mean: value * scale) for target in tone]
    return Image.merge("RGBA", (*channels, image.getchannel("A")))


def _apart(image: Image.Image, change) -> Image.Image:
    """`change` done to an RGBA image's colour and alpha each on its own, not premultiplied."""
    colour = change(image.convert("RGB"))
    return Image.merge("RGBA", (*colour.split(), change(image.getchannel("A"))))


def build(texture_root: Path, table: Path) -> dict[str, bytes]:
    """File name -> PNG: each image of `table`, rebuilt from the pack under `texture_root`."""
    out = {}
    for entry in tomllib.loads(table.read_text())["image"]:
        path = texture_root / entry["file"]
        size = _SIZE.search(path.name)
        if size is None:
            raise RuntimeError(f"{entry['file']}: the name has no texture size")
        with Image.open(path) as image:
            fixed = _fixed(image.convert("RGBA"), entry, int(size.group(1)), int(size.group(2)))
        buffer = io.BytesIO()
        fixed.save(buffer, "PNG")
        out[path.name] = buffer.getvalue()
    return out
