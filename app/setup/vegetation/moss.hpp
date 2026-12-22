// The moss cards under ledges, whose painted stems the app hangs in 3D: each card is cut where its
// stems begin, and each stem painted below the cut hangs from it in the world.
#pragma once

#include "base/bytes.hpp"
#include "vegetation/cards.hpp"
#include "vegetation/instances.hpp"

#include <optional>
#include <regex>
#include <string_view>
#include <vector>

namespace z3d::setup::vegetation {

// A stem painted under the moss, in the world.
struct HangingStem {
  // Top first.
  std::vector<Vec3> points;
  // The way out of the wall, level; none for a card that lies flat.
  Vec3 out{};
  // The card's where it hangs.
  Vec3 color{};
};

// The room with the moss cards cut; none in a room without one.
[[nodiscard]] std::optional<Bytes> cutMoss(const Bytes &room, const std::regex &moss);

// The stems the room's moss cards paint below their cut, each straight down from where the card's
// row leaves the moss, swaying across the card as it is painted.
[[nodiscard]] std::vector<HangingStem> hangingStems(const Bytes &room, const std::regex &moss);

enum class HangingStyle {
  // The stems alone, their leaves smaller and yellower than the ivy's.
  Stems,
  // The ivy's own leaves, the stems longer, each with a strand beside it.
  Ivy,
};
[[nodiscard]] std::vector<Instance> hungStems(const std::vector<HangingStem> &stems,
                                              std::string_view seed, HangingStyle style);

} // namespace z3d::setup::vegetation
