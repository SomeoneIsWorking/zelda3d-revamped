"""OoT3D (version 6) and MM3D (version 10) CMB models: textures, materials, meshes, vertices, and
rebuilding one shape.

Chunk layout after noclip.website's src/OcarinaOfTime3D/cmb.ts (MIT, Jasper St. Pierre and
contributors).
"""

from __future__ import annotations

import struct
from dataclasses import dataclass, field

import numpy as np

OCARINA = 6
MAJORA = 10
# Index and attribute component types (GL enums).
COMPONENTS = {0x1400: ("b", 1), 0x1401: ("B", 1), 0x1402: ("h", 2), 0x1403: ("H", 2),
              0x1404: ("i", 4), 0x1405: ("I", 4), 0x1406: ("f", 4)}
ATTRIBUTE_ARRAY = 0
# A material's texture bindings: one per slot from 0x10, the wrap modes (GL enums) at +0x08.
BINDING = 0x10
BINDING_SIZE = 0x18
BINDING_WRAP = 0x08
GL_REPEAT = 0x2901
UNSIGNED_SHORT = 0x1403
# OoT3D sign-extends a primitive's 16-bit index count into the draw's vertex count.
MAX_PRIMITIVE_INDICES = 0x7FFF
WIDTHS = {"position": 3, "normal": 3, "tangent": 3, "color": 4, "tex0": 2, "tex1": 2, "tex2": 2}
SEPD_ATTRIBUTES = 0x24
SEPD_CENTER = 0x0C
# The largest magnitude each integer component type holds.
_INTEGER_LIMITS = {"b": 127, "B": 255, "h": 32767, "H": 65535, "i": (1 << 31) - 1, "I": (1 << 32) - 1}
# Material fields (noclip's readMatsChunk): render layer, polygon offset, depth write, blending.
MATERIAL_LAYER = 0x03
MATERIAL_CULL = 0x04
# Both sides drawn, as the game's grass cards have it; 0 and 2 drew a tuft's blades facing one way.
CULL_NONE = 0x03
MATERIAL_POLYGON_OFFSET = 0x05
MATERIAL_POLYGON_UNITS = 0x07
MATERIAL_ALPHA_TEST = 0x130
MATERIAL_DEPTH_WRITE = 0x135
MATERIAL_BLEND = 0x138
MATERIAL_BLEND_FACTORS = 0x13C
TRANSLUCENT_LAYER = 1
GL_SRC_ALPHA = 0x302
GL_ONE_MINUS_SRC_ALPHA = 0x303
# A decal's depth bias toward the camera, in the units the game's own decals use.
DECAL_POLYGON_UNITS = -2
# mshs: entry count at +0x08, opaque meshes at +0x0C, entries from +0x10 (shape u16, material u8).
MESHES_OPAQUE = 0x0C
CHUNK_HEADER = 0x10
# A texture table entry: data size at +0, data offset (in the texture data chunk) at +0x10.
TEXTURE_ENTRY = 0x24
TEXTURE_OFFSET = 0x10
# A texture entry's width and height (u16 each), after its size and its mip levels.
TEXTURE_SIZE = 0x08
TEXTURE_ALIGN = 0x80
# The header's first chunk pointer (the skeleton's); the rest follow, one word each.
FIRST_CHUNK = 0x24
ATTRIBUTE_SIZE = 0x1C
SEPD_COUNT = 0x08
CHUNK_SIZE = 0x04
VATR_TABLE = 0x0C
INDEX_COUNT = 0x20
CHUNK_ALIGN = 0x100


class ModelFull(ValueError):
    """The model's 16-bit indices or offsets cannot take what is added."""


class TexturesOutside(ValueError):
    """The model's textures live outside it (MM3D's .ctxb bundles): none can be added to it."""


@dataclass(frozen=True)
class Layout:
    """What differs between the versions."""

    # vatr slice order; a sepd's attributes come in the same order.
    slices: tuple[str, ...]
    material_size: int
    mesh_size: int
    # Header offsets of the chunk pointers.
    materials: int
    textures: int
    sklm: int
    vatr: int
    index: int
    texture_data: int

    @property
    def sepd_table(self) -> int:
        """A sepd's primitive set table: a bone dimension word, then one u16 offset per prms chunk."""
        return SEPD_ATTRIBUTES + len(self.slices) * ATTRIBUTE_SIZE

    @property
    def vatr_data(self) -> int:
        return VATR_TABLE + len(self.slices) * 8

    @property
    def later_chunks(self) -> tuple[int, ...]:
        """Header offsets of the chunks that follow the skeleton-mesh chunk."""
        return tuple(range(self.sklm + 4, self.texture_data + 4, 4))


# MM3D adds a qtrs chunk pointer after the skeleton's, a tangent slice, a stencil block per
# material and a wider mesh entry.
LAYOUTS = {
    OCARINA: Layout(("position", "normal", "color", "tex0", "tex1", "tex2", "bone_indices", "bone_weights"),
                    0x15C, 0x04, 0x28, 0x2C, 0x30, 0x38, 0x3C, 0x40),
    MAJORA: Layout(("position", "normal", "tangent", "color", "tex0", "tex1", "tex2", "bone_indices",
                    "bone_weights"), 0x16C, 0x0C, 0x2C, 0x30, 0x34, 0x3C, 0x40, 0x44),
}


@dataclass(frozen=True)
class Texture:
    name: str
    width: int
    height: int
    format: int
    # Offset of the first level in the texture data chunk.
    offset: int
    size: int


@dataclass(frozen=True)
class Attribute:
    start: int
    scale: float
    data_type: int
    mode: int
    constant: tuple[float, float, float, float]


@dataclass(frozen=True)
class Primitive:
    index_type: int
    count: int
    # Byte offset into the index buffer.
    offset: int


@dataclass(frozen=True)
class Shape:
    """A sepd: one vertex layout and its primitive sets."""

    offset: int
    center: tuple[float, float, float]
    # By slice name.
    attributes: dict[str, Attribute]
    primitives: list[Primitive]
    # Offset of each primitive's prm chunk.
    prm_chunks: list[int]

    def attribute(self, name: str) -> Attribute:
        return self.attributes[name]


@dataclass(frozen=True)
class Mesh:
    shape: int
    material: int


@dataclass(frozen=True)
class Cmb:
    data: bytes
    layout: Layout
    name: str
    textures: list[Texture]
    # Each material's texture indices (-1 for none), three binding slots.
    materials: list[tuple[int, int, int]]
    meshes: list[Mesh]
    shapes: list[Shape]
    # vatr slices: name -> (offset in data, size).
    vatr: dict[str, tuple[int, int]]
    index_offset: int
    # Each slice read once at a scale and type from the earliest vertex asked for (shapes reading
    # one slice share it), by (name, data type, scale, start's place within a vertex).
    _read: dict = field(default_factory=dict, init=False, repr=False, compare=False)

    @classmethod
    def parse(cls, data: bytes) -> Cmb:
        if data[0:4] != b"cmb ":
            raise ValueError("not a CMB")
        version = struct.unpack_from("<I", data, 0x08)[0]
        layout = LAYOUTS.get(version)
        if layout is None:
            raise ValueError(f"CMB version {version}, not one of {sorted(LAYOUTS)}")
        name = data[0x10:0x20].split(b"\0")[0].decode("ascii")

        def chunk(at: int) -> int:
            return struct.unpack_from("<I", data, at)[0]

        return cls(data, layout, name, texture_table(data, chunk(layout.textures)),
                   _materials(data, chunk(layout.materials), layout),
                   *_sklm(data, chunk(layout.sklm), layout), _vatr(data, chunk(layout.vatr), layout),
                   chunk(layout.index))

    def texture_data(self, texture: Texture) -> bytes | None:
        """The texture's pixels; None when the model keeps them outside (MM3D's .ctxb bundles)."""
        start = struct.unpack_from("<I", self.data, self.layout.texture_data)[0]
        if start == 0:
            return None
        base = start + texture.offset
        return self.data[base:base + texture.size]

    def wrap(self, material: int, slot: int) -> tuple[int, int]:
        """The material's wrap modes in s and t for the texture bound in `slot`."""
        table = struct.unpack_from("<I", self.data, self.layout.materials)[0]
        entry = table + 0x0C + material * self.layout.material_size + BINDING + slot * BINDING_SIZE
        return struct.unpack_from("<HH", self.data, entry + BINDING_WRAP)

    def material_entry(self, material: int) -> bytes:
        """The material's record as the model stores it."""
        table = struct.unpack_from("<I", self.data, self.layout.materials)[0]
        entry = table + 0x0C + material * self.layout.material_size
        return self.data[entry:entry + self.layout.material_size]

    def with_mesh(self, shape: int, material: bytes, vertices: dict[str, list[tuple[float, ...]]],
                  indices: list[int]) -> bytes:
        """The model with one more mesh, drawn after every other: a copy of `shape`'s layout, in its
        component types, holding `vertices`, and `material` (a record, as `material_entry` gives)."""
        if not material[MATERIAL_BLEND]:
            raise ValueError("an appended mesh draws after the translucent ones; its material must blend")
        data = self.data
        layout = self.layout

        def word(at: int) -> int:
            return struct.unpack_from("<I", data, at)[0]

        mats = word(layout.materials)
        count = word(mats + 0x08)
        records = mats + 0x0C + count * layout.material_size
        new_mats = bytearray(data[mats:records]) + material + data[records:mats + word(mats + CHUNK_SIZE)]
        struct.pack_into("<II", new_mats, CHUNK_SIZE, len(new_mats), count + 1)

        sklm = word(layout.sklm)
        mshs = sklm + word(sklm + 0x08)
        shp = sklm + word(sklm + 0x0C)
        meshes = word(mshs + 0x08)
        entries = mshs + CHUNK_HEADER + meshes * layout.mesh_size
        entry = bytearray(data[entries - layout.mesh_size:entries])
        struct.pack_into("<HB", entry, 0, len(self.shapes), count)
        new_mshs = bytearray(data[mshs:entries]) + entry
        new_mshs.extend(bytes(-len(new_mshs) % 4))
        struct.pack_into("<II", new_mshs, CHUNK_SIZE, len(new_mshs), meshes + 1)

        template = self.shapes[shape]
        sepd = bytearray(data[template.offset:template.offset + word(template.offset + CHUNK_SIZE)])
        for name, values in vertices.items():
            # The template's formats: the game draws the ones its own models use.
            attribute = template.attribute(name)
            code = COMPONENTS[attribute.data_type][0]
            scale = attribute.scale
            if code != "f":
                largest = max(abs(v) for value in values for v in value)
                scale = max(scale, largest / _INTEGER_LIMITS[code])
            # Its starts too: the vertices go past the slice's end at one index, as with_shape puts them.
            at = SEPD_ATTRIBUTES + layout.slices.index(name) * ATTRIBUTE_SIZE
            struct.pack_into("<f", sepd, at + 4, scale)
        positions = vertices["position"]
        struct.pack_into("<3f", sepd, SEPD_CENTER,
                         *(sum(p[axis] for p in positions) / len(positions) for axis in range(3)))
        shapes = len(self.shapes)
        old_first = CHUNK_HEADER + shapes * 2
        old_first += -old_first % 4
        first = CHUNK_HEADER + (shapes + 1) * 2
        first += -first % 4
        body = data[shp + old_first:shp + word(shp + CHUNK_SIZE)]
        offsets = [s.offset - shp - old_first + first for s in self.shapes]
        new_shp = bytearray(data[shp:shp + CHUNK_HEADER])
        new_shp.extend(struct.pack(f"<{shapes + 1}H", *offsets, first + len(body)))
        new_shp.extend(bytes(first - len(new_shp)))
        new_shp.extend(body)
        new_shp.extend(sepd)
        if len(new_shp) > 0xFFFF:
            raise ModelFull("shapes outgrow 16-bit offsets")
        struct.pack_into("<II", new_shp, CHUNK_SIZE, len(new_shp), shapes + 1)
        new_sklm = bytearray(data[sklm:sklm + CHUNK_HEADER])
        struct.pack_into("<III", new_sklm, CHUNK_SIZE, CHUNK_HEADER + len(new_mshs) + len(new_shp),
                         CHUNK_HEADER, CHUNK_HEADER + len(new_mshs))
        new_sklm.extend(new_mshs + new_shp)

        grown = self._with_chunks({mats: (bytes(new_mats), word(mats + CHUNK_SIZE)),
                                   sklm: (bytes(new_sklm), word(sklm + CHUNK_SIZE))})
        return Cmb.parse(grown).with_shape(shapes, vertices, indices)

    def alone(self, parts: list[tuple[int, bytes, dict[str, list[tuple[float, ...]]], list[int]]]) -> bytes:
        """A model of this one's meshes in `parts` alone, each (mesh, material record, vertices,
        indices): the mesh's vertex layout drawn with those triangles in that material (a record as
        `material_entry` gives, its bindings this model's textures). It holds just those materials
        and their textures, and every 16-bit range is its own."""
        data = self.data
        layout = self.layout

        def word(at: int) -> int:
            return struct.unpack_from("<I", data, at)[0]

        def bindings(record: bytes) -> list[int]:
            return [struct.unpack_from("<h", record, BINDING + slot * BINDING_SIZE)[0] for slot in range(3)]

        parts = sorted(parts, key=lambda part: part[0])
        records = list(dict.fromkeys(record for _, record, _, _ in parts))
        textures = sorted({t for record in records for t in bindings(record) if t >= 0})
        new_texture = {old: new for new, old in enumerate(textures)}

        mats = word(layout.materials)
        records_end = mats + 0x0C + len(self.materials) * layout.material_size
        new_mats = bytearray(data[mats:mats + 0x0C])
        for record in records:
            rebound = bytearray(record)
            for slot, texture in enumerate(bindings(record)):
                if texture >= 0:
                    struct.pack_into("<h", rebound, BINDING + slot * BINDING_SIZE, new_texture[texture])
            new_mats.extend(rebound)
        new_mats.extend(data[records_end:mats + word(mats + CHUNK_SIZE)])
        struct.pack_into("<II", new_mats, CHUNK_SIZE, len(new_mats), len(records))

        table = word(layout.textures)
        pixel_chunk = word(layout.texture_data)
        new_table = bytearray(data[table:table + 0x0C])
        new_pixels = bytearray()
        for texture in textures:
            entry = bytearray(data[table + 0x0C + texture * TEXTURE_ENTRY:table + 0x0C + (texture + 1) * TEXTURE_ENTRY])
            if pixel_chunk:
                new_pixels.extend(bytes(-len(new_pixels) % TEXTURE_ALIGN))
                struct.pack_into("<I", entry, TEXTURE_OFFSET, len(new_pixels))
                new_pixels.extend(self.texture_data(self.textures[texture]))
            new_table.extend(entry)
        new_table.extend(data[table + 0x0C + len(self.textures) * TEXTURE_ENTRY:table + word(table + CHUNK_SIZE)])
        struct.pack_into("<II", new_table, CHUNK_SIZE, len(new_table), len(textures))

        sklm = word(layout.sklm)
        mshs = sklm + word(sklm + 0x08)
        shp = sklm + word(sklm + 0x0C)
        new_mshs = bytearray(data[mshs:mshs + CHUNK_HEADER])
        for number, (mesh, record, _, _) in enumerate(parts):
            at = mshs + CHUNK_HEADER + mesh * layout.mesh_size
            entry = bytearray(data[at:at + layout.mesh_size])
            struct.pack_into("<HB", entry, 0, number, records.index(record))
            new_mshs.extend(entry)
        new_mshs.extend(bytes(-len(new_mshs) % 4))
        opaque = sum(1 for mesh, _, _, _ in parts if mesh < word(mshs + MESHES_OPAQUE))
        struct.pack_into("<III", new_mshs, CHUNK_SIZE, len(new_mshs), len(parts), opaque)

        first = CHUNK_HEADER + len(parts) * 2
        first += -first % 4
        sepds = bytearray()
        offsets = []
        for mesh, _, vertices, _ in parts:
            template = self.shapes[self.meshes[mesh].shape]
            sepd = bytearray(data[template.offset:template.offset + word(template.offset + CHUNK_SIZE)])
            # The vertices start each slice, at scales that hold them.
            for i, name in enumerate(layout.slices):
                struct.pack_into("<I", sepd, SEPD_ATTRIBUTES + i * ATTRIBUTE_SIZE, 0)
                if name in vertices:
                    attribute = template.attribute(name)
                    code = COMPONENTS[attribute.data_type][0]
                    if code != "f":
                        largest = max(abs(v) for value in vertices[name] for v in value)
                        struct.pack_into("<f", sepd, SEPD_ATTRIBUTES + i * ATTRIBUTE_SIZE + 4,
                                         max(attribute.scale, largest / _INTEGER_LIMITS[code]))
            offsets.append(first + len(sepds))
            sepds.extend(sepd)
        new_shp = bytearray(data[shp:shp + CHUNK_HEADER])
        new_shp.extend(struct.pack(f"<{len(parts)}H", *offsets))
        new_shp.extend(bytes(first - len(new_shp)))
        new_shp.extend(sepds)
        if len(new_shp) > 0xFFFF:
            raise ModelFull("shapes outgrow 16-bit offsets")
        struct.pack_into("<II", new_shp, CHUNK_SIZE, len(new_shp), len(parts))
        new_sklm = bytearray(data[sklm:sklm + CHUNK_HEADER])
        struct.pack_into("<III", new_sklm, CHUNK_SIZE, CHUNK_HEADER + len(new_mshs) + len(new_shp),
                         CHUNK_HEADER, CHUNK_HEADER + len(new_mshs))
        new_sklm.extend(new_mshs + new_shp)

        replaced = {mats: (bytes(new_mats), word(mats + CHUNK_SIZE)),
                    table: (bytes(new_table), word(table + CHUNK_SIZE)),
                    sklm: (bytes(new_sklm), word(sklm + CHUNK_SIZE))}
        if pixel_chunk:
            replaced[pixel_chunk] = (bytes(new_pixels), word(CHUNK_SIZE) - pixel_chunk)
        emptied = bytearray(self._with_chunks(replaced))
        vatr = struct.unpack_from("<I", emptied, layout.vatr)[0]
        for i in range(len(layout.slices)):
            struct.pack_into("<I", emptied, vatr + VATR_TABLE + i * 8, 0)
        struct.pack_into("<I", emptied, INDEX_COUNT, 0)
        out = bytes(emptied)
        for number, (_, _, vertices, indices) in enumerate(parts):
            out = Cmb.parse(out).with_shape(number, vertices, indices)
        return out

    def with_image(self, index: int, width: int, height: int, levels: int, pixels: bytes) -> bytes:
        """The model with texture `index` drawn from `pixels`, `levels` mip levels of `width` by
        `height` in the texture's own format; every texture's data is laid out again."""
        data = self.data

        def word(at: int) -> int:
            return struct.unpack_from("<I", data, at)[0]

        table = word(self.layout.textures)
        pixel_chunk = word(self.layout.texture_data)
        if not pixel_chunk:
            raise TexturesOutside("the model's textures live outside it")
        new_table = bytearray(data[table:table + word(table + CHUNK_SIZE)])
        new_pixels = bytearray()
        for number, texture in enumerate(self.textures):
            entry = 0x0C + number * TEXTURE_ENTRY
            new_pixels.extend(bytes(-len(new_pixels) % TEXTURE_ALIGN))
            image = self.texture_data(texture)
            if number == index:
                image = pixels
                struct.pack_into("<IH", new_table, entry, len(pixels), levels)
                struct.pack_into("<HH", new_table, entry + TEXTURE_SIZE, width, height)
            struct.pack_into("<I", new_table, entry + TEXTURE_OFFSET, len(new_pixels))
            new_pixels.extend(image)
        return self._with_chunks({table: (bytes(new_table), word(table + CHUNK_SIZE)),
                                  pixel_chunk: (bytes(new_pixels), word(CHUNK_SIZE) - pixel_chunk)})

    def without_mesh(self, mesh: int) -> bytes:
        """The model with a mesh no longer drawn; its shape and material stay."""
        data = self.data
        layout = self.layout

        def word(at: int) -> int:
            return struct.unpack_from("<I", data, at)[0]

        sklm = word(layout.sklm)
        mshs = sklm + word(sklm + 0x08)
        shp = sklm + word(sklm + 0x0C)
        count, opaque = word(mshs + 0x08), word(mshs + MESHES_OPAQUE)
        entries = mshs + CHUNK_HEADER
        new_mshs = bytearray(data[mshs:entries])
        new_mshs.extend(data[entries:entries + mesh * layout.mesh_size])
        new_mshs.extend(data[entries + (mesh + 1) * layout.mesh_size:entries + count * layout.mesh_size])
        new_mshs.extend(bytes(-len(new_mshs) % 4))
        struct.pack_into("<III", new_mshs, CHUNK_SIZE, len(new_mshs), count - 1, opaque - (mesh < opaque))
        body = data[shp:shp + word(shp + CHUNK_SIZE)]
        new_sklm = bytearray(data[sklm:sklm + CHUNK_HEADER])
        struct.pack_into("<III", new_sklm, CHUNK_SIZE, CHUNK_HEADER + len(new_mshs) + len(body),
                         CHUNK_HEADER, CHUNK_HEADER + len(new_mshs))
        new_sklm.extend(new_mshs + body)
        return self._with_chunks({sklm: (bytes(new_sklm), word(sklm + CHUNK_SIZE))})

    def with_texture(self, source: Cmb, texture: Texture) -> tuple[bytes, int]:
        """The model holding `source`'s `texture` too, byte for byte (so a texture pack replaces it
        alike), and its index here; one it holds already is not added twice."""
        pixels = source.texture_data(texture)
        if pixels is None or not self.layout.texture_data or not struct.unpack_from("<I", self.data,
                                                                                     self.layout.texture_data)[0]:
            raise TexturesOutside(f"{texture.name}: a model whose textures live outside it")
        for index, held in enumerate(self.textures):
            if (held.name, held.format, held.width, held.height) == (texture.name, texture.format, texture.width,
                                                                     texture.height) \
                    and self.texture_data(held) == pixels:
                return self.data, index
        data = self.data

        def word(at: int) -> int:
            return struct.unpack_from("<I", data, at)[0]

        table = word(self.layout.textures)
        count = word(table + 0x08)
        entries = table + 0x0C + count * TEXTURE_ENTRY
        pixel_chunk = word(self.layout.texture_data)
        held = word(CHUNK_SIZE) - pixel_chunk
        offset = held + -held % TEXTURE_ALIGN
        source_table = struct.unpack_from("<I", source.data, source.layout.textures)[0]
        at = source_table + 0x0C + source.textures.index(texture) * TEXTURE_ENTRY
        entry = bytearray(source.data[at:at + TEXTURE_ENTRY])
        struct.pack_into("<I", entry, TEXTURE_OFFSET, offset)
        new_table = bytearray(data[table:entries]) + entry + data[entries:table + word(table + CHUNK_SIZE)]
        struct.pack_into("<II", new_table, CHUNK_SIZE, len(new_table), count + 1)
        new_pixels = data[pixel_chunk:pixel_chunk + held] + bytes(offset - held) + pixels
        return self._with_chunks({table: (bytes(new_table), word(table + CHUNK_SIZE)),
                                  pixel_chunk: (new_pixels, held)}), count

    def _with_chunks(self, replaced: dict[int, tuple[bytes, int]]) -> bytes:
        """The model with chunks replaced, each start mapped to its new bytes and the length of the
        old; the chunks after a grown one move, each keeping its alignment."""
        data = self.data

        def word(at: int) -> int:
            return struct.unpack_from("<I", data, at)[0]

        pointers = range(FIRST_CHUNK, self.layout.texture_data + 4, 4)
        starts = sorted({word(at) for at in pointers if word(at)})
        size = word(CHUNK_SIZE)
        out = bytearray(data[:starts[0]])
        moved = {}
        for i, start in enumerate(starts):
            end = starts[i + 1] if i + 1 < len(starts) else size
            # Index and texture data keep their alignment.
            align = CHUNK_ALIGN if start % CHUNK_ALIGN == 0 else 4
            out.extend(bytes(-len(out) % align))
            moved[start] = len(out)
            if start in replaced:
                chunk, old = replaced[start]
                out.extend(chunk)
                out.extend(data[start + old:end])
            else:
                out.extend(data[start:end])
        for at in pointers:
            if word(at):
                struct.pack_into("<I", out, at, moved[word(at)])
        struct.pack_into("<I", out, CHUNK_SIZE, len(out))
        return bytes(out)

    def attribute_at(self, shape: Shape, name: str) -> int:
        """Offset of the shape's attribute record for a slice: start, then scale at +4."""
        return shape.offset + SEPD_ATTRIBUTES + self.layout.slices.index(name) * ATTRIBUTE_SIZE

    def indices(self, shape: Shape) -> list[int]:
        out: list[int] = []
        for primitive in shape.primitives:
            code, _ = COMPONENTS[primitive.index_type]
            base = self.index_offset + primitive.offset
            out.extend(struct.unpack_from(f"<{primitive.count}{code}", self.data, base))
        return out

    def arrays(self, shape: Shape) -> list[str]:
        """The shape's attributes read per vertex; the rest are constants or unused."""
        return [name for name in self.layout.slices
                if name in WIDTHS and shape.attribute(name).mode == ATTRIBUTE_ARRAY and self.vatr[name][1]]

    def vertices(self, shape: Shape, name: str) -> list[tuple[float, ...]] | None:
        """Every vertex of the attribute from the shape's start, scaled; None unless an array."""
        if name not in self.arrays(shape):
            return None
        attribute = shape.attribute(name)
        code, size = COMPONENTS[attribute.data_type]
        width = WIDTHS[name]
        offset, length = self.vatr[name]
        stride = size * width
        first, phase = divmod(attribute.start, stride)
        key = (name, attribute.data_type, attribute.scale, phase)
        read_from, values = self._read.get(key, (first + 1, []))
        if first < read_from:
            count = (length - attribute.start) // stride
            raw = np.frombuffer(self.data, f"<{code}", count * width, offset + attribute.start)
            # One multiply per value, in doubles, as Python's own is; a NaN stays one.
            with np.errstate(invalid="ignore"):
                scaled = raw.astype(np.float64) * attribute.scale
            read_from, values = first, list(map(tuple, scaled.reshape(-1, width).tolist()))
            self._read[key] = read_from, values
        return values[first - read_from:]

    def triangles(self, mesh: Mesh) -> list[tuple[tuple[float, ...], ...]]:
        """The mesh's triangles as world-space positions."""
        shape = self.shapes[mesh.shape]
        positions = self.vertices(shape, "position")
        if positions is None:
            raise ValueError("constant positions")
        index = self.indices(shape)
        return [(positions[index[i]], positions[index[i + 1]], positions[index[i + 2]])
                for i in range(0, len(index) - 2, 3)]

    def with_shape(self, shape_index: int, vertices: dict[str, list[tuple[float, ...]]],
                   indices: list[int]) -> bytes:
        """The model with a shape's triangles replaced.

        The new vertices go after the end of each vatr slice at one common index, and the new
        indices after the index buffer, so every other shape keeps its data and offsets. Indices
        beyond one primitive's count are spread over copies of the shape's one primitive set.
        """
        shape = self.shapes[shape_index]
        sets = -(-len(indices) // (MAX_PRIMITIVE_INDICES // 3 * 3))
        if len(shape.prm_chunks) != sets:
            if len(shape.prm_chunks) != 1:
                raise ValueError(f"shape {shape_index} has {len(shape.prm_chunks)} primitive sets")
            return Cmb.parse(_with_primitive_sets(self.data, self.layout, shape.offset, sets)).with_shape(
                shape_index, vertices, indices)
        arrays = self.arrays(shape)
        readable = {name for name in self.layout.slices
                    if name in WIDTHS and shape.attribute(name).mode == ATTRIBUTE_ARRAY}
        # An emptied model (`single`) has no slices yet: what the shape reads as arrays is wanted.
        if not set(arrays) <= set(vertices) <= readable:
            raise ValueError(f"shape {shape_index} has arrays {arrays}, got {sorted(vertices)}")
        count = len(next(iter(vertices.values())))
        base = 0
        for name in arrays:
            attribute = shape.attribute(name)
            stride = COMPONENTS[attribute.data_type][1] * WIDTHS[name]
            base = max(base, -(-(self.vatr[name][1] - attribute.start) // stride))
        if base + count > 0xFFFF:
            raise ModelFull("new vertices do not fit 16-bit indices")

        layout = self.layout
        vatr = struct.unpack_from("<I", self.data, layout.vatr)[0]
        slices = []
        for name in layout.slices:
            offset, size = self.vatr[name]
            data = bytearray(self.data[offset:offset + size])
            if name in vertices:
                attribute = shape.attribute(name)
                code, width = COMPONENTS[attribute.data_type]
                stride = width * WIDTHS[name]
                data.extend(bytes(attribute.start + base * stride - len(data)))
                data.extend(_encode(vertices[name], attribute, code))
            data.extend(bytes(-len(data) % 4))
            slices.append(bytes(data))
        chunk = bytearray(self.data[vatr:vatr + layout.vatr_data])
        cursor = layout.vatr_data
        for i, data in enumerate(slices):
            struct.pack_into("<II", chunk, VATR_TABLE + i * 8, len(data), cursor if data else 0)
            cursor += len(data)
        # An empty slice points at the end of the chunk, as the game's own files do.
        for i, data in enumerate(slices):
            if not data:
                struct.pack_into("<I", chunk, VATR_TABLE + i * 8 + 4, cursor)
        chunk.extend(b"".join(slices))
        position_stride = COMPONENTS[shape.attribute("position").data_type][1] * WIDTHS["position"]
        struct.pack_into("<II", chunk, 4, len(chunk), len(slices[0]) // position_stride)

        index_count = struct.unpack_from("<I", self.data, INDEX_COUNT)[0]
        index_data = bytearray(self.data[self.index_offset:self.index_offset + index_count * 2])
        # Whole triangles per set, each under the game's signed count.
        per_set = -(-len(indices) // 3 // len(shape.prm_chunks)) * 3
        # A set names its first index in 16 bits.
        if index_count + (len(shape.prm_chunks) - 1) * per_set > 0xFFFF:
            raise ModelFull("index buffer outgrows 16-bit primitive offsets")
        index_data.extend(struct.pack(f"<{len(indices)}H", *(base + i for i in indices)))
        texture_data = struct.unpack_from("<I", self.data, layout.texture_data)[0]
        size = struct.unpack_from("<I", self.data, 4)[0]

        out = bytearray(self.data[:vatr])
        out.extend(chunk)
        out.extend(bytes(-len(out) % 4))
        new_index = len(out)
        out.extend(index_data)
        out.extend(bytes(-len(out) % CHUNK_ALIGN))
        if texture_data:
            struct.pack_into("<I", out, layout.texture_data, len(out))
            out.extend(self.data[texture_data:size])
            out.extend(bytes(-len(out) % CHUNK_ALIGN))
        struct.pack_into("<I", out, 4, len(out))
        struct.pack_into("<I", out, INDEX_COUNT, index_count + len(indices))
        struct.pack_into("<I", out, layout.index, new_index)
        for i, prm in enumerate(shape.prm_chunks):
            count = len(indices[i * per_set:(i + 1) * per_set])
            struct.pack_into("<H", out, prm + 0x10, UNSIGNED_SHORT)
            struct.pack_into("<HH", out, prm + 0x14, count, index_count + i * per_set)
        return bytes(out)


def bound(material: bytes, slot: int, texture: int) -> bytes:
    """A material record with another texture in a binding slot."""
    out = bytearray(material)
    struct.pack_into("<h", out, BINDING + slot * BINDING_SIZE, texture)
    return bytes(out)


def decal(material: bytes) -> bytes:
    """A material record drawn as the game draws its decals: blended by its alpha, after the opaque
    meshes, without writing depth, pulled toward the camera over the surface it lies on."""
    out = bytearray(material)
    out[MATERIAL_LAYER] = TRANSLUCENT_LAYER
    out[MATERIAL_POLYGON_OFFSET] = 1
    struct.pack_into("<b", out, MATERIAL_POLYGON_UNITS, DECAL_POLYGON_UNITS)
    out[MATERIAL_DEPTH_WRITE] = 0
    out[MATERIAL_BLEND] = 1
    struct.pack_into("<HH", out, MATERIAL_BLEND_FACTORS, GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA)
    return bytes(out)


def _with_primitive_sets(data: bytes, layout: Layout, sepd: int, sets: int) -> bytes:
    """The model with a one-set sepd holding copies of its prms chunk; later chunks move."""
    old_size = struct.unpack_from("<I", data, sepd + CHUNK_SIZE)[0]
    table = sepd + layout.sepd_table + 4
    prms = sepd + struct.unpack_from("<H", data, table)[0]
    prms_chunk = data[prms:prms + struct.unpack_from("<I", data, prms + CHUNK_SIZE)[0]]
    first = layout.sepd_table + 4 + sets * 2
    first += -first % 4
    new = bytearray(data[sepd:sepd + layout.sepd_table + 4])
    new.extend(struct.pack(f"<{sets}H", *(first + i * len(prms_chunk) for i in range(sets))))
    new.extend(bytes(first - len(new)))
    new.extend(prms_chunk * sets)
    # Pad so every later chunk keeps its alignment.
    new.extend(bytes(-(len(new) - old_size) % CHUNK_ALIGN))
    grow = len(new) - old_size
    struct.pack_into("<I", new, CHUNK_SIZE, len(new))
    struct.pack_into("<H", new, SEPD_COUNT, sets)
    out = bytearray(data[:sepd] + new + data[sepd + old_size:])

    sklm = struct.unpack_from("<I", data, layout.sklm)[0]
    shp = sklm + struct.unpack_from("<I", data, sklm + 0x0C)[0]
    for chunk in (sklm, shp):
        struct.pack_into("<I", out, chunk + CHUNK_SIZE, struct.unpack_from("<I", data, chunk + CHUNK_SIZE)[0] + grow)
    for i in range(struct.unpack_from("<I", data, shp + 0x08)[0]):
        at = shp + 0x10 + i * 2
        offset = struct.unpack_from("<H", data, at)[0]
        if shp + offset > sepd:
            struct.pack_into("<H", out, at, offset + grow)
    for at in (CHUNK_SIZE, *layout.later_chunks):
        value = struct.unpack_from("<I", data, at)[0]
        # A model without its own texture data has no such chunk to move.
        struct.pack_into("<I", out, at, value + grow if value else 0)
    return bytes(out)


def _encode(values: list[tuple[float, ...]], attribute: Attribute, code: str) -> bytes:
    if code == "f":
        flat = [v / attribute.scale for value in values for v in value]
    else:
        low, high = {"b": (-128, 127), "B": (0, 255), "h": (-32768, 32767), "H": (0, 65535)}[code]
        flat = [min(high, max(low, round(v / attribute.scale))) for value in values for v in value]
    return struct.pack(f"<{len(flat)}{code}", *flat)


def texture_table(data: bytes, offset: int) -> list[Texture]:
    count = struct.unpack_from("<I", data, offset + 0x08)[0]
    textures = []
    for i in range(count):
        entry = offset + 0x0C + i * TEXTURE_ENTRY
        size, _, width, height, gl_format, data_offset = struct.unpack_from("<IIHHII", data, entry)
        name = data[entry + 0x14: entry + 0x24].split(b"\0")[0].decode("ascii")
        textures.append(Texture(name, width, height, gl_format, data_offset, size))
    return textures


def _materials(data: bytes, offset: int, layout: Layout) -> list[tuple[int, int, int]]:
    count = struct.unpack_from("<I", data, offset + 0x08)[0]
    out = []
    for i in range(count):
        entry = offset + 0x0C + i * layout.material_size
        out.append(tuple(struct.unpack_from("<h", data, entry + BINDING + j * BINDING_SIZE)[0] for j in range(3)))
    return out


def _attribute(data: bytes, offset: int) -> Attribute:
    start, scale, data_type, mode = struct.unpack_from("<IfHH", data, offset)
    return Attribute(start, scale, data_type, mode, struct.unpack_from("<4f", data, offset + 0x0C))


def _sklm(data: bytes, offset: int, layout: Layout) -> tuple[list[Mesh], list[Shape]]:
    mshs, shp = struct.unpack_from("<II", data, offset + 0x08)
    mshs += offset
    shp += offset
    meshes = []
    for i in range(struct.unpack_from("<I", data, mshs + 0x08)[0]):
        shape, material = struct.unpack_from("<HB", data, mshs + 0x10 + i * layout.mesh_size)
        meshes.append(Mesh(shape, material))
    shapes = []
    for i in range(struct.unpack_from("<I", data, shp + 0x08)[0]):
        sepd = shp + struct.unpack_from("<H", data, shp + 0x10 + i * 2)[0]
        shapes.append(_shape(data, sepd, layout))
    return meshes, shapes


def _shape(data: bytes, sepd: int, layout: Layout) -> Shape:
    if data[sepd:sepd + 4] != b"sepd":
        raise ValueError("bad sepd")
    count = struct.unpack_from("<H", data, sepd + 0x08)[0]
    center = struct.unpack_from("<3f", data, sepd + 0x0C)
    attributes = {name: _attribute(data, sepd + SEPD_ATTRIBUTES + i * ATTRIBUTE_SIZE)
                  for i, name in enumerate(layout.slices)}
    table = sepd + layout.sepd_table + 4
    primitives = []
    prm_chunks = []
    for i in range(count):
        prms = sepd + struct.unpack_from("<H", data, table + i * 2)[0]
        prm = prms + struct.unpack_from("<I", data, prms + 0x14)[0]
        index_type, _, _, count_, offset = struct.unpack_from("<hbbHH", data, prm + 0x10)
        primitives.append(Primitive(index_type, count_, offset * 2))
        prm_chunks.append(prm)
    return Shape(sepd, center, attributes, primitives, prm_chunks)


def _vatr(data: bytes, offset: int, layout: Layout) -> dict[str, tuple[int, int]]:
    out = {}
    for i, name in enumerate(layout.slices):
        size, start = struct.unpack_from("<II", data, offset + 0x0C + i * 8)
        out[name] = (offset + start, size)
    return out
