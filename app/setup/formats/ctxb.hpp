// CTXB texture bundles (menu and message art): a header and one texture table.
#pragma once

#include "base/bytes.hpp"
#include "imaging/image.hpp"

#include <cstdint>

namespace z3d::setup::ctxb {

struct Contents {
  // RGBA.
  Image image;
  uint32_t format = 0;
  // The texture as the game holds it, all its levels.
  Bytes pixels;
};

// The bundle's one texture; throws for a bundle of more.
[[nodiscard]] Contents image(View data);
// A bundle of one texture, `pixels` already in the PICA layout of `format`.
[[nodiscard]] Bytes single(View pixels, Size size, uint32_t format);

} // namespace z3d::setup::ctxb
