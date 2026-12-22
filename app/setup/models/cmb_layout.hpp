// Where a CMB's chunks keep what they hold, for the files that read and rebuild one.
#pragma once

#include "models/cmb.hpp"

#include <algorithm>
#include <cmath>
#include <limits>

namespace z3d::setup::cmb {

inline constexpr size_t kChunkSize = 0x04;
inline constexpr size_t kChunkCount = 0x08;
inline constexpr size_t kChunkHeader = 0x10;
// The header's first chunk offset (the skeleton's); the rest follow, one word each.
inline constexpr size_t kFirstChunk = 0x24;
inline constexpr size_t kIndexCount = 0x20;
// Index and texture data start on these.
inline constexpr size_t kChunkAlign = 0x100;

// A material record's texture bindings, one a slot, each with its wrap modes.
inline constexpr size_t kMaterialRecords = 0x0C;
inline constexpr size_t kBinding = 0x10;
inline constexpr size_t kBindingSize = 0x18;
inline constexpr size_t kBindingWrap = 0x08;

// In a skeleton-mesh chunk, the offsets of its two chunks: the meshes (their count, the opaque
// ones' count, entries of a u16 shape and a u8 material) and the shapes (their count, u16 offsets).
inline constexpr size_t kMeshChunk = 0x08;
inline constexpr size_t kShapeChunk = 0x0C;
inline constexpr size_t kMeshesOpaque = 0x0C;

inline constexpr size_t kSepdCount = 0x08;
inline constexpr size_t kSepdCentre = 0x0C;
inline constexpr size_t kSepdAttributes = 0x24;
inline constexpr size_t kAttributeSize = 0x1C;
inline constexpr size_t kAttributeScale = 0x04;

inline constexpr size_t kPrimitiveType = 0x10;
inline constexpr size_t kPrimitiveCount = 0x14;
inline constexpr size_t kPrimitiveFirst = 0x16;

inline constexpr size_t kVatrTable = 0x0C;

// A sepd's u16 offsets of its primitive sets, after its attributes and a bone dimension word.
[[nodiscard]] inline size_t setTable(const Layout &layout) {
  return kSepdAttributes + layout.slices.size() * kAttributeSize + 4;
}

[[nodiscard]] inline bool readByVertex(const Shape &shape, Slice slice) {
  return widthOf(slice) != 0 && shape.attribute(slice).mode == 0;
}

// Types of an index or a vertex's value (GL enums).
enum class Component : uint16_t {
  Byte = 0x1400,
  UnsignedByte,
  Short,
  UnsignedShort,
  Int,
  UnsignedInt,
  Float,
};
[[nodiscard]] Component componentOf(uint16_t type);
[[nodiscard]] size_t sizeOf(Component component);

// use(T{}) with the component's own type.
template <typename Use> auto withComponent(Component component, const Use &use) {
  switch (component) {
  case Component::Byte:
    return use(int8_t{});
  case Component::UnsignedByte:
    return use(uint8_t{});
  case Component::Short:
    return use(int16_t{});
  case Component::UnsignedShort:
    return use(uint16_t{});
  case Component::Int:
    return use(int32_t{});
  case Component::UnsignedInt:
    return use(uint32_t{});
  case Component::Float:
    return use(float{});
  }
  throw std::logic_error("a component of no type");
}

// The attribute's scale, or a larger one where its integers would not hold `values` at it.
[[nodiscard]] double scaleHolding(const Attribute &attribute, const Column &values);

} // namespace z3d::setup::cmb
