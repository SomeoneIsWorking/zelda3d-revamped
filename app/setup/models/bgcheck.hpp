// The room a scene's collision has in the game: BgCheck_Allocate's grid and memory for a scene, the
// list nodes its triangles take in that grid, and the game's limits on them (decomp/oot3d
// docs/notes/scene_collision.md, decomp/mm3d docs/formats/scene_files.md).
#pragma once

#include "base/bytes.hpp"
#include "models/zsi.hpp"

#include <array>
#include <cstdint>
#include <functional>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <utility>

namespace z3d::setup::bgcheck {

// What the rules read of a game's decomp, by name. A define is its value.
struct Symbols {
  using Table = std::map<std::string, int64_t, std::less<>>;
  Table globals;
  // "Struct.field" to its offset.
  Table offsets;
  Table sizes;
  Table defines;
};

enum class Game : uint8_t { Ocarina, Majora };

// What BgCheck_Allocate gives one scene.
struct Budget {
  // Cells along x, y and z.
  std::array<int64_t, 3> amounts{};
  int64_t memory = 0;
  // The moving collision's list nodes, triangles and vertices, taken from the same memory.
  std::array<int64_t, 3> dyna{};
  // A list length the game's tables fix for the scene; 0 when it follows from the memory.
  int64_t fixedNodes = 0;
};

struct Use {
  // The triangle and cell pairs that touch, and every pair the game tests: its own test lets a few
  // more through than touch (0.3% in the scenes read in game), never more than it tests.
  int64_t nodes = 0;
  int64_t nodesAtMost = 0;
  int64_t nodeLimit = 0;
  int64_t polygons = 0;
  int64_t polygonLimit = 0;

  // What is over its limit, in words; none when the scene fits.
  [[nodiscard]] std::optional<std::string> over() const;
  [[nodiscard]] std::string words() const;
};

// A game's BgCheck_Allocate tables, read from its code at the decomp's addresses.
class Rules {
public:
  Rules(Game game, Symbols symbols, Bytes code);

  // Scene id by the scene file's path in the ROM.
  [[nodiscard]] std::map<std::string, int> sceneIds() const;
  [[nodiscard]] Budget budget(int sceneId, int cameraType) const;
  // The list nodes a scene with `polygons` triangles can use.
  [[nodiscard]] int64_t nodeLimit(const Budget &budget, int64_t polygons) const;
  // The list nodes the scene takes, one per triangle and cell it reaches: the pairs that touch, and
  // all the game tests.
  [[nodiscard]] std::pair<int64_t, int64_t> nodes(const zsi::Scene &scene,
                                                  const std::array<int64_t, 3> &amounts) const;
  [[nodiscard]] Use use(const zsi::Scene &scene, int sceneId) const;

private:
  [[nodiscard]] int64_t define(std::string_view name) const;
  [[nodiscard]] std::array<int64_t, 3> dyna(std::string_view prefix) const;
  // Where a table's entries lie in the code.
  [[nodiscard]] size_t table(std::string_view name) const;

  Game game_;
  Symbols symbols_;
  Bytes code_;
};

} // namespace z3d::setup::bgcheck
