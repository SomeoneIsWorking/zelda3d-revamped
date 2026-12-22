#include "models/cmb.hpp"
#include "base/present.hpp"
#include "models/cmb_layout.hpp"

#include <algorithm>
#include <cmath>

namespace z3d::setup::cmb {
namespace {

// Offsets of a chunk's count and of the mesh and shape chunks in a skeleton-mesh chunk.
constexpr size_t kCount = 0x08;
constexpr size_t kMaterials = 0x0C;

const Layout &layoutOf(View data) {
  using enum Slice;
  // MM3D adds a chunk after the skeleton's, a tangent slice, a stencil block to each material and a
  // wider mesh entry.
  static const Layout ocarina{{Position, Normal, Color, Tex0, Tex1, Tex2, BoneIndices, BoneWeights},
                              0x15C,
                              0x04,
                              0x28,
                              0x2C,
                              0x30,
                              0x38,
                              0x3C,
                              0x40};
  static const Layout majora{
      {Position, Normal, Tangent, Color, Tex0, Tex1, Tex2, BoneIndices, BoneWeights},
      0x16C,
      0x0C,
      0x2C,
      0x30,
      0x34,
      0x3C,
      0x40,
      0x44};
  switch (const auto version = read<uint32_t>(data, 0x08)) {
  case 6:
    return ocarina;
  case 10:
    return majora;
  default:
    throw std::runtime_error("CMB version " + std::to_string(version) + ", not 6 or 10");
  }
}

std::vector<std::array<int, 3>> materialsOf(View data, size_t at, const Layout &layout) {
  std::vector<std::array<int, 3>> out(read<uint32_t>(data, at + kCount));
  for (size_t i = 0; i < out.size(); ++i) {
    const size_t entry = at + kMaterials + i * layout.materialSize;
    for (size_t slot = 0; slot < 3; ++slot) {
      out[i][slot] = read<int16_t>(data, entry + kBinding + slot * kBindingSize);
    }
  }
  return out;
}

Shape shapeOf(View data, size_t sepd, const Layout &layout) {
  if (read<std::array<char, 4>>(data, sepd) != std::array{'s', 'e', 'p', 'd'}) {
    throw std::runtime_error("bad sepd");
  }
  Shape shape;
  shape.offset = sepd;
  for (size_t i = 0; i < layout.slices.size(); ++i) {
    const size_t at = sepd + kSepdAttributes + i * kAttributeSize;
    Attribute &attribute = shape.attributes[static_cast<size_t>(layout.slices[i])];
    attribute.start = read<uint32_t>(data, at);
    attribute.scale = read<float>(data, at + 0x04);
    attribute.dataType = read<uint16_t>(data, at + 0x08);
    attribute.mode = read<uint16_t>(data, at + 0x0A);
    for (size_t k = 0; k < attribute.constant.size(); ++k) {
      attribute.constant[k] = read<float>(data, at + 0x0C + k * sizeof(float));
    }
  }
  const size_t sets = read<uint16_t>(data, sepd + kSepdCount);
  for (size_t i = 0; i < sets; ++i) {
    const size_t prms = sepd + read<uint16_t>(data, sepd + setTable(layout) + i * 2);
    const size_t prm = prms + read<uint32_t>(data, prms + 0x14);
    shape.primitives.push_back({read<uint16_t>(data, prm + kPrimitiveType),
                                read<uint16_t>(data, prm + kPrimitiveCount),
                                read<uint16_t>(data, prm + kPrimitiveFirst) * 2U});
    shape.primitiveChunks.push_back(prm);
  }
  return shape;
}

} // namespace

Component componentOf(uint16_t type) {
  if (type < 0x1400 || type > 0x1406) {
    throw std::runtime_error("vertex component type " + std::to_string(type));
  }
  return static_cast<Component>(type);
}

size_t sizeOf(Component component) {
  return withComponent(component, [](auto value) {
    return sizeof(value);
  });
}

size_t Layout::place(Slice slice) const {
  const auto found = std::ranges::find(slices, slice);
  if (found == slices.end()) {
    throw std::invalid_argument("a slice this model's version has not");
  }
  return static_cast<size_t>(found - slices.begin());
}

std::string_view nameOf(Slice slice) {
  constexpr std::array<std::string_view, kSlices> kNames{
      "position", "normal", "tangent",      "color",       "tex0",
      "tex1",     "tex2",   "bone_indices", "bone_weights"};
  return kNames[static_cast<size_t>(slice)];
}

Columns columnsFor(const Slices &slices) {
  Columns out;
  for (const Slice slice : slices) {
    out.emplace(slice, Column(widthOf(slice)));
  }
  return out;
}

bool includes(const Slices &all, const Slices &some) {
  return std::ranges::includes(all, some);
}

Model Model::parse(View data) {
  return parse(Bytes(data.begin(), data.end()));
}

Model Model::parse(Bytes data) {
  if (read<std::array<char, 4>>(data, 0) != std::array{'c', 'm', 'b', ' '}) {
    throw std::runtime_error("not a CMB");
  }
  Model model;
  model.data = std::move(data);
  model.layout = &layoutOf(model.data);
  const Layout &layout = *model.layout;
  const auto name = read<std::array<char, 16>>(model.data, 0x10);
  model.name.assign(name.begin(), std::ranges::find(name, '\0'));
  model.textures = textureTable(model.data, model.word(layout.textures));
  model.materials = materialsOf(model.data, model.word(layout.materials), layout);

  const size_t sklm = model.word(layout.sklm);
  const size_t mshs = sklm + model.word(sklm + kMeshChunk);
  const size_t shp = sklm + model.word(sklm + kShapeChunk);
  const size_t meshes = model.word(mshs + kCount);
  for (size_t i = 0; i < meshes; ++i) {
    const size_t at = mshs + kChunkHeader + i * layout.meshSize;
    model.meshes.push_back({read<uint16_t>(model.data, at), read<uint8_t>(model.data, at + 2)});
  }
  const size_t shapes = model.word(shp + kCount);
  for (size_t i = 0; i < shapes; ++i) {
    model.shapes.push_back(
        shapeOf(model.data, shp + read<uint16_t>(model.data, shp + kChunkHeader + i * 2), layout));
  }
  const size_t vatr = model.word(layout.vatr);
  for (size_t i = 0; i < layout.slices.size(); ++i) {
    model.slices[static_cast<size_t>(layout.slices[i])] = {
        vatr + model.word(vatr + kVatrTable + i * 8 + 4), model.word(vatr + kVatrTable + i * 8)};
  }
  model.indexOffset = model.word(layout.index);
  return model;
}

std::optional<View> Model::textureData(const Texture &texture) const {
  const size_t start = word(layout->textureData);
  if (start == 0) {
    return std::nullopt;
  }
  return slice(data, start + texture.offset, texture.size);
}

std::pair<uint16_t, uint16_t> Model::wrap(size_t material, size_t slot) const {
  const size_t at = word(layout->materials) + kMaterials + material * layout->materialSize +
                    kBinding + slot * kBindingSize + kBindingWrap;
  return {read<uint16_t>(data, at), read<uint16_t>(data, at + 2)};
}

Bytes Model::materialEntry(size_t material) const {
  const View entry =
      slice(data, word(layout->materials) + kMaterials + material * layout->materialSize,
            layout->materialSize);
  return {entry.begin(), entry.end()};
}

size_t Model::attributeAt(const Shape &shape, Slice slice) const {
  return shape.offset + kSepdAttributes + layout->place(slice) * kAttributeSize;
}

Indices Model::indices(const Shape &shape) const {
  Indices out;
  for (const Primitive &primitive : shape.primitives) {
    withComponent(componentOf(primitive.indexType), [&]<typename T>(T) {
      const size_t from = indexOffset + primitive.offset;
      const View raw = slice(data, from, primitive.count * sizeof(T));
      for (size_t i = 0; i < primitive.count; ++i) {
        out.push_back(static_cast<uint32_t>(read<T>(raw, i * sizeof(T))));
      }
    });
  }
  return out;
}

std::vector<Triangle> Model::triangles(const Shape &shape) const {
  const Indices all = indices(shape);
  std::vector<Triangle> out;
  out.reserve(all.size() / 3);
  for (size_t i = 0; i + 2 < all.size(); i += 3) {
    out.push_back({all[i], all[i + 1], all[i + 2]});
  }
  return out;
}

Slices Model::arrays(const Shape &shape) const {
  Slices out;
  for (const Slice slice : layout->slices) {
    if (readByVertex(shape, slice) && slices[static_cast<size_t>(slice)].size != 0) {
      out.insert(slice);
    }
  }
  return out;
}

std::optional<Column> Model::vertices(const Shape &shape, Slice slice) const {
  if (!arrays(shape).contains(slice)) {
    return std::nullopt;
  }
  const Attribute &attribute = shape.attribute(slice);
  const auto [offset, size] = slices[static_cast<size_t>(slice)];
  Column out(widthOf(slice));
  if (attribute.start >= size) {
    return out;
  }
  withComponent(componentOf(attribute.dataType), [&]<typename T>(T) {
    const size_t stride = sizeof(T) * out.width();
    const size_t count = (size - attribute.start) / stride * out.width();
    const View raw = setup::slice(data, offset + attribute.start, count * sizeof(T));
    out.values().resize(count);
    for (size_t i = 0; i < count; ++i) {
      out.values()[i] = static_cast<double>(read<T>(raw, i * sizeof(T))) * attribute.scale;
    }
  });
  return out;
}

Column Model::column(const Shape &shape, Slice slice) const {
  return present(vertices(shape, slice), name + ": " + std::string(nameOf(slice)) + " by vertex");
}

Column Model::perVertex(const Shape &shape, Slice slice) const {
  if (auto values = vertices(shape, slice)) {
    return *std::move(values);
  }
  const auto positions = vertices(shape, Slice::Position);
  if (!positions) {
    throw std::runtime_error("constant positions");
  }
  Column out(widthOf(slice));
  const auto constant = std::span(shape.attribute(slice).constant).first(out.width());
  for (size_t i = 0; i < positions->size(); ++i) {
    out.push(constant);
  }
  return out;
}

Bytes bound(Bytes material, size_t slot, int texture) {
  write(material, kBinding + slot * kBindingSize, static_cast<int16_t>(texture));
  return material;
}

Bytes decal(Bytes material) {
  constexpr uint8_t kTranslucentLayer = 1;
  constexpr size_t kPolygonOffset = 0x05;
  constexpr size_t kPolygonUnits = 0x07;
  // Toward the camera, in the units the game's own decals use.
  constexpr int8_t kDecalUnits = -2;
  constexpr size_t kBlendFactors = 0x13C;
  constexpr uint16_t kSourceAlpha = 0x302;
  constexpr uint16_t kOneMinusSourceAlpha = 0x303;
  write(material, kMaterialLayer, kTranslucentLayer);
  write(material, kPolygonOffset, uint8_t{1});
  write(material, kPolygonUnits, kDecalUnits);
  write(material, kMaterialDepthWrite, uint8_t{0});
  write(material, kMaterialBlend, uint8_t{1});
  write(material, kBlendFactors, kSourceAlpha);
  write(material, kBlendFactors + 2, kOneMinusSourceAlpha);
  return material;
}

} // namespace z3d::setup::cmb
