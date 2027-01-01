// The games' models (CMB), OoT3D's version 6 and MM3D's version 10: what one holds, and it with a
// shape, mesh, texture or material of its own changed. Every with... gives the changed file's
// bytes.
//
// Chunk layout after noclip.website's src/OcarinaOfTime3D/cmb.ts (MIT, Jasper St. Pierre and
// contributors).
#pragma once

#include "base/bytes.hpp"
#include "base/vectors.hpp"
#include "formats/texture_table.hpp"
#include "imaging/image.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <map>
#include <optional>
#include <set>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace z3d::setup::cmb {

inline constexpr uint16_t kRepeat = 0x2901; // GL_REPEAT

// Fields of a material's record.
inline constexpr size_t kMaterialLayer = 0x03;
inline constexpr size_t kMaterialCull = 0x04;
inline constexpr size_t kMaterialAlphaTest = 0x130;
inline constexpr size_t kMaterialDepthWrite = 0x135;
inline constexpr size_t kMaterialBlend = 0x138;
// kMaterialCull's for both sides drawn, as the game's grass cards have it.
inline constexpr uint8_t kCullNone = 0x03;

// The model's 16-bit indices or offsets cannot take what is added.
struct ModelFull : std::runtime_error {
  using std::runtime_error::runtime_error;
};
// The model's textures live outside it (MM3D's .ctxb bundles): none can be added to it.
struct TexturesOutside : std::runtime_error {
  using std::runtime_error::runtime_error;
};

// What a model keeps by vertex.
enum class Slice : uint8_t {
  Position,
  Normal,
  Tangent,
  Color,
  Tex0,
  Tex1,
  Tex2,
  BoneIndices,
  BoneWeights,
};
inline constexpr size_t kSlices = 9;
// Values a vertex has in a slice; 0 for the bones', which are never read here.
[[nodiscard]] constexpr size_t widthOf(Slice slice) {
  constexpr std::array<size_t, kSlices> kWidths{3, 3, 3, 4, 2, 2, 2, 0, 0};
  return kWidths[static_cast<size_t>(slice)];
}

[[nodiscard]] std::string_view nameOf(Slice slice);

// One slice's values, vertex after vertex.
class Column {
public:
  explicit Column(size_t width) : width_(width) {
  }
  [[nodiscard]] size_t width() const {
    return width_;
  }
  [[nodiscard]] size_t size() const {
    return values_.size() / width_;
  }
  [[nodiscard]] bool empty() const {
    return values_.empty();
  }
  [[nodiscard]] std::span<const double> operator[](size_t vertex) const {
    if (vertex >= size()) {
      throw std::out_of_range("a vertex past its slice's end");
    }
    return std::span(values_).subspan(vertex * width_, width_);
  }
  // A vertex's first N values, N no more than the width.
  template <size_t N> [[nodiscard]] std::array<double, N> at(size_t vertex) const {
    const auto from = (*this)[vertex].first(N);
    std::array<double, N> out;
    for (size_t i = 0; i < N; ++i) {
      out[i] = from[i];
    }
    return out;
  }
  [[nodiscard]] Vec3 vec3(size_t vertex) const {
    return at<3>(vertex);
  }
  [[nodiscard]] Vec2 vec2(size_t vertex) const {
    return at<2>(vertex);
  }
  void push(std::span<const double> vertex) {
    if (vertex.size() != width_) {
      throw std::invalid_argument("a vertex of another width");
    }
    values_.insert(values_.end(), vertex.begin(), vertex.end());
  }
  void push(std::initializer_list<double> vertex) {
    push(std::span(vertex.begin(), vertex.size()));
  }
  [[nodiscard]] std::span<const double> values() const {
    return values_;
  }
  [[nodiscard]] std::vector<double> &values() {
    return values_;
  }

private:
  size_t width_;
  std::vector<double> values_;
};

using Columns = std::map<Slice, Column>;
using Slices = std::set<Slice>;
using Indices = std::vector<uint32_t>;
using Triangle = std::array<uint32_t, 3>;

// An empty column for each slice.
[[nodiscard]] Columns columnsFor(const Slices &slices);
[[nodiscard]] bool includes(const Slices &all, const Slices &some);

// What differs between the versions: the slices in their order, the records' sizes, and where the
// header keeps each chunk's offset.
struct Layout {
  std::vector<Slice> slices;
  size_t materialSize;
  size_t meshSize;
  size_t materials;
  size_t textures;
  size_t sklm;
  size_t vatr;
  size_t index;
  size_t textureData;

  // The place of a slice; throws for one the version has not.
  [[nodiscard]] size_t place(Slice slice) const;
};

struct Attribute {
  uint32_t start = 0;
  double scale = 0.0;
  uint16_t dataType = 0;
  uint16_t mode = 0;
  std::array<double, 4> constant{};
};

struct Primitive {
  uint16_t indexType = 0;
  uint16_t count = 0;
  // In bytes, into the index buffer.
  uint32_t offset = 0;
};

// One vertex layout and its primitive sets (a sepd chunk).
struct Shape {
  size_t offset = 0;
  std::array<Attribute, kSlices> attributes;
  std::vector<Primitive> primitives;
  // Offset of each primitive's prm chunk.
  std::vector<size_t> primitiveChunks;

  [[nodiscard]] const Attribute &attribute(Slice slice) const {
    return attributes[static_cast<size_t>(slice)];
  }
};

struct Mesh {
  uint16_t shape = 0;
  uint8_t material = 0;
};

// A mesh of a model made of some of another's (Model::alone).
struct Part {
  // The mesh it takes its vertex layout from.
  size_t mesh = 0;
  // A record as Model::materialEntry gives, its bindings the model's textures.
  Bytes material;
  Columns vertices;
  Indices indices;
};

struct Model {
  Bytes data;
  const Layout *layout = nullptr;
  std::string name;
  std::vector<Texture> textures;
  // Each material's texture by binding slot, -1 for none.
  std::vector<std::array<int, 3>> materials;
  std::vector<Mesh> meshes;
  std::vector<Shape> shapes;
  struct Range {
    size_t offset = 0;
    size_t size = 0;
  };
  // Where each slice lies in the data.
  std::array<Range, kSlices> slices;
  size_t indexOffset = 0;

  // The model at the start of `data`; what follows it is kept.
  [[nodiscard]] static Model parse(Bytes data);
  [[nodiscard]] static Model parse(View data);

  // The texture's bytes, every level; none when the model keeps them outside.
  [[nodiscard]] std::optional<View> textureData(const Texture &texture) const;
  // The wrap modes in s and t of the texture bound in `slot`.
  [[nodiscard]] std::pair<uint16_t, uint16_t> wrap(size_t material, size_t slot) const;
  // The material's record as the model stores it.
  [[nodiscard]] Bytes materialEntry(size_t material) const;
  // The texture of the mesh's first binding slot, -1 for none.
  [[nodiscard]] int textureOf(const Mesh &mesh) const {
    return materials.at(mesh.material)[0];
  }

  // Offset of the shape's record for a slice: its start, then its scale at +4.
  [[nodiscard]] size_t attributeAt(const Shape &shape, Slice slice) const;
  [[nodiscard]] Indices indices(const Shape &shape) const;
  [[nodiscard]] std::vector<Triangle> triangles(const Shape &shape) const;
  // What the shape reads by vertex; the rest are constants or unused.
  [[nodiscard]] Slices arrays(const Shape &shape) const;
  // Every vertex from the shape's start to the slice's end, scaled; none unless an array. Other
  // shapes' vertices may follow the shape's own.
  [[nodiscard]] std::optional<Column> vertices(const Shape &shape, Slice slice) const;
  // vertices() of a slice that is an array of the shape's; throws for another.
  [[nodiscard]] Column column(const Shape &shape, Slice slice) const;
  // vertices(), or the attribute's constant at every vertex.
  [[nodiscard]] Column perVertex(const Shape &shape, Slice slice) const;

  // A shape's triangles replaced. The other shapes keep their data; throws ModelFull when the
  // vertices or indices pass their 16 bits.
  [[nodiscard]] Bytes withShape(size_t shape, const Columns &vertices,
                                const Indices &indices) const;
  // A shape's vertices added to, numbered from endOf(), and its triangles by the old and the new.
  [[nodiscard]] Bytes withAdded(size_t shape, const Columns &vertices,
                                const Indices &indices) const;
  // The number a vertex added to a shape gets: past every slice's end.
  [[nodiscard]] size_t endOf(const Shape &shape) const;
  // The index lists that shapes no longer draw by left out.
  [[nodiscard]] Bytes withIndicesPacked() const;
  // One more mesh, drawn after every other: a copy of `shape`'s layout, in its component types,
  // holding `vertices`, in `material`, which must blend.
  [[nodiscard]] Bytes withMesh(size_t shape, const Bytes &material, const Columns &vertices,
                               const Indices &indices) const;
  // A mesh no longer drawn; its shape and material stay.
  [[nodiscard]] Bytes withoutMesh(size_t mesh) const;
  // Texture `index` drawn from `pixels`, `levels` mip levels in the texture's own format.
  [[nodiscard]] Bytes withImage(size_t index, Size size, int levels, View pixels) const;
  // Texture `index`'s bytes replaced by as many others.
  [[nodiscard]] Bytes withPixels(size_t index, View pixels) const;
  // Texture `index` of `source` held too, byte for byte (so a texture pack replaces it alike), and
  // its index here; one held already is not added twice.
  [[nodiscard]] std::pair<Bytes, size_t> withTexture(const Model &source, size_t index) const;
  // A model of `parts` alone: just their materials and textures, and every 16-bit range its own.
  [[nodiscard]] Bytes alone(std::vector<Part> parts) const;

private:
  struct Replaced {
    Bytes chunk;
    // Length of the chunk it replaces.
    size_t old = 0;
  };
  // Chunks replaced by their starts; those after a grown one move, each keeping its alignment.
  [[nodiscard]] Bytes withChunks(const std::map<size_t, Replaced> &replaced) const;
  // withChunks, with just the textures `kept`, in that order.
  [[nodiscard]] Bytes withTextures(const std::vector<size_t> &kept,
                                   std::map<size_t, Replaced> replaced) const;
  [[nodiscard]] Bytes withPrimitiveSets(const Shape &shape, size_t sets) const;
  // The skeleton-mesh chunk with other mesh and shape chunks.
  [[nodiscard]] Bytes skeletonMeshes(const Bytes &meshes, View shapes) const;
  [[nodiscard]] uint32_t word(size_t at) const {
    return read<uint32_t>(data, at);
  }
};

// A material's record with another texture in a binding slot.
[[nodiscard]] Bytes bound(Bytes material, size_t slot, int texture);
// A material's record drawn as the game draws its decals: blended by its alpha, after the opaque
// meshes, without writing depth, pulled toward the camera over the surface it lies on.
[[nodiscard]] Bytes decal(Bytes material);

} // namespace z3d::setup::cmb
