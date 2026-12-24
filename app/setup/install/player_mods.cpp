#include "install/player_mods.hpp"

#include "base/player_storage.hpp"
#include "base/refused.hpp"
#include "formats/mod_download.hpp"

namespace z3d::setup {
namespace {

namespace fs = std::filesystem;

fs::path baseMod(const GameSet &set, const fs::path &mods, const Say &say, const fs::path &user) {
  const BaseMod &base = set.base;
  try {
    return source_check::findFiles(mods, base.source, base.codePatch, base.digests);
  } catch (const Refused &) {
    if (!base.download) {
      throw;
    }
  }
  return mod_download::fetched(user / "downloads" / set.titleId, base.source, base.codePatch,
                               base.digests, *base.download, say);
}

} // namespace

PlayerMods playerMods(const GameSet &set, const fs::path &mods, const Say &say,
                      const fs::path &user) {
  fs::path searched = mods;
  if (isChosen(mods)) {
    searched = user / "unpacked";
    source_check::unpackChosen(mods, searched, say);
  } else if (fs::is_directory(mods)) {
    source_check::unpack(mods, say);
  }
  PlayerMods found{.base = baseMod(set, searched, say, user), .textures = {}};
  if (set.textures) {
    found.textures = source_check::findPack(set.textures->folder, searched, set.textures->source,
                                            set.textures->digest);
  }
  return found;
}

} // namespace z3d::setup
