"""A chain drawn as two crossed cards of painted links, made of links of its own.

The game's drawbridge chain (`hanebashi01_cha`) is an iron eye and two flat strips, 45 degrees to
either side, whose texture repeats one painted link along them, the second strip's half a link on.
Each painted link becomes one of iron in its place, every other one a quarter turn on, the first
across the eye it hangs from. The model's materials, texture and shapes stay, so the game (and a
texture pack) draws and moves it as before; each strip's links are its shape's new triangles."""

from __future__ import annotations

import math
from dataclasses import dataclass

import numpy as np

from z3dmods import cmb, zar

# The strips' art is the texture's right half, the eye's the left.
CARD_U = 0.5
# A link in the painted one's pitch: its length and width over all, and its iron's thickness. Taut,
# a link's inner length is the pitch between two.
LENGTH = 1.59
WIDTH = 1.0
THICK = 0.295
# The game's eye: its ring's radius and its iron's.
EYE = 8.5
EYE_THICK = 3.4
# Points around the iron, and along a quarter of a link: its half side, then the turn.
AROUND = 8
TURN = 3
EYE_ALONG = 24
# The texture's plain iron, on the painted link's left bar: walked there and back, so nothing wraps.
IRON_U = (0.535, 0.665)
IRON_V = (0.3, 0.7)
# The iron facing a link's own hole, against its outside, in the vertex colour.
INSIDE = 0.55
# The eye's vertex colour outside: about the mean of the game's own.
EYE_LIGHT = 0.5


@dataclass(frozen=True)
class Strip:
    """A shape's piece of a card: from `low` to `high` in the texture's repeats, its middle line there
    and its colour."""
    shape: int
    low: float
    high: float
    start: np.ndarray
    end: np.ndarray
    colour: float

    def at(self, v: float) -> np.ndarray:
        return self.start + (self.end - self.start) * ((v - self.low) / (self.high - self.low))


@dataclass
class Mesh:
    positions: list
    normals: list
    colours: list
    uvs: list
    indices: list[int]


def _strips(model: cmb.Cmb) -> tuple[list[list[Strip]], dict[int, list[int]]]:
    """The two cards, each its strips along the chain, the card nearest the eye first; and each
    shape's triangles that are not a card's."""
    cards: dict[tuple[int, ...], list[Strip]] = {}
    rest: dict[int, list[int]] = {}
    for mesh in model.meshes:
        shape = model.shapes[mesh.shape]
        positions, normals = (model.vertices(shape, name) for name in ("position", "normal"))
        uvs, colours = (model.vertices(shape, name) for name in ("tex0", "color"))
        indices = model.indices(shape)
        faces: dict[tuple[int, ...], set[int]] = {}
        rest[mesh.shape] = []
        for at in range(0, len(indices), 3):
            corners = indices[at:at + 3]
            if min(uvs[i][0] for i in corners) < CARD_U:
                rest[mesh.shape] += corners
                continue
            key = tuple(round(n * 4) for n in normals[corners[0]])
            faces.setdefault(key, set()).update(corners)
        for key, corners in faces.items():
            low, high = (pick(uvs[i][1] for i in corners) for pick in (min, max))
            ends = [np.mean([positions[i] for i in corners if abs(uvs[i][1] - v) < 0.01], axis=0) for v in (low, high)]
            cards.setdefault(key, []).append(Strip(mesh.shape, low, high, *ends,
                                                   float(np.mean([colours[i][:3] for i in corners]))))
    if len(cards) != 2:
        raise ValueError(f"{model.name}: {len(cards)} cards of links, not 2")
    ordered = sorted(cards.values(), key=lambda card: min(float(np.linalg.norm(s.start)) for s in card))
    return [sorted(card, key=lambda s: s.low) for card in ordered], rest


def _folded(share: float) -> float:
    """0 to 1 and back, once in each whole."""
    share %= 1.0
    return 2.0 * share if share <= 0.5 else 2.0 - 2.0 * share


def _iron(mesh: Mesh, path: list[tuple[np.ndarray, np.ndarray]], across: np.ndarray, radius: float,
          repeats: int, light) -> None:
    """Round iron along a closed path of (point, direction out of the loop) in the plane `across` is
    normal to, its texture walked `repeats` times there and back along it."""
    first, along = len(mesh.positions), len(path)
    for step, (point, out) in enumerate(path):
        for turn in range(AROUND):
            angle = 2.0 * math.pi * turn / AROUND
            normal = out * math.cos(angle) + across * math.sin(angle)
            place = point + normal * radius
            shade = light(place) * (INSIDE + (1.0 - INSIDE) * (0.5 + 0.5 * math.cos(angle)))
            mesh.positions.append(tuple(float(x) for x in place))
            mesh.normals.append(tuple(float(x) for x in normal))
            mesh.colours.append((shade, shade, shade, 1.0))
            mesh.uvs.append((IRON_U[0] + (IRON_U[1] - IRON_U[0]) * _folded(turn / AROUND),
                             IRON_V[0] + (IRON_V[1] - IRON_V[0]) * _folded(repeats * step / along)))
    # Outward faces run the same way round whichever way the path does.
    ahead = path[1][0] - path[0][0]
    flips = float(np.dot(np.cross(path[0][1], across), ahead)) > 0.0
    for step in range(along):
        for turn in range(AROUND):
            a, b = first + step * AROUND + turn, first + (step + 1) % along * AROUND + turn
            c, d = first + step * AROUND + (turn + 1) % AROUND, first + (step + 1) % along * AROUND + (turn + 1) % AROUND
            quad = (a, c, b, b, c, d) if flips else (a, b, c, b, d, c)
            mesh.indices.extend(quad)


def _link(centre: np.ndarray, ahead: np.ndarray, side: np.ndarray, pitch: float) -> list[tuple[np.ndarray, np.ndarray]]:
    """A link's middle line: two sides joined by half circles, from the middle of a side. Its quarters
    are alike, so its texture folds at the middles."""
    turn = (WIDTH - THICK) * pitch / 2.0
    half = (LENGTH - THICK) * pitch / 2.0 - turn
    path = []
    for end, begin in ((1.0, 0.0), (-1.0, math.pi)):
        path.append((centre + side * turn * end, side * end))
        for step in range(2 * TURN + 1):
            angle = begin + math.pi * step / (2 * TURN)
            out = side * math.cos(angle) + ahead * math.sin(angle)
            path.append((centre + ahead * half * end + out * turn, out))
    return path


def _shapes(model: cmb.Cmb) -> dict[int, Mesh]:
    cards, rest = _strips(model)
    made = {shape: Mesh([], [], [], [], []) for shape in rest}
    whole = cards[0][-1].at(cards[0][-1].high) - cards[0][0].start
    pitch = float(np.linalg.norm(whole)) / (cards[0][-1].high - cards[0][0].low) / 2.0
    ahead = whole / np.linalg.norm(whole)
    # The eye stands in the plane its card hangs along: the first link goes across it.
    across = np.array([1.0, 0.0, 0.0]) - ahead * ahead[0]
    across /= np.linalg.norm(across)
    upright = np.cross(ahead, across)
    # Both cards' middle lines are the chain's, so a colour is found by how far along a point is.
    base = cards[0][0].start
    stops = [(float(np.dot((s.start + s.end) / 2.0 - base, ahead)), s.colour) for s in cards[0]]

    def light(place: np.ndarray) -> float:
        return float(np.interp(np.dot(place - base, ahead), *zip(*stops, strict=True)))

    for card, side in zip(cards, (across, upright), strict=True):
        normal = np.cross(ahead, side)
        for strip in card:
            v = math.ceil(strip.low - 0.5) + 0.5
            while v < strip.high:
                _iron(made[strip.shape], _link(strip.at(v), ahead, side, pitch), normal, THICK * pitch / 2.0, 2, light)
                v += 1.0
    eyes = [shape for shape, triangles in rest.items() if triangles]
    if len(eyes) != 1:
        raise ValueError(f"{model.name}: {len(eyes)} shapes with an eye, not 1")
    up, out = np.array([0.0, 1.0, 0.0]), np.array([0.0, 0.0, 1.0])
    circle = [2.0 * math.pi * step / EYE_ALONG for step in range(EYE_ALONG)]
    ring = [(up * math.cos(a) + out * math.sin(a)) for a in circle]
    _iron(made[eyes[0]], [(point * EYE, point) for point in ring], np.array([1.0, 0.0, 0.0]), EYE_THICK, 2,
          lambda _place: EYE_LIGHT)
    return made


def linked(data: bytes) -> bytes:
    """The chain's model with its cards and eye as links and a ring."""
    for shape, mesh in _shapes(cmb.Cmb.parse(data)).items():
        data = cmb.Cmb.parse(data).with_shape(shape, {"position": mesh.positions, "normal": mesh.normals,
                                                       "color": mesh.colours, "tex0": mesh.uvs}, mesh.indices)
    return data


def archive(data: bytes, model: str) -> bytes:
    """An actor's archive with its chain `model` linked."""
    return zar.replaced(data, model, linked(zar.read(data, model)))
