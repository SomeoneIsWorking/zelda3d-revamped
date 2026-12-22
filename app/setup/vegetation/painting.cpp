#include "vegetation/painting.hpp"

#include "formats/pica_texture.hpp"
#include "imaging/png.hpp"

#include <stdexcept>

namespace z3d::setup::vegetation {

Painting::Painting(const cmb::Model &model, const Texture &texture) : texture(texture) {
  const auto levels = model.textureData(texture);
  if (!levels) {
    throw std::runtime_error(texture.name + ": lies outside its model");
  }
  const Size size{texture.width, texture.height};
  const View first = slice(*levels, 0, pica::levelSize(size, texture.format));
  data.assign(first.begin(), first.end());
  image = pica::decode(data, size, texture.format);
}

std::optional<Image> Painting::replacement(const TexturePack &pack) const {
  const auto file = pack.replacement(image, data, texture.format);
  return file ? std::optional(readPng(*file)) : std::nullopt;
}

} // namespace z3d::setup::vegetation
