#include "game_library.hpp"

#include "common/string_util.h"
#include "core/loader/loader.h"
#include "core/loader/smdh.h"

#include <lucent/text.h>

#include <cstring>
#include <stdexcept>

namespace z3d::app {
namespace {

// The set's options, in the kit and in the installed set (tools/z3dmods/options.py MANIFEST).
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

GameLibrary GameLibrary::load(const setup::Kit &kit, const setup::PlayerFiles &player) {
  GameLibrary library;
  for (const setup::GameName &known : setup::kGames) {
    const setup::GameSet set = setup::GameSet::load(kit, known);
    const auto dump = player.dumps().find(set.titleId);
    if (dump == player.dumps().end()) {
      continue;
    }
    Game game;
    game.setup.name = known.name;
    game.setup.rom = dump->second;
    // The menus' images at least are ours, whether or not the player has a pack.
    game.setup.customTextures = true;
    game.setup.options =
        std::filesystem::path("Azahar") / "load" / "mods" / set.titleId / kManifest;
    const setup::json::Value manifest =
        kit.table("prebuilt/" + std::string(known.name) + "/" + kManifest);
    game.setup.inputs = setup::json::string(setup::json::at(manifest, "inputs"));
    game.setup.menuFont = known.menuFont;
    readTitle(game);
    library.games_.push_back(std::move(game));
  }
  return library;
}

} // namespace z3d::app
