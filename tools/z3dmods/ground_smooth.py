"""Floors bent smoothly where their faces meet, at install.

The remakes' floors are coarse flat triangles, so a slope's foot or a mound's top folds at a
straight line. Each opaque floor triangle is replaced by a curved PN-triangle patch (Vlachos et
al., 2001) built from its corners and normals taken from the faces around each corner (the
model's own normals are tuned for its lighting and would bulge flat ground; they still light it),
and drawn as `LEVELS` smaller triangles a side. The corners stay where they are, on the
collision, and each edge's curve depends on its two ends alone, so neighbouring patches meet
without a crack. An edge the mesh does not share (where it meets another mesh) or that folds
sharper than `CREASE` stays straight.
"""

from __future__ import annotations

import math
from collections import defaultdict

from z3dmods import cmb, ground_uv, stairs, zsi

# Pieces each side of a triangle is cut into, the finest that fits the model first.
LEVELS = (3, 2)
# Folds sharper than this are drawn as edges: a kerb or a ridge, not a bend.
CREASE = math.radians(60)
_ARRAYS = {"position", "normal", "color", "tex0"}
# Positions closer than this, in world units, are one corner.
_SAME_POINT = 0.05

Vector = tuple[float, float, float]


def _key(point) -> tuple[int, ...]:
    return tuple(round(v / _SAME_POINT) for v in point)


def _sub(a, b) -> Vector:
    return a[0] - b[0], a[1] - b[1], a[2] - b[2]


def _dot(a, b) -> float:
    return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]


def _unit(v) -> Vector:
    length = math.sqrt(_dot(v, v))
    return (v[0] / length, v[1] / length, v[2] / length) if length else (0.0, 1.0, 0.0)


def _face(points) -> Vector:
    u, v = _sub(points[1], points[0]), _sub(points[2], points[0])
    return _unit((u[1] * v[2] - u[2] * v[1], u[2] * v[0] - u[0] * v[2], u[0] * v[1] - u[1] * v[0]))


def _bent_edges(positions, triangles) -> set[frozenset]:
    """The edges two triangles share at less than CREASE apart."""
    sides: dict[frozenset, list[Vector]] = defaultdict(list)
    for corners in triangles:
        normal = _face([positions[i] for i in corners])
        for a, b in ((0, 1), (1, 2), (2, 0)):
            sides[frozenset((_key(positions[corners[a]]), _key(positions[corners[b]])))].append(normal)
    return {edge for edge, normals in sides.items()
            if len(normals) == 2 and len(edge) == 2 and _dot(*normals) >= math.cos(CREASE)}


def _patch(points, normals, bent: tuple[bool, bool, bool]):
    """The patch's position at barycentric weights (a, b, c) of the three corners."""
    p = points
    n = [_unit(normal) for normal in normals]

    def control(i: int, j: int, edge: bool) -> Vector:
        """The edge i-j's control point nearer i."""
        w = _dot(_sub(p[j], p[i]), n[i]) if edge else 0.0
        return tuple((2 * p[i][k] + p[j][k] - w * n[i][k]) / 3 for k in range(3))

    b210, b120 = control(0, 1, bent[0]), control(1, 0, bent[0])
    b021, b012 = control(1, 2, bent[1]), control(2, 1, bent[1])
    b102, b201 = control(2, 0, bent[2]), control(0, 2, bent[2])
    edges = (b210, b120, b021, b012, b102, b201)
    e = tuple(sum(c[k] for c in edges) / 6 for k in range(3))
    v = tuple(sum(q[k] for q in p) / 3 for k in range(3))
    b111 = tuple(e[k] + (e[k] - v[k]) / 2 for k in range(3))

    def at(a: float, b: float, c: float) -> Vector:
        terms = ((p[0], a * a * a), (p[1], b * b * b), (p[2], c * c * c),
                 (b210, 3 * a * a * b), (b120, 3 * a * b * b), (b201, 3 * a * a * c),
                 (b021, 3 * b * b * c), (b102, 3 * a * c * c), (b012, 3 * b * c * c), (b111, 6 * a * b * c))
        return tuple(sum(point[k] * weight for point, weight in terms) for k in range(3))

    return at


def _corner_normals(positions, triangles) -> dict[tuple, Vector]:
    """Each corner's normal from the faces around it, weighted by area: the surface's own, where
    the model's are tuned for its lighting. One per position, so neighbouring patches agree."""
    around: dict[tuple, list[float]] = defaultdict(lambda: [0.0, 0.0, 0.0])
    for corners in triangles:
        points = [positions[i] for i in corners]
        u, v = _sub(points[1], points[0]), _sub(points[2], points[0])
        cross = (u[1] * v[2] - u[2] * v[1], u[2] * v[0] - u[0] * v[2], u[0] * v[1] - u[1] * v[0])
        for i in corners:
            total = around[_key(positions[i])]
            for k in range(3):
                total[k] += cross[k]
    return {key: _unit(total) for key, total in around.items()}


def smoothed(positions, arrays: dict[str, list[tuple[float, ...]]], triangles, level: int):
    """The vertices (by array) and indices of the triangles drawn as patches, `level` pieces a side."""
    bent = _bent_edges(positions, triangles)
    shaped = _corner_normals(positions, triangles)
    out: dict[str, list[tuple[float, ...]]] = {name: [] for name in arrays}
    indices: list[int] = []
    for corners in triangles:
        points = [positions[i] for i in corners]
        normals = [shaped[_key(point)] for point in points]
        edges = tuple(frozenset((_key(points[a]), _key(points[b]))) in bent for a, b in ((0, 1), (1, 2), (2, 0)))
        at = _patch(points, normals, edges)
        first = len(out["position"])
        row_start = []
        for j in range(level + 1):
            row_start.append(len(out["position"]) - first)
            for i in range(level + 1 - j):
                b, c = i / level, j / level
                a = 1 - b - c
                for name, values in arrays.items():
                    mixed = tuple(a * x + b * y + c * z for x, y, z in zip(*(values[k] for k in corners), strict=True))
                    if name == "position":
                        mixed = at(a, b, c)
                    elif name == "normal":
                        mixed = _unit(mixed)
                    out[name].append(mixed)

        def point(i: int, j: int, starts: list[int] = row_start, base: int = first) -> int:
            return base + starts[j] + i

        for j in range(level):
            for i in range(level - j):
                indices.extend((point(i, j), point(i + 1, j), point(i, j + 1)))
                if i + 1 < level - j:
                    indices.extend((point(i + 1, j), point(i + 1, j + 1), point(i, j + 1)))
    return out, indices


def _smoothable(model: cmb.Cmb, mesh: cmb.Mesh) -> bool:
    shape = model.shapes[mesh.shape]
    record = model.material_entry(mesh.material)
    if model.materials[mesh.material][0] < 0 or record[cmb.MATERIAL_BLEND] or record[cmb.MATERIAL_ALPHA_TEST]:
        return False
    if not {"position", "normal"} <= set(model.arrays(shape)) <= _ARRAYS:
        return False
    return ground_uv.floor(model.vertices(shape, "position"), ground_uv.triangles(model, shape))


def _texture_name(model: cmb.Cmb, mesh: cmb.Mesh) -> str:
    return model.textures[model.materials[mesh.material][0]].name


def room(data: bytes, stairs_named: str | None, levels: tuple[int, ...] = LEVELS) -> tuple[bytes, list[str]]:
    """The room with every opaque floor smoothed but its stair ramps (textures named by the
    `stairs_named` pattern, which the stairs layers draw again), and a line for each floor: its
    texture and level, or why it was left flat. Each floor takes the first of `levels` that fits."""
    parsed = zsi.Room.parse(data)
    lines = []
    # Later models first, so earlier offsets stay valid.
    for base in sorted(parsed.models(), reverse=True):
        model = cmb.Cmb.parse(data[base:])
        grown = model.data
        ramps = {shape for shape, _ in stairs.stair_shapes(model, stairs_named)} if stairs_named else set()
        for number, mesh in enumerate(model.meshes):
            if mesh.shape in ramps or not _smoothable(model, mesh):
                continue
            current = cmb.Cmb.parse(grown)
            shape = current.shapes[mesh.shape]
            arrays = {name: current.vertices(shape, name) for name in current.arrays(shape)}
            triangles = ground_uv.triangles(current, shape)
            name = _texture_name(current, mesh)
            for level in levels:
                vertices, indices = smoothed(arrays["position"], arrays, triangles, level)
                try:
                    grown = current.with_shape(mesh.shape, vertices, indices)
                except cmb.ModelFull as refused:
                    lines.append(f"{name} (mesh {number}) not at {level}: {refused}")
                    continue
                lines.append(f"{name} (mesh {number}) at {level}")
                break
        if grown != model.data:
            data = zsi.Room.parse(data).with_model(base, grown)
    return data, lines
