// A game's set as we define it: sets/<name>.json of the kit.
#pragma once

#include "base/json.hpp"
#include "base/kit.hpp"
#include "models/bgcheck.hpp"

#include <array>
#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace z3d::setup {

// A game this app has a set for.
inline constexpr uint8_t kMemory64 = 0;
inline constexpr uint8_t kMemory96 = 2;

struct GameName {
  // Names its set, its patch and its decomp.
  std::string_view name;
  std::string_view title;
  bgcheck::Game rules;
  // Its text typeface at the weight the menus use (sets/text), a file of the package's fonts/.
  std::string_view menuFont;
  // The console's memory the game runs with, a mode of its exheader (3dbrew, "NCCH/Extended
  // Header"). Its heap is what the code and the graphics leave: Majora's Mask has Clock Town's
  // sections loaded two at a time (docs/plans/0176-area-changes.md), which its own 64 MB are too
  // tight for.
  uint8_t memoryMode = kMemory64;
};
inline constexpr std::array kGames{
    GameName{"oot3d", "Ocarina of Time 3D", bgcheck::Game::Ocarina, "Arimo-Medium.ttf"},
    GameName{"mm3d", "Majora's Mask 3D", bgcheck::Game::Majora, "Jost-SemiBold.ttf", kMemory96},
};

// The game of that name; throws for another.
[[nodiscard]] const GameName &gameNamed(std::string_view name);

struct PackOf {
  std::string name;
  std::string folder;
  std::string digest;
  // The table of the images moved onto the game's layout, a file of sets/.
  std::optional<std::string> fixes;
};

// A whole decrypted dump of the set's edition, told to the player so they can compare theirs. It is
// not what a dump is judged by: another file of the same code plays too.
struct KnownDump {
  int64_t size = 0;
  std::string crc32;
};

struct GameSet {
  const GameName *game = nullptr;
  std::string titleId;
  // The dump the set is made for, in the player's words.
  std::string dump;
  std::vector<KnownDump> knownDumps;
  // The same title's other edition, which players have too and the set cannot be made from.
  std::string refusedEdition;
  std::string codeDigest;
  std::optional<PackOf> textures;
  // Where the patch's payload starts: the page after the .bss of the code it lies on.
  uint32_t payload = 0;
  // Patterns of texture names: what is drawn with them becomes steps, blades and ivy.
  std::optional<std::string> stairs;
  std::optional<std::string> grass;
  std::optional<std::string> ivy;
  // The moss cards whose stems the app hangs, the opaque cards that paint vines on a climbable
  // wall, and each of those textures' plain wall beside it.
  std::optional<std::string> stems;
  std::optional<std::string> regions;
  json::Value regionWalls;
  // Actor archives whose chain is two crossed cards, and the model in each.
  std::map<std::string, std::string> chains;
  // The other game whose chest the treasure chests take.
  std::optional<std::string> chests;
  // Tables of sets/: the menu textures' edits and the text.
  std::string hud;
  std::string text;

  [[nodiscard]] static GameSet load(const Kit &kit, const GameName &game);
};

} // namespace z3d::setup
