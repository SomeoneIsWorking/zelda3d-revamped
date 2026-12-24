"""How far a part of the picture moved from one frame to the next, to a fraction of a pixel."""

from __future__ import annotations

from collections.abc import Sequence
from pathlib import Path

import numpy as np
from PIL import Image

# The correlation's low pass, in cycles a pixel: the frames' noise and edges are above it.
LOW_PASS = 0.12

# A part of the picture: left, top, right, bottom, each a fraction of its size.
Part = tuple[float, float, float, float]


def _load(frame: Path, part: Part) -> np.ndarray:
    with Image.open(frame) as image:
        size = image.size * 2
        return np.asarray(image.convert("L").crop(tuple(round(at * of) for at, of in zip(part, size, strict=True))),
                          dtype=float)


def _peak(before: float, at: float, after: float) -> float:
    """Where a peak lies between its neighbours, by a parabola through their logarithms."""
    a, b, c = np.log(np.maximum((before, at, after), 1e-12))
    bend = a - 2 * b + c
    return float((a - c) / (2 * bend)) if bend else 0.0


def _shift(a: np.ndarray, b: np.ndarray) -> tuple[float, float]:
    """The turn that takes `b` to `a`: right and down, by phase correlation under a window."""
    height, width = a.shape
    window = np.outer(np.hanning(height), np.hanning(width))
    cross = np.fft.fft2((a - a.mean()) * window) * np.conj(np.fft.fft2((b - b.mean()) * window))
    size = np.abs(cross)
    cross /= size + 1e-3 * size.mean() + 1e-9
    down, across = np.fft.fftfreq(height)[:, None], np.fft.fftfreq(width)[None]
    peak = np.fft.ifft2(cross * np.exp(-(across**2 + down**2) / (2 * LOW_PASS**2))).real
    y, x = (int(i) for i in np.unravel_index(peak.argmax(), peak.shape))
    dx = x + _peak(peak[y, x - 1], peak[y, x], peak[y, (x + 1) % width])
    dy = y + _peak(peak[y - 1, x], peak[y, x], peak[(y + 1) % height, x])
    return (dx + width / 2) % width - width / 2, (dy + height / 2) % height - height / 2


def shifts(frames: Sequence[Path], part: Part) -> list[tuple[float, float]]:
    """How far the view turned right and down between each two frames, in pixels of `part`."""
    pictures = [_load(frame, part) for frame in frames]
    return [_shift(a, b) for a, b in zip(pictures, pictures[1:], strict=False)]


def odd_ones(frames: Sequence[Path], part: Part) -> list[float]:
    """For each frame but the first and last, how much further it is from the nearer of its two
    neighbours than they are from each other in the part, in levels of 255: a turning view's frames
    are about 0, one that shows something the neighbours do not is far above."""
    def small(frame: Path) -> np.ndarray:
        with Image.open(frame) as image:
            size = image.size * 2
            cut = image.convert("RGB").crop(tuple(round(at * of) for at, of in zip(part, size, strict=True)))
            return np.asarray(cut.resize((96, 64), Image.Resampling.BOX), dtype=float)

    def apart(a: np.ndarray, b: np.ndarray) -> float:
        return float(np.abs(a - b).mean())

    pictures = [small(frame) for frame in frames]
    return [min(apart(at, before), apart(at, after)) - apart(before, after)
            for before, at, after in zip(pictures, pictures[1:], pictures[2:])]
