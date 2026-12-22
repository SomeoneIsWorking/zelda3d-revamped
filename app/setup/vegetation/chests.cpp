#include "vegetation/chests.hpp"

#include "base/present.hpp"
#include "base/refused.hpp"
#include "formats/gar.hpp"
#include "formats/lzs.hpp"
#include "formats/pica_texture.hpp"
#include "formats/zar.hpp"
#include "imaging/png.hpp"
#include "vegetation/painting.hpp"

#include <algorithm>
#include <array>
#include <limits>
#include <stdexcept>
#include <string_view>
#include <vector>

namespace z3d::setup::vegetation {
namespace {

constexpr std::string_view kOcarinaModel = "Model/tr_box.cmb";
constexpr std::string_view kMajoraModel = "model/tr_box.cmb";
// The textures of the kind of chest that gives its shapes and the kind that takes them.
constexpr std::string_view kBrown = "t_box_01";
constexpr std::string_view kTreasure = "cmn_tr_tbox";

size_t textureNamed(const cmb::Model &model, std::string_view name) {
  const auto found = std::ranges::find(model.textures, name, &Texture::name);
  if (found == model.textures.end()) {
    throw std::runtime_error(model.name + ": has no texture " + std::string(name));
  }
  return static_cast<size_t>(found - model.textures.begin());
}

// The two shapes drawn with a texture: the lid, which reaches further behind its hinge, first.
std::array<size_t, 2> lidAndBody(const cmb::Model &model, size_t texture) {
  std::vector<std::pair<double, size_t>> shapes;
  for (const cmb::Mesh &mesh : model.meshes) {
    if (model.textureOf(mesh) != static_cast<int>(texture)) {
      continue;
    }
    const auto positions = model.vertices(model.shapes.at(mesh.shape), cmb::Slice::Position);
    double back = std::numeric_limits<double>::infinity();
    for (size_t vertex = 0; positions && vertex < positions->size(); ++vertex) {
      back = std::min(back, (*positions)[vertex][0]);
    }
    shapes.emplace_back(back, mesh.shape);
  }
  if (shapes.size() != 2) {
    throw std::runtime_error(model.name + ": " + std::to_string(shapes.size()) + " shapes wear " +
                             model.textures[texture].name + ", not 2");
  }
  std::ranges::stable_sort(shapes, {}, &std::pair<double, size_t>::first);
  return {shapes[0].second, shapes[1].second};
}

cmb::Columns verticesOf(const cmb::Model &model, const cmb::Shape &shape) {
  cmb::Columns out;
  for (const cmb::Slice slice :
       {cmb::Slice::Position, cmb::Slice::Normal, cmb::Slice::Color, cmb::Slice::Tex0}) {
    auto values = model.vertices(shape, slice);
    if (!values) {
      throw std::runtime_error(model.name + ": the chest lacks what its shapes give");
    }
    out.emplace(slice, std::move(*values));
  }
  return out;
}

int levelsOf(const Texture &texture) {
  int levels = 0;
  Size size{texture.width, texture.height};
  for (size_t held = 0; held < texture.size; ++levels) {
    if (size.width == 0 || size.height == 0) {
      throw Refused("the chest's texture is longer than its levels");
    }
    held += pica::levelSize(size, texture.format);
    size = {size.width / 2, size.height / 2};
  }
  return levels;
}

} // namespace

cmb::Model majoraChest(const Bytes &archive) {
  const Files files = gar::files(lzs::unpacked(archive));
  return cmb::Model::parse(files.at(std::string(kMajoraModel)));
}

Bytes withChest(const Bytes &archive, const cmb::Model &chest) {
  cmb::Model model = cmb::Model::parse(zar::read(archive, kOcarinaModel));
  const size_t theirs = textureNamed(chest, kBrown);
  const size_t ours = textureNamed(model, kTreasure);
  const Texture &image = chest.textures[theirs];
  const Texture &old = model.textures[ours];
  if (image.width != old.width || image.height != old.height || image.format != old.format ||
      image.size != old.size) {
    throw std::runtime_error(image.name + " is not " + old.name + "'s size and format");
  }
  const auto taking = lidAndBody(model, ours);
  const auto giving = lidAndBody(chest, theirs);
  for (size_t part = 0; part < taking.size(); ++part) {
    const cmb::Shape &wanted = chest.shapes.at(giving[part]);
    model = cmb::Model::parse(
        model.withShape(taking[part], verticesOf(chest, wanted), chest.indices(wanted)));
  }
  return zar::replaced(archive, kOcarinaModel,
                       model.withImage(ours, {image.width, image.height}, levelsOf(image),
                                       present(chest.textureData(image), "image of the chest")));
}

std::optional<std::pair<std::string, Bytes>>
chestImage(const cmb::Model &chest, const TexturePack &majoraPack, bool newHash) {
  const Painting painting(chest, chest.textures[textureNamed(chest, kBrown)]);
  const auto found = painting.replacement(majoraPack);
  if (!found) {
    return std::nullopt;
  }
  return std::pair(pica::packName(painting.image, painting.data, painting.texture.format, newHash),
                   writePng(*found));
}

} // namespace z3d::setup::vegetation
