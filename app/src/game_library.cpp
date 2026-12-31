#include "game_library.hpp"

#include "common/string_util.h"
#include "core/loader/loader.h"
#include "core/loader/smdh.h"
#include "install/setup.hpp"

#include <lucent/log.h>
#include <lucent/text.h>

#include <cstring>
#include <stdexcept>

namespace z3d::app {
namespace {

// The set's options in the kit (tools/z3dmods/options.py MANIFEST).
constexpr const char *kManifest = "z3d-options.json";

void readTitle(Game &game) {
  const std::string rom = lucent::text::utf8(game.setup.rom);
  const auto loader = Loader::GetLoader(rom);
  std::vector<u8> smdh;
  if (!loader || loader->ReadIcon(smdh) != Loader::ResultStatus::Success ||
      !Loader::IsValidSMDH(smdh)) {
    throw std::runtime_error("no title in " + rom);
  }
  Loader::SMDH data{};
  std::memcpy(&data, smdh.data(), sizeof(data));
  game.title = Common::UTF16BufferToUTF8(data.GetShortTitle(Loader::SMDH::TitleLanguage::English));
}

} // namespace

GameSetup GameLibrary::setupOf(const setup::Kit &kit, const setup::GameName &game,
                               const std::filesystem::path &dump) {
  GameSetup made;
  made.name = game.name;
  made.rom = dump;
  // The menus' images at least are ours, whether or not the player has a pack.
  made.customTextures = true;
  made.options = setup::manifestOf(setup::GameSet::load(kit, game).titleId);
  const setup::json::Value manifest =
      kit.table("prebuilt/" + std::string(game.name) + "/" + kManifest);
  made.inputs = setup::json::string(setup::json::at(manifest, "inputs"));
  made.menuFont = game.menuFont;
  return made;
}

GameLibrary GameLibrary::load(const setup::Kit &kit, const setup::PlayerFiles &player) {
  GameLibrary library;
  for (const setup::GameName &known : setup::kGames) {
    const setup::GameSet set = setup::GameSet::load(kit, known);
    const auto dump = player.dumps().find(set.titleId);
    if (dump == player.dumps().end()) {
      continue;
    }
    Game game;
    game.setup = setupOf(kit, known, dump->second);
    try {
      readTitle(game);
    } catch (const std::exception &e) {
      // A file cut short, say: the picker asks for this game's dump, and the other one plays.
      lucent::error("z3d", "{} is left out: {}", known.title, e.what());
      library.damaged_.emplace_back(known.name);
      continue;
    }
    library.games_.push_back(std::move(game));
  }
  return library;
}

} // namespace z3d::app
