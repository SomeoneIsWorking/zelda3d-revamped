#include "install/player_mods.hpp"

#include "base/player_storage.hpp"

#include <algorithm>
#include <vector>

namespace z3d::setup {
namespace {

namespace fs = std::filesystem;

constexpr const char *kUnpacked = "unpacked";

// Where the sources lie as files: a chosen folder's are read only out of its archives.
source_check::Places placesOf(const PlayerFiles &player, const fs::path &user) {
  source_check::Places places{.folders = player.folders(), .except = user};
  std::erase_if(places.folders, isChosen);
  places.folders.push_back(user / kUnpacked);
  return places;
}

} // namespace

void unpackPacks(const PlayerFiles &player, const Say &say, const fs::path &user) {
  std::vector<GameSet> games;
  games.reserve(kGames.size());
  for (const GameName &game : kGames) {
    games.push_back(GameSet::load(player.kit(), game));
  }
  const auto wanted = [&games](const fs::path &file) {
    return std::ranges::any_of(games, [&file](const GameSet &game) {
      return game.textures && source_check::packOf(file, game.textures->folder);
    });
  };
  source_check::unpack({.folders = player.folders(), .except = user}, user / kUnpacked, wanted,
                       say);
}

std::optional<fs::path> playerPack(const GameSet &set, const PlayerFiles &player, const Say &say,
                                   const fs::path &user) {
  if (!set.textures) {
    return std::nullopt;
  }
  return source_check::findPack(set.textures->folder, placesOf(player, user), set.textures->name,
                                set.textures->digest, say);
}

} // namespace z3d::setup
