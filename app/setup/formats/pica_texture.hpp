// PICA200 textures: to images and back, and the file name a texture pack gives a texture's
// replacement.
//
// Azahar names a texture by a CityHash64 (rasterizer_cache.h ComputeHash). For a pack whose
// pack.json sets `use_new_hash` (Henriko's MM3D pack) it is of the texture's bytes as the game
// holds them. Otherwise (his OoT3D pack, or no pack.json) it is of the texture decoded into its own
// pixel format, rows bottom-up: RGBA4444 keeps its 16-bit words, the others become RGBA8
// (texture_codec.h MortonCopyTile).
#pragma once

#include "base/bytes.hpp"
#include "imaging/image.hpp"

#include <cstdint>
#include <string>

namespace z3d::setup::pica {

// GL formats, as the games' files name them.
inline constexpr uint32_t kRgba4 = 0x80336752;
inline constexpr uint32_t kEtc1 = 0x675A;
inline constexpr uint32_t kEtc1A4 = 0x675B;
// Alpha alone, 4 bits a texel, the low nibble first.
inline constexpr uint32_t kA4 = 0x67616756;
// A byte a texel: intensity in the high nibble, alpha in the low one.
inline constexpr uint32_t kIa4 = 0x67606758;
// Read only, as no pack names one: 5, 6 and 5 bits of red, green and blue.
inline constexpr uint32_t kRgb565 = 0x83636754;

// Whether a texture pack can name a texture of the format: the five above.
[[nodiscard]] bool packed(uint32_t format);

// The bytes of a texture's first level; a game's texture data has its smaller levels after it.
// Throws for a format that is none of the above.
[[nodiscard]] size_t levelSize(Size size, uint32_t format);

// The first level as RGBA; an A4 texture is black under its alpha. Throws for unknown
// formats.
[[nodiscard]] Image decode(View data, Size size, uint32_t format);

// Each channel rounded to sixteen levels.
// 1 channel to kA4.
[[nodiscard]] Bytes encodeA4(const Image &alpha);
// 2 channels, intensity and alpha, to kIa4.
[[nodiscard]] Bytes encodeIa4(const Image &image);
// 4 channels to kRgba4.
[[nodiscard]] Bytes encodeRgba4(const Image &image);

// The hash of the texture decoded: `image` is RGBA.
[[nodiscard]] uint64_t decodedHash(const Image &image, uint32_t format);
// The name a pack gives the replacement of a texture: `data` (its first level), decoded as `image`.
[[nodiscard]] std::string packName(const Image &image, View data, uint32_t format, bool newHash);

} // namespace z3d::setup::pica
