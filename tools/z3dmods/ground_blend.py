"""Ground faded across the edge where it meets another floor mesh.

A floor mesh that stops at another (Kokiri Forest's grass at the dirt road, `s04_road_01r`) meets
it in a hard line: the two textures' art differs at the edge, and a texture pack's redraws differ
more. Along every edge a repeating ground texture (`ground_uv.ground`) shares with another floor
mesh, a strip of the ground continues onto the other mesh at the ground's own mapping and fades
out over `WIDTH_TEXELS` of it. The strip is one more mesh of the other floor's model, so it draws
after that floor (a room's meshes draw after an earlier room's), blended, with the ground's
material and texture copied into that model.
"""

from __future__ import annotations

import functools
import math
from collections import defaultdict
from dataclasses import dataclass

import numpy as np

from z3dmods import cmb, ground_uv, zsi

# How far the ground reaches over the other floor, in the ground's texels.
WIDTH_TEXELS = 16
# Rows of the strip across its width; the fade is smooth across them.
ROWS = 4
# Two triangles across an edge continue one surface when their normals are this close; a step,
# a bridge or a kerb is not ground running on.
SAME_SURFACE = math.radians(15)
# Positions closer than this, in world units, are one vertex.
_SAME_POINT = 0.05
# An edge lies on another when it runs this close to it, seen from above and in height: rooms
# built apart meet a little off, and one floor's edge may span several of the other's.
_ON_EDGE = 1.0
_ON_EDGE_HEIGHT = 4.0
# Shorter shared runs than this are corners touching, not an edge.
_SHORTEST_RUN = 1.0
# Grid cell, in world units, for finding edges near each other.
_CELL = 64.0
# Point and triangle pairs `_containing` tests together.
_TESTS_AT_ONCE = 1 << 18
_ARRAYS = {"position", "normal", "color", "tex0"}


class _Unfit(ValueError):
    """The floor's shape cannot carry a strip."""


@dataclass(frozen=True)
class _Floor:
    room: str
    model: int
    mesh: int
    parsed: cmb.Cmb
    positions: list[tuple[float, ...]]
    normals: list[tuple[float, ...]]
    colors: list[tuple[float, ...]]
    coordinates: list[tuple[float, ...]]
    triangles: list[tuple[int, int, int]]
    texture: bytes
    # Ground that repeats and may be continued onto its neighbours.
    ground: bool
    # Only a ground's is known.
    units_per_texel: float | None

    @functools.cached_property
    def area(self) -> float:
        """The floor's area seen from above."""
        total = 0.0
        for corners in self.triangles:
            (x0, _, z0), (x1, _, z1), (x2, _, z2) = (self.positions[i] for i in corners)
            total += abs((x1 - x0) * (z2 - z0) - (x2 - x0) * (z1 - z0)) / 2
        return total

    @functools.cached_property
    def plan(self) -> tuple[np.ndarray, ...]:
        """Every triangle seen from above: its first corner's x and z, the other two corners' x
        and z from it, and the determinant `_containing` divides by."""
        corners = np.array(self.positions)[np.array(self.triangles).reshape(-1, 3)][:, :, (0, 2)]
        x0, z0 = corners[:, 0, 0], corners[:, 0, 1]
        dx1, dz1 = corners[:, 1, 0] - x0, corners[:, 1, 1] - z0
        dx2, dz2 = corners[:, 2, 0] - x0, corners[:, 2, 1] - z0
        return x0, z0, dx1, dz1, dx2, dz2, dx1 * dz2 - dx2 * dz1


def _key(point: tuple[float, ...]) -> tuple[int, ...]:
    return tuple(round(v / _SAME_POINT) for v in point)


def _per_vertex(model: cmb.Cmb, shape: cmb.Shape, name: str, width: int) -> list[tuple[float, ...]]:
    """The attribute by vertex: its array, or its constant at every vertex."""
    values = model.vertices(shape, name)
    if values is not None:
        return values
    count = len(model.vertices(shape, "position"))
    return [shape.attribute(name).constant[:width]] * count


def _floors(room: str, data: bytes) -> list[_Floor]:
    out = []
    for model in zsi.Room.parse(data).models():
        parsed = cmb.Cmb.parse(data[model:])
        for number, mesh in enumerate(parsed.meshes):
            slot = parsed.materials[mesh.material][0]
            shape = parsed.shapes[mesh.shape]
            if slot < 0 or not {"position", "tex0"} <= set(parsed.arrays(shape)):
                continue
            record = parsed.material_entry(mesh.material)
            if record[cmb.MATERIAL_BLEND]:
                continue
            positions = parsed.vertices(shape, "position")
            triangles = ground_uv.triangles(parsed, shape)
            if not ground_uv.floor(positions, triangles):
                continue
            texture = parsed.textures[slot]
            coordinates = parsed.vertices(shape, "tex0")
            pixels = parsed.texture_data(texture) or texture.name.encode()
            units = ground_uv.units_per_texel(positions, coordinates, triangles, (texture.width, texture.height))
            ground = (units is not None and set(parsed.arrays(shape)) == _ARRAYS
                      and parsed.wrap(mesh.material, 0) == (cmb.GL_REPEAT, cmb.GL_REPEAT)
                      and ground_uv.ground(parsed, texture))
            out.append(_Floor(room, model, number, parsed, positions, _per_vertex(parsed, shape, "normal", 3),
                              _per_vertex(parsed, shape, "color", 4), coordinates, triangles, pixels, ground, units))
    return out


@dataclass(frozen=True)
class _Edge:
    """A run of the ground's border lying on another floor's border."""

    start: tuple[float, ...]
    end: tuple[float, ...]
    colors: tuple[tuple[float, ...], tuple[float, ...]]
    # The ground's triangle at the run: its texture mapping continues over the other floor.
    inside: tuple[int, int, int]
    other: _Floor
    # The other floor's triangle at the run.
    beyond: tuple[int, int, int]


def _open_edges(floor: _Floor) -> list[tuple[int, int, int]]:
    """Each edge only one of the floor's triangles has: (start, end, third)."""
    found: dict[frozenset, list[tuple[int, int, int]]] = defaultdict(list)
    for corners in floor.triangles:
        for a, b, c in ((0, 1, 2), (1, 2, 0), (2, 0, 1)):
            i, j = corners[a], corners[b]
            found[frozenset((_key(floor.positions[i]), _key(floor.positions[j])))].append((i, j, corners[c]))
    return [sides[0] for edge, sides in found.items() if len(sides) == 1 and len(edge) == 2]


def _cells(a: tuple[float, ...], b: tuple[float, ...]):
    for cx in range(math.floor(min(a[0], b[0]) / _CELL), math.floor(max(a[0], b[0]) / _CELL) + 1):
        for cz in range(math.floor(min(a[2], b[2]) / _CELL), math.floor(max(a[2], b[2]) / _CELL) + 1):
            yield cx, cz


def _grid(floor: _Floor, edges: list[tuple[int, int, int]]) -> dict[tuple[int, int], list[tuple[int, int, int]]]:
    """The floor's open edges by the cells they cross."""
    grid: dict[tuple[int, int], list[tuple[int, int, int]]] = defaultdict(list)
    for edge in edges:
        for cell in _cells(floor.positions[edge[0]], floor.positions[edge[1]]):
            grid[cell].append(edge)
    return grid


def _runs(ground: _Floor, edges: list[tuple[int, int, int]], crossed: list[list[tuple[int, int]]], other: _Floor,
          grid: dict[tuple[int, int], list[tuple[int, int, int]]]) -> list[_Edge]:
    """The runs where the ground's open edges, crossing the cells `crossed`, lie on the other
    floor's (`_grid`)."""
    out = []
    for (i, j, third), cells in zip(edges, crossed, strict=True):
        a, b = ground.positions[i], ground.positions[j]
        dx, dz = b[0] - a[0], b[2] - a[2]
        length = math.hypot(dx, dz)
        if length < _SHORTEST_RUN:
            continue
        seen = set()
        for cell in cells:
            for k, l, far in grid.get(cell, ()):
                if (k, l) in seen:
                    continue
                seen.add((k, l))
                ends = []
                for point in (other.positions[k], other.positions[l]):
                    t = ((point[0] - a[0]) * dx + (point[2] - a[2]) * dz) / (length * length)
                    off = abs((point[0] - a[0]) * dz - (point[2] - a[2]) * dx) / length
                    height = abs(a[1] + t * (b[1] - a[1]) - point[1])
                    if off > _ON_EDGE or height > _ON_EDGE_HEIGHT:
                        break
                    ends.append(t)
                else:
                    t0, t1 = max(0.0, min(ends)), min(1.0, max(ends))
                    if (t1 - t0) * length < _SHORTEST_RUN:
                        continue
                    beyond = (k, l, far)
                    if _flat(ground, (i, j, third)) or _flat(other, beyond):
                        continue
                    turn = sum(x * y for x, y in zip(_up(ground, (i, j, third)), _up(other, beyond), strict=True))
                    if turn < math.cos(SAME_SURFACE):
                        continue
                    colors = ground.colors[i], ground.colors[j]
                    out.append(_Edge(*(tuple(p + t * (q - p) for p, q in zip(a, b, strict=True)) for t in (t0, t1)),
                                     tuple(tuple(p + t * (q - p) for p, q in zip(*colors, strict=True))
                                           for t in (t0, t1)),
                                     (i, j, third), other, beyond))
    return out


def _affine(floor: _Floor, corners: tuple[int, int, int], values: list[tuple[float, ...]]):
    """The function of x, z that is `values` at the corners, on their plane."""
    (x0, _, z0), (x1, _, z1), (x2, _, z2) = (floor.positions[i] for i in corners)
    det = (x1 - x0) * (z2 - z0) - (x2 - x0) * (z1 - z0)
    v0, v1, v2 = (values[i] for i in corners)

    def at(x: float, z: float) -> tuple[float, ...]:
        b1 = ((x - x0) * (z2 - z0) - (x2 - x0) * (z - z0)) / det
        b2 = ((x1 - x0) * (z - z0) - (x - x0) * (z1 - z0)) / det
        return tuple(a + b1 * (b - a) + b2 * (c - a) for a, b, c in zip(v0, v1, v2, strict=True))

    return at


def _containing(floor: _Floor, points: list[tuple[float, float]]) -> list[tuple[int, int, int] | None]:
    """The floor's first triangle under each point (x, z)."""
    if not floor.triangles:
        return [None] * len(points)
    x0, z0, dx1, dz1, dx2, dz2, det = floor.plan
    out: list[tuple[int, int, int] | None] = []
    # Some points at a time, their tests against every triangle in memory together.
    at_once = max(1, _TESTS_AT_ONCE // len(det))
    for block in range(0, len(points), at_once):
        # Point, triangle.
        x, z = (np.array(axis)[:, None] for axis in zip(*points[block:block + at_once], strict=True))
        with np.errstate(divide="ignore", invalid="ignore"):
            b1 = ((x - x0) * dz2 - dx2 * (z - z0)) / det
            b2 = (dx1 * (z - z0) - (x - x0) * dz1) / det
            under = ~(np.abs(det) < 1e-9) & (b1 >= -1e-6) & (b2 >= -1e-6) & (b1 + b2 <= 1 + 1e-6)
        out.extend(floor.triangles[i] if found else None
                   for i, found in zip(np.argmax(under, axis=1).tolist(), under.any(axis=1).tolist(), strict=True))
    return out


def _flat(floor: _Floor, corners: tuple[int, int, int]) -> bool:
    """Whether the triangle has no area seen from above."""
    (x0, _, z0), (x1, _, z1), (x2, _, z2) = (floor.positions[i] for i in corners)
    return abs((x1 - x0) * (z2 - z0) - (x2 - x0) * (z1 - z0)) < 1e-6


def _up(floor: _Floor, corners: tuple[int, int, int]) -> tuple[float, float, float]:
    """The triangle's unit normal, turned to face up."""
    a, b, c = (floor.positions[i] for i in corners)
    u = [b[k] - a[k] for k in range(3)]
    v = [c[k] - a[k] for k in range(3)]
    n = (u[1] * v[2] - u[2] * v[1], u[2] * v[0] - u[0] * v[2], u[0] * v[1] - u[1] * v[0])
    length = math.hypot(*n) * (1 if n[1] >= 0 else -1)
    return n[0] / length, n[1] / length, n[2] / length


def _winding(positions: list[tuple[float, ...]], corners: tuple[int, int, int]) -> bool:
    """Which way the triangle turns, seen from above."""
    (x0, _, z0), (x1, _, z1), (x2, _, z2) = (positions[i] for i in corners)
    return (x1 - x0) * (z2 - z0) - (x2 - x0) * (z1 - z0) > 0


def _fade(step: int) -> float:
    s = step / ROWS
    return 1 - s * s * (3 - 2 * s)


def _strip(ground: _Floor, edges: list[_Edge], arrays: set[str]):
    """The vertices (of `arrays`) and triangles of the ground continued over the runs in `edges`."""
    width = WIDTH_TEXELS * ground.units_per_texel

    def corner_key(point: tuple[float, ...]) -> tuple[int, int]:
        return round(point[0] / _ON_EDGE), round(point[2] / _ON_EDGE)

    # Each run's direction into the other floor, and the corners' mean of them.
    directions = []
    corner_sum: dict[tuple, list[float]] = defaultdict(lambda: [0.0, 0.0])
    for edge in edges:
        a, b = edge.start, edge.end
        nx, nz = b[2] - a[2], a[0] - b[0]
        length = math.hypot(nx, nz)
        far = [edge.other.positions[i] for i in edge.beyond]
        cx, cz = sum(p[0] for p in far) / 3, sum(p[2] for p in far) / 3
        sign = 1 if (cx - a[0]) * nx + (cz - a[2]) * nz > 0 else -1
        direction = (sign * nx / length, sign * nz / length)
        directions.append(direction)
        for point in (a, b):
            total = corner_sum[corner_key(point)]
            total[0] += direction[0]
            total[1] += direction[1]

    def corner(point: tuple[float, ...], fallback: tuple[float, float]) -> tuple[float, float]:
        dx, dz = corner_sum[corner_key(point)]
        length = math.hypot(dx, dz)
        if length < 1e-6:
            return fallback
        dx, dz = dx / length, dz / length
        # A mitre keeps the strip's width where the edge turns.
        cosine = max(dx * fallback[0] + dz * fallback[1], 0.5)
        return dx / cosine, dz / cosine

    vertices: dict[str, list[tuple[float, ...]]] = {name: [] for name in _ARRAYS}
    if not {"position", "color", "tex0"} <= arrays:
        raise _Unfit(f"a strip's shape needs position, colour and tex0 arrays, not {sorted(arrays)}")
    indices: list[int] = []
    for edge, direction in zip(edges, directions, strict=True):
        other = edge.other
        start, end = corner(edge.start, direction), corner(edge.end, direction)
        coordinates = _affine(ground, edge.inside, ground.coordinates)
        a, b = edge.start, edge.end
        pieces = max(1, math.ceil(math.dist(a, b) / width))
        first = len(vertices["position"])
        points = []
        for piece in range(pieces + 1):
            t = piece / pieces
            base = tuple(p + t * (q - p) for p, q in zip(a, b, strict=True))
            out = (start[0] + t * (end[0] - start[0]), start[1] + t * (end[1] - start[1]))
            for step in range(ROWS + 1):
                points.append((t, base, step, base[0] + out[0] * width * step / ROWS,
                               base[2] + out[1] * width * step / ROWS))
        for (t, base, step, x, z), under in zip(points, _containing(other, [(x, z) for *_, x, z in points]),
                                                strict=True):
            under = under or edge.beyond
            y = _affine(other, under, other.positions)(x, z)[1] if step else base[1]
            normal = _affine(other, under, other.normals)(x, z)
            if step:
                rgb = _affine(other, under, other.colors)(x, z)[:3]
            else:
                rgb = tuple(p + t * (q - p) for p, q in zip(*edge.colors, strict=True))[:3]
            vertices["position"].append((x, y, z))
            vertices["normal"].append(normal)
            vertices["color"].append((*(min(max(c, 0.0), 1.0) for c in rgb), _fade(step)))
            vertices["tex0"].append(coordinates(x, z))
        # The strip winds as the ground does: the copied material culls the other face.
        turned = (_winding(ground.positions, edge.inside)
                  != _winding(vertices["position"], (first, first + ROWS + 1, first + 1)))
        for piece in range(pieces):
            for step in range(ROWS):
                p = first + piece * (ROWS + 1) + step
                q = p + ROWS + 1
                indices.extend((p, p + 1, q, p + 1, q + 1, q) if turned else (p, q, p + 1, p + 1, q, q + 1))
    return {name: values for name, values in vertices.items() if name in arrays}, indices


def scene(rooms: dict[str, bytes]) -> tuple[dict[str, bytes], list[str]]:
    """The rooms of one scene whose ground was faded over a neighbouring floor, and a line naming
    each strip."""
    floors = [floor for room, data in rooms.items() for floor in _floors(room, data)]
    opened = [_open_edges(floor) for floor in floors]
    strips: dict[int, list] = defaultdict(list)
    grids: dict[int, dict] = {}
    for g, ground in enumerate(floors):
        if not ground.ground:
            continue
        crossed = [list(_cells(ground.positions[i], ground.positions[j])) for i, j, _ in opened[g]]
        for o, other in enumerate(floors):
            if o == g or other.texture == ground.texture:
                continue
            # Two grounds meeting fade one way: the larger over the smaller.
            if other.ground and (other.area, -o) > (ground.area, -g):
                continue
            if o not in grids:
                grids[o] = _grid(other, opened[o])
            strips[g].extend(_runs(ground, opened[g], crossed, other, grids[o]))
    # Each strip goes to the model of the floor it lies on: one per ground and floor.
    owned: dict[tuple[int, int], list[_Edge]] = defaultdict(list)
    index = {id(floor): number for number, floor in enumerate(floors)}
    for g, edges in strips.items():
        for edge in edges:
            owned[(index[id(edge.other)], g)].append(edge)
    out = dict(rooms)
    lines = []
    # Later models first, so earlier offsets in a room stay valid.
    for o, g in sorted(owned, key=lambda pair: (floors[pair[0]].room, -floors[pair[0]].model, pair)):
        other, ground = floors[o], floors[g]
        edges = owned[(o, g)]
        room = zsi.Room.parse(out[other.room])
        model = cmb.Cmb.parse(out[other.room][other.model:])
        mesh = model.meshes[other.mesh]
        name = _texture_name(ground)
        line = f"{other.room}: {name} faded over {_texture_name(other)}, {len(edges)} edges"
        source = ground.parsed.meshes[ground.mesh]
        try:
            with_texture, slot = model.with_texture(ground.parsed, ground.parsed.textures[
                ground.parsed.materials[source.material][0]])
            model = cmb.Cmb.parse(with_texture)
            vertices, indices = _strip(ground, edges, set(model.arrays(model.shapes[mesh.shape])))
            material = cmb.decal(cmb.bound(ground.parsed.material_entry(source.material), 0, slot))
            try:
                grown = model.with_mesh(mesh.shape, material, vertices, indices)
            except cmb.ModelFull as full:
                # The floor's model has no 16-bit room left (Hyrule Field, Lon Lon Ranch): the strip
                # is a model of its own in a culled entry after the room's, drawn after its floors.
                # Centred at 0, as the game moves an entry's model to its centre (issue 0013).
                models = _alone(model, other.mesh, material, ground, edges)
                out[other.room] = room.with_entries([((0.0, 0.0, 0.0), 10000.0, alone) for alone in models])
                lines.append(f"{line}, in {len(models)} culled entries ({full})")
                continue
        except (cmb.ModelFull, cmb.TexturesOutside, _Unfit) as refused:
            lines.append(f"{line}: not drawn, {refused}")
            continue
        out[other.room] = room.with_model(other.model, grown)
        lines.append(line)
    return {room: data for room, data in out.items() if data != rooms[room]}, lines


def _alone(model: cmb.Cmb, mesh: int, material: bytes, ground: _Floor, edges: list[_Edge]) -> list[bytes]:
    """The strip along `edges` as models of their own in `model`'s layout, halved until each fits
    its 16-bit ranges."""
    vertices, indices = _strip(ground, edges, set(model.arrays(model.shapes[model.meshes[mesh].shape])))
    try:
        return [model.alone([(mesh, material, vertices, indices)])]
    except cmb.ModelFull:
        if len(edges) < 2:
            raise
    half = len(edges) // 2
    return _alone(model, mesh, material, ground, edges[:half]) + _alone(model, mesh, material, ground, edges[half:])


def _texture_name(floor: _Floor) -> str:
    return floor.parsed.textures[floor.parsed.materials[floor.parsed.meshes[floor.mesh].material][0]].name
