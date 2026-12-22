// OoT3D's treasure chests as MM3D's: its lid and body with their own texture, from the player's own
// MM3D dump, and its texture pack's image of that texture.
//
// Both games' chest is one model: the same pivots, axes and size, a lid and a body a kind of chest.
// OoT3D's treasure kind takes the shapes of MM3D's brown one and keeps its own material, so the
// game opens, lights and fades it as before; the boss key's chest stays OoT3D's.
#pragma once

#include "base/bytes.hpp"
#include "formats/texture_pack.hpp"
#include "models/cmb.hpp"

#include <optional>
#include <string>
#include <utility>

namespace z3d::setup::vegetation {

// The archives with each game's chests, in its RomFS.
inline constexpr const char *kOcarinaChests = "actor/zelda_box.zar";
inline constexpr const char *kMajoraChests = "actors/zelda2_box.gar.lzs";

// MM3D's chest, from its archive as the game stores it.
[[nodiscard]] cmb::Model majoraChest(const Bytes &archive);
// OoT3D's archive with its treasure chest drawn as `chest`'s brown one.
[[nodiscard]] Bytes withChest(const Bytes &archive, const cmb::Model &chest);
// The image MM3D's pack has of the chest, by the file name it takes in OoT3D's pack, which names by
// `newHash`; none without one.
[[nodiscard]] std::optional<std::pair<std::string, Bytes>>
chestImage(const cmb::Model &chest, const TexturePack &majoraPack, bool newHash);

} // namespace z3d::setup::vegetation
