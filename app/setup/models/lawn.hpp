// Lawn grass the app's renderer draws over the rooms' grass (patch/oot3d/lawn_grass.cpp, the core's
// video_core/lawn.h).
//
// Tufts stand over the rooms' green repeating ground (an opaque floor whose texture ground_uv lays
// anywhere and is green), on its gentler faces. A tuft's colour is the ground's vertex colour where
// it stands times its texture's mean colour: the marker's blades are one grey on a white texture in
// the ground's material, and the renderer multiplies the colour the game's shader makes of them by
// the tuft's, stored divided by that grey.
//
// Files, in the romfs:
// - `grass/<scene id>.bin`, a scene's tufts for the app: u32 count, u16 columns, u16 rows, f32 x
// and
//   z of the grid's corner, f32 cell side; a u32 a cell, rows of columns, its first tuft, and one
//   past the last tuft; then the tufts sorted by cell, 16 bytes each: f32 x, y and z of the root,
//   u8 red, green and blue, u8 turn about y in 256ths of a turn.
// - `grass/marker.cmb`: one tuft of grey blades in the lawn's material, in a random order so the
//   renderer's first blades of it are a thinner tuft of the same spread.
#pragma once

#include "base/bytes.hpp"
#include "base/vectors.hpp"

#include <map>
#include <set>
#include <string>
#include <string_view>
#include <vector>

namespace z3d::setup::lawn {

struct Tuft {
  Vec3 root{};
  // The ground's vertex colour times its texture's mean colour.
  Vec3 colour{};
};

// The tufts over a room's lawns; the same `seed` lays the same.
[[nodiscard]] std::vector<Tuft> tufts(View room, std::string_view seed);
// A scene's table of its tufts.
[[nodiscard]] Bytes table(const std::vector<Tuft> &tufts, std::string_view seed);
// The marker, in the material of `room`'s lawn.
[[nodiscard]] Bytes marker(View room);

struct Lawns {
  // By romfs path.
  Files files;
  // The ids of the scenes with a lawn.
  std::set<int> scenes;
  // A line for each.
  std::vector<std::string> lines;
};
// The lawns of `rooms` (by path); `ids` are the scenes' by scene file. Its scenes are made beside
// each other.
[[nodiscard]] Lawns lawns(const Files &rooms, const std::map<std::string, int> &ids);

} // namespace z3d::setup::lawn
