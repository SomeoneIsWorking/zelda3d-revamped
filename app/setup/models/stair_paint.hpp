// Where the games' stair textures paint their steps.
#pragma once

#include "formats/texture_pack.hpp"
#include "imaging/image.hpp"
#include "models/cmb.hpp"
#include "models/memo.hpp"

#include <cstdint>
#include <memory>
#include <tuple>

namespace z3d::setup::stairs {

// In steps along v going uphill.
struct Profile {
  int stepsPerTile = 0;
  // Phase of the bottom of a riser (the crease with the tread below), in steps.
  double crease = 0.0;
  // Fraction of a step the riser takes.
  double riser = 0.0;
  // The steps lie between these u (fractions of the tile); outside are the curbs painted along the
  // sides, which stay flat on the ramp.
  double first = 0.0;
  double last = 1.0;
  // The step columns' mean colour: its hue in degrees and its saturation.
  double hue = 0.0;
  double saturation = 0.0;
  // Whether a flight that wears it has sides that run askew of its climb.
  bool askew = false;

  bool operator==(const Profile &) const = default;
};

struct Paint {
  // The texture as the player sees it: the pack's replacement when it has one.
  std::shared_ptr<const Image> image;
  Profile profile;
};

// The stair textures of a game's models, each read once, for any thread. `pack`, when there is one,
// must outlive it.
class Paints {
public:
  explicit Paints(const TexturePack *pack) : pack_(pack) {
  }
  [[nodiscard]] Paint of(const cmb::Model &model, size_t texture);

private:
  const TexturePack *pack_;
  // By the first level's hash, its sides and its format.
  Memo<std::tuple<uint64_t, int, int, uint32_t>, Paint> read_;
};

} // namespace z3d::setup::stairs
