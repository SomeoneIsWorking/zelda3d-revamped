// The room a scene's collision has in the game: BgCheck_Allocate's grid and memory for a scene, the
// list nodes its triangles take in that grid, and the game's limits on them (decomp/oot3d
// docs/notes/scene_collision.md, decomp/mm3d docs/formats/scene_files.md).
#pragma once

#include "base/bytes.hpp"
#include "base/kit.hpp"
#include "models/zsi.hpp"

#include <array>
#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace z3d::setup::bgcheck {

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
  [[nodiscard]] Budget budget(const zsi::Scene &scene, int sceneId) const;
  // The list nodes a scene with `polygons` triangles can use.
  [[nodiscard]] int64_t nodeLimit(const Budget &budget, int64_t polygons) const;
  // The list nodes the scene takes, one per triangle and cell it reaches: the pairs that touch, and
  // all the game tests.
  [[nodiscard]] std::pair<int64_t, int64_t> nodes(const zsi::Scene &scene,
                                                  const std::array<int64_t, 3> &amounts) const;
  [[nodiscard]] Use use(const zsi::Scene &scene, int sceneId) const;

private:
  // Three defines that end so, after `prefix`.
  [[nodiscard]] std::array<int64_t, 3> three(const std::string &prefix,
                                             const std::array<const char *, 3> &ends) const;
  // One of the game's tables: its name, and the define that has its length.
  struct Table {
    std::string_view name;
    std::string_view count;
  };
  // A table's entries, `size` bytes each.
  template <typename Entry>
  [[nodiscard]] std::vector<Entry> entries(const Table &table, size_t size = sizeof(Entry)) const;

  Game game_;
  Symbols symbols_;
  Bytes code_;
};

} // namespace z3d::setup::bgcheck
