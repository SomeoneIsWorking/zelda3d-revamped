// A model with one shape's triangles replaced.
#include "models/cmb_layout.hpp"

#include <type_traits>
#include <utility>
#include <algorithm>
#include <limits>

namespace z3d::setup::cmb {
namespace {

// OoT3D sign-extends a primitive's 16-bit index count into the draw's vertex count; whole
// triangles.
constexpr size_t kMostIndices = size_t{0x7FFF} / 3 * 3;

size_t above(size_t value, size_t by) {
  return (value + by - 1) / by;
}

void encode(Bytes &out, const Column &values, const Attribute &attribute) {
  withComponent(componentOf(attribute.dataType), [&]<typename T>(T) {
    for (const double value : values.values()) {
      const double raw = value / attribute.scale;
      if constexpr (std::is_floating_point_v<T>) {
        // Some of the games' own values are no numbers; they stay so.
        append(out, static_cast<T>(raw));
      } else {
        if (!std::isfinite(raw)) {
          throw std::range_error("a vertex value that is no number");
        }
        append(out, static_cast<T>(std::clamp(roundEven(raw),
                                              static_cast<double>(std::numeric_limits<T>::min()),
                                              static_cast<double>(std::numeric_limits<T>::max()))));
      }
    }
  });
}

} // namespace

double scaleHolding(const Attribute &attribute, const Column &values) {
  return withComponent(componentOf(attribute.dataType), [&]<typename T>(T) {
    if constexpr (std::is_floating_point_v<T>) {
      return attribute.scale;
    } else {
      double largest = 0.0;
      for (const double value : values.values()) {
        largest = std::max(largest, std::fabs(value));
      }
      return std::max(attribute.scale,
                      largest / static_cast<double>(std::numeric_limits<T>::max()));
    }
  });
}

size_t Model::endOf(const Shape &shape) const {
  size_t end = 0;
  for (const Slice slice : arrays(shape)) {
    const Attribute &attribute = shape.attribute(slice);
    const size_t size = slices[static_cast<size_t>(slice)].size;
    const size_t stride = sizeOf(componentOf(attribute.dataType)) * widthOf(slice);
    end = std::max(end, size > attribute.start ? above(size - attribute.start, stride) : 0);
  }
  return end;
}

Bytes Model::withShape(size_t index, const Columns &vertices, const Indices &indices) const {
  if (vertices.empty()) {
    throw std::invalid_argument("a shape without triangles");
  }
  const size_t count = vertices.begin()->second.size();
  const size_t base = endOf(shapes.at(index));
  Indices moved;
  moved.reserve(indices.size());
  for (const uint32_t vertex : indices) {
    if (vertex >= count) {
      throw std::invalid_argument("an index past the vertices");
    }
    moved.push_back(static_cast<uint32_t>(base + vertex));
  }
  return withAdded(index, vertices, moved);
}

Bytes Model::withAdded(size_t index, const Columns &vertices, const Indices &indices) const {
  const Shape &shape = shapes.at(index);
  if (indices.empty() || vertices.empty()) {
    throw std::invalid_argument("a shape without triangles");
  }
  const size_t sets = above(indices.size(), kMostIndices);
  if (shape.primitiveChunks.size() != sets) {
    if (shape.primitiveChunks.size() != 1) {
      throw std::runtime_error("shape " + std::to_string(index) + " has " +
                               std::to_string(shape.primitiveChunks.size()) + " primitive sets");
    }
    return parse(withPrimitiveSets(shape, sets)).withAdded(index, vertices, indices);
  }
  const Slices read = arrays(shape);
  const size_t count = vertices.begin()->second.size();
  for (const Slice slice : read) {
    if (!vertices.contains(slice)) {
      throw std::invalid_argument("shape " + std::to_string(index) + " reads a slice not given");
    }
  }
  for (const auto &[slice, values] : vertices) {
    // A model emptied by alone() has no slices yet: what the shape reads as arrays is wanted.
    if (!readByVertex(shape, slice) || values.size() != count) {
      throw std::invalid_argument("shape " + std::to_string(index) + " cannot take a slice given");
    }
  }
  // The new vertices go after every slice's end at one index, so the other shapes keep theirs.
  const size_t base = endOf(shape);
  const auto strideOf = [&](Slice slice) {
    return sizeOf(componentOf(shape.attribute(slice).dataType)) * widthOf(slice);
  };
  if (base + count > 0xFFFF) {
    throw ModelFull("new vertices do not fit 16-bit indices");
  }

  const size_t vatr = word(layout->vatr);
  const size_t vatrData = kVatrTable + layout->slices.size() * 8;
  Bytes chunk;
  extend(chunk, slice(data, vatr, vatrData));
  std::vector<size_t> empty;
  for (size_t i = 0; i < layout->slices.size(); ++i) {
    const Slice slice = layout->slices[i];
    const auto [offset, size] = slices[static_cast<size_t>(slice)];
    const size_t start = chunk.size();
    extend(chunk, setup::slice(data, offset, size));
    if (const auto given = vertices.find(slice); given != vertices.end()) {
      const size_t at = start + shape.attribute(slice).start + base * strideOf(slice);
      if (at < chunk.size()) {
        throw std::runtime_error("a slice shorter than its shape's start");
      }
      chunk.resize(at);
      encode(chunk, given->second, shape.attribute(slice));
    }
    chunk.resize(start + above(chunk.size() - start, 4) * 4);
    write(chunk, kVatrTable + i * 8, static_cast<uint32_t>(chunk.size() - start));
    write(chunk, kVatrTable + i * 8 + 4, static_cast<uint32_t>(start));
    if (chunk.size() == start) {
      empty.push_back(i);
    }
  }
  // An empty slice points at the end of the chunk, as the game's own files do.
  for (const size_t i : empty) {
    write(chunk, kVatrTable + i * 8 + 4, static_cast<uint32_t>(chunk.size()));
  }
  write(chunk, kChunkSize, static_cast<uint32_t>(chunk.size()));
  write(
      chunk, kChunkCount,
      static_cast<uint32_t>(setup::read<uint32_t>(chunk, kVatrTable) / strideOf(Slice::Position)));

  const size_t indexCount = word(kIndexCount);
  // Whole triangles a set.
  const size_t perSet = above(above(indices.size(), 3), sets) * 3;
  // A set names its first index in 16 bits.
  if (indexCount + (sets - 1) * perSet > 0xFFFF) {
    throw ModelFull("index buffer outgrows 16-bit primitive offsets");
  }
  Bytes out;
  extend(out, slice(data, 0, vatr));
  extend(out, chunk);
  pad(out, 4);
  write(out, layout->index, static_cast<uint32_t>(out.size()));
  extend(out, slice(data, indexOffset, indexCount * 2));
  for (const uint32_t vertex : indices) {
    if (vertex >= base + count) {
      throw std::invalid_argument("an index past the vertices");
    }
    append(out, static_cast<uint16_t>(vertex));
  }
  pad(out, kChunkAlign);
  if (const size_t images = word(layout->textureData); images != 0) {
    write(out, layout->textureData, static_cast<uint32_t>(out.size()));
    extend(out, slice(data, images, word(kChunkSize) - images));
    pad(out, kChunkAlign);
  }
  write(out, kChunkSize, static_cast<uint32_t>(out.size()));
  write(out, kIndexCount, static_cast<uint32_t>(indexCount + indices.size()));
  for (size_t i = 0; i < sets; ++i) {
    const size_t prm = shape.primitiveChunks[i];
    const size_t first = std::min(i * perSet, indices.size());
    const size_t last = std::min((i + 1) * perSet, indices.size());
    write(out, prm + kPrimitiveType, static_cast<uint16_t>(Component::UnsignedShort));
    write(out, prm + kPrimitiveCount, static_cast<uint16_t>(last - first));
    write(out, prm + kPrimitiveFirst, static_cast<uint16_t>(indexCount + i * perSet));
  }
  return out;
}

Bytes Model::withIndicesPacked() const {
  Bytes lists;
  std::vector<std::pair<size_t, uint16_t>> firsts;
  for (const Shape &shape : shapes) {
    for (size_t i = 0; i < shape.primitives.size(); ++i) {
      const Primitive &primitive = shape.primitives[i];
      firsts.emplace_back(shape.primitiveChunks[i] + kPrimitiveFirst - word(layout->sklm),
                          static_cast<uint16_t>(lists.size() / 2));
      extend(lists, slice(data, indexOffset + primitive.offset,
                          primitive.count * sizeOf(componentOf(primitive.indexType))));
      pad(lists, 2);
    }
  }
  const size_t count = word(kIndexCount);
  if (lists.size() > count * 2) {
    // Shapes that share a list would each get their own.
    return data;
  }
  Bytes out = withChunks({{indexOffset, {.chunk = lists, .old = count * 2}}});
  write(out, kIndexCount, static_cast<uint32_t>(lists.size() / 2));
  const auto meshes = setup::read<uint32_t>(out, layout->sklm);
  for (const auto &[at, first] : firsts) {
    write(out, meshes + at, first);
  }
  return out;
}

Bytes Model::withPrimitiveSets(const Shape &shape, size_t sets) const {
  const size_t sepd = shape.offset;
  const size_t oldSize = word(sepd + kChunkSize);
  const size_t table = setTable(*layout);
  const size_t prms = sepd + setup::read<uint16_t>(data, sepd + table);
  const View set = slice(data, prms, word(prms + kChunkSize));
  const size_t first = above(table + sets * 2, 4) * 4;

  Bytes changed;
  extend(changed, slice(data, sepd, table));
  for (size_t i = 0; i < sets; ++i) {
    append(changed, static_cast<uint16_t>(first + i * set.size()));
  }
  changed.resize(first);
  for (size_t i = 0; i < sets; ++i) {
    extend(changed, set);
  }
  // Every later chunk keeps its alignment.
  changed.resize(changed.size() +
                 (kChunkAlign - (changed.size() - oldSize) % kChunkAlign) % kChunkAlign);
  const size_t grow = changed.size() - oldSize;
  write(changed, kChunkSize, static_cast<uint32_t>(changed.size()));
  write(changed, kSepdCount, static_cast<uint16_t>(sets));

  Bytes out;
  extend(out, slice(data, 0, sepd));
  extend(out, changed);
  extend(out, View(data).subspan(sepd + oldSize));
  const size_t sklm = word(layout->sklm);
  const size_t shp = sklm + word(sklm + kShapeChunk);
  const auto moved = [&](size_t at) {
    write(out, at, static_cast<uint32_t>(word(at) + grow));
  };
  moved(sklm + kChunkSize);
  moved(shp + kChunkSize);
  for (size_t i = 0; i < shapes.size(); ++i) {
    if (shapes[i].offset > sepd) {
      const size_t offset = shapes[i].offset - shp + grow;
      if (offset > 0xFFFF) {
        throw ModelFull("shapes outgrow 16-bit offsets");
      }
      write(out, shp + kChunkHeader + i * 2, static_cast<uint16_t>(offset));
    }
  }
  moved(kChunkSize);
  for (size_t at = layout->sklm + 4; at <= layout->textureData; at += 4) {
    // A model without its own texture data has no such chunk to move.
    if (word(at) != 0) {
      moved(at);
    }
  }
  return out;
}

} // namespace z3d::setup::cmb
