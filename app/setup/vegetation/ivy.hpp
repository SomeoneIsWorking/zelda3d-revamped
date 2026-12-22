// The files of the ivy and the hanging stems the app's renderer draws over a game's vine cards.
#pragma once

#include "base/bytes.hpp"
#include "vegetation/cards.hpp"

#include <map>
#include <set>
#include <string>

namespace z3d::setup::vegetation {

struct IvyFiles {
  // By romfs path: the marker, a scene's ivy with its hanging stems as ivy (`ivy/<scene id>.bin`),
  // and its hanging stems alone (`ivy/hang/<scene id>.bin`), drawn in every vine style but Ivy.
  Files files;
  // The scene ids with each.
  std::set<int> ivy;
  std::set<int> hanging;
};

// `rooms` are the game's with patchRooms' in place of theirs, `sceneIds` the ids by scene file.
[[nodiscard]] IvyFiles ivyFiles(const Files &rooms, const VineNames &names,
                                const std::map<std::string, int> &sceneIds);

inline constexpr const char *kVineScenes = "vines/scenes.bin";
// The table at kVineScenes, a byte a scene id: which have ivy, hanging stems and a lawn.
[[nodiscard]] Bytes vineScenes(const std::set<int> &ivy, const std::set<int> &hanging,
                               const std::set<int> &lawn);

} // namespace z3d::setup::vegetation
