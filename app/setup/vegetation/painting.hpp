// A model's texture as the game paints it, and what the player's texture pack has in its place.
#pragma once

#include "formats/texture_pack.hpp"
#include "imaging/image.hpp"
#include "models/cmb.hpp"

#include <optional>

namespace z3d::setup::vegetation {

struct Painting {
  Texture texture;
  // The texture's first level, which a pack names it by, and it decoded.
  Bytes data;
  Image image;

  // Throws when the model keeps its textures outside.
  Painting(const cmb::Model &model, const Texture &texture);
  [[nodiscard]] Size size() const {
    return image.size;
  }
  [[nodiscard]] std::optional<Image> replacement(const TexturePack &pack) const;
};

} // namespace z3d::setup::vegetation
