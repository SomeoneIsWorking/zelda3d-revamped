// A game's set as we define it: sets/<name>.json of the kit.
#pragma once

#include "base/json.hpp"
#include "base/kit.hpp"
#include "formats/mod_download.hpp"
#include "formats/source_check.hpp"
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
struct GameName {
  // Names its set, its patch and its decomp.
  std::string_view name;
  std::string_view title;
  bgcheck::Game rules;
  // Its text typeface at the weight the menus use (sets/text), a file of the package's fonts/.
  std::string_view menuFont;
};
inline constexpr std::array kGames{
    GameName{"oot3d", "Ocarina of Time 3D", bgcheck::Game::Ocarina, "Arimo-Medium.ttf"},
    GameName{"mm3d", "Majora's Mask 3D", bgcheck::Game::Majora, "Jost-SemiBold.ttf"},
};

// The game of that name; throws for another.
[[nodiscard]] const GameName &gameNamed(std::string_view name);

// A mod a set stands on, for a game whose patch is laid out over one: whole files the player has or
// the setup downloads.
struct BaseMod {
  source_check::Source source;
  // Paths in the mod's folder.
  std::string codePatch;
  std::string exheader;
  std::optional<std::string> romfs;
  // Each of those to its SHA-256, a folder's as formats/source_check.hpp takes it.
  std::map<std::string, std::string> digests;
  // For a mod that may be downloaded.
  std::optional<mod_download::Download> download;
};

struct PackOf {
  source_check::Source source;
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
  // None for a game our patch lies on as it is in the dump.
  std::optional<BaseMod> base;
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
