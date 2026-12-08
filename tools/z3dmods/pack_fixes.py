"""Texture pack images whose art is off the game's layout of the texture, moved back onto it.

A pack image replaces a game texture by name, and the game samples it at the game's own
coordinates: art the pack drew elsewhere shows on the wrong faces. A set's texture entry names a
table (`fixes`, under `sets/pack-fixes/`) of such images, each by its path in the pack (`file`),
with knots in the game's texels, `[pack, game]`: the pack's column (`columns`) or row (a `band`'s
`rows`) at the first lies at the second. Between knots the pack's art is stretched straight. A band
moves the rows of the game's columns `from` to `to` (default: the right edge); a later band lies
over the earlier ones there, blended into them across its `feather` texels at each side. The
columns are moved before the rows. The game texture's size is the file name's
(`tex1_<w>x<h>_...`). Each image is rebuilt from the pack's own file on every install, keeping its
alpha; the install leaves the pack's copy out (Azahar keeps one texture per hash)."""

from __future__ import annotations

import io
import re
import tomllib
from bisect import bisect_right
from dataclasses import dataclass
from itertools import pairwise
from pathlib import Path

from PIL import Image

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
    return image.transform(image.size, Image.Transform.MESH, mesh, Image.Resampling.BICUBIC)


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
