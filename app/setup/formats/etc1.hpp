// ETC1 and ETC1A4 as the PICA200 holds them: 4x4 blocks as little-endian 64-bit words, ordered in
// 8x8 tiles of four blocks; ETC1A4 puts a word of 4-bit alphas before each block. In a block, texel
// x * 4 + y is the word's bit.
#pragma once

#include "base/bytes.hpp"
#include "imaging/image.hpp"

namespace z3d::setup::etc1 {

// RGBA, opaque without `alpha` (ETC1A4). Sides are multiples of 8.
[[nodiscard]] Image decode(View data, Size size, bool alpha);
// An RGBA image as ETC1, or with `alpha` as ETC1A4 with each alpha in 4 bits.
[[nodiscard]] Bytes encode(const Image &image, bool alpha);

} // namespace z3d::setup::etc1
