// The painted vines hidden under the ivy: replacement images of the climbable cards, which the app
// selects while it draws the ivy.
#pragma once

#include "base/bytes.hpp"
#include "formats/texture_pack.hpp"
#include "vegetation/cards.hpp"

namespace z3d::setup::vegetation {

// The pack's variant they are (app/src/vine_host.hpp's kIvyTextureVariant).
inline constexpr const char *kIvyVariant = "vines-ivy";

// By file name. A card cut out by its alpha is cleared to nothing where its walls wear it, so the
// room's own wall shows between the leaves; the plants on the floor that wear the same texture
// stay. An opaque card's patch is painted over with the plain wall beside it. `rooms` are the
// game's with patchRooms' in place of theirs; `pack` may be null, and the game's own paintings are
// used then and where the pack has none.
[[nodiscard]] Files hiddenCards(const Files &rooms, const VineNames &names,
                                const TexturePack *pack);

} // namespace z3d::setup::vegetation
