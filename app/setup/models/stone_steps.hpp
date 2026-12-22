// Stone steps: each stair flight rebuilt as square steps of a chosen rise, wearing our own stone
// (sets/stairs/stone.svg) drawn into the game's stair texture, so one texture and one material
// carry the steps and the game's curbs.
//
// Only textures whose paint reads as stone take this; wood, sand, earth and grass keep the painted
// fold at the same rise.
#pragma once

#include "models/stairs.hpp"
#include "models/stone_texture.hpp"

#include <optional>

namespace z3d::setup::stairs {

// Whether a stair texture's paint reads as stone. A flight that narrows or bends as it climbs does
// not: the stone steps are laid out on a rectangle, the fold follows the paint.
[[nodiscard]] bool readsAsStone(const Profile &steps);

class Stone final : public Style {
public:
  // `textures` must outlive it.
  Stone(double rise, StoneTextures &textures) : Style(rise), textures_(&textures), painted_(rise) {
  }
  [[nodiscard]] bool clearsUnder(const Ramp &ramp) const override;
  [[nodiscard]] std::optional<std::vector<Face>> faces(const Shape &shape) const override;
  [[nodiscard]] Bytes retextured(Bytes data, const cmb::Model &source, size_t texture,
                                 const Paint &paint) const override;
  // The flights' solid faces over each footing, cut at its outline; the painted fold's steps over
  // the ramps whose paint is not stone.
  [[nodiscard]] std::vector<Tread> floor(const std::vector<Footing> &footings,
                                         const std::vector<Ramp> &drawn) const override;

private:
  StoneTextures *textures_;
  Painted painted_;
};

} // namespace z3d::setup::stairs
