// Our stone drawn into the games' stair textures.
#pragma once

#include "formats/texture_pack.hpp"
#include "imaging/image.hpp"
#include "models/cmb.hpp"
#include "models/memo.hpp"
#include "models/stair_paint.hpp"

#include <compare>
#include <map>
#include <mutex>
#include <string>
#include <tuple>

namespace z3d::setup::stairs {

// Where the stone sits in a stair texture, in texture coordinates within one tile.
struct StoneRect {
  double lowU = 0.0;
  double highU = 1.0;
  double lowV = 0.0;
  double highV = 1.0;

  auto operator<=>(const StoneRect &) const = default;
  [[nodiscard]] Vec2 at(double s, double v) const {
    return {lowU + s * (highU - lowU), lowV + v * (highV - lowV)};
  }
};
// The widest run of step columns the flights paint, and across it the widest band of rows no other
// triangle of those shapes samples, so they keep the game's paint where they can.
[[nodiscard]] StoneRect stoneRect(const cmb::Model &source, size_t texture, const Profile &steps,
                                  double rise);

// Each stair texture with the stone in its step columns, the curb columns kept: the game's copy in
// the texture's own format and size, and a large copy for the texture pack, named by Azahar's hash
// of the game's copy. Shared by every style's size, and by any thread. `pack`, when there is one,
// must outlive it.
class StoneTextures {
public:
  // `stone` is sets/stairs/stone.svg as drawn.
  StoneTextures(const TexturePack *pack, const Image &stone);

  // `data`'s texture made stone over `rect`. `image` is the texture as the player saw it before.
  [[nodiscard]] Bytes retextured(const Bytes &data, size_t texture, const StoneRect &rect,
                                 const Image &image);
  // The large copies as PNG files, by name. Asked for once nothing is being made.
  [[nodiscard]] const Files &packImages() const {
    return packImages_;
  }

private:
  using Key = std::tuple<std::string, int, int, uint32_t, uint32_t, StoneRect, int, uint64_t>;
  [[nodiscard]] Image composite(const Image &image, const StoneRect &rect, Size size) const;
  [[nodiscard]] Bytes levels(const Texture &texture, const StoneRect &rect, const Image &image);

  const TexturePack *pack_;
  Image stone_;
  Memo<Key, Bytes> made_;
  std::mutex mutex_;
  Files packImages_;
};

} // namespace z3d::setup::stairs
