#include "game_library.hpp"

#include "common/string_util.h"
#include "core/loader/loader.h"
#include "core/loader/smdh.h"

#include <lucent/text.h>

#include <cstring>
#include <stdexcept>

namespace z3d::app {
namespace {

constexpr int kLargeIcon = 48;
// The set's options, in the kit and in the installed set (tools/z3dmods/options.py MANIFEST).
constexpr const char *kManifest = "z3d-options.json";

uint32_t rgba(uint16_t rgb565) {
  // A channel's top bits again below it, so its largest value becomes 255.
  const auto fromFive = [](uint32_t value) {
    return (value << 3U) | (value >> 2U);
  };
  const auto fromSix = [](uint32_t value) {
    return (value << 2U) | (value >> 4U);
  };
  const uint32_t packed = rgb565;
  const uint32_t red = fromFive((packed >> 11U) & 0x1FU);
  const uint32_t green = fromSix((packed >> 5U) & 0x3FU);
  const uint32_t blue = fromFive(packed & 0x1FU);
  return 0xFF000000U | (blue << 16U) | (green << 8U) | red;
}

void readSmdh(Game &game) {
  const std::string rom = lucent::text::utf8(game.setup.rom);
  const auto loader = Loader::GetLoader(rom);
  std::vector<u8> smdh;
  if (!loader || loader->ReadIcon(smdh) != Loader::ResultStatus::Success ||
      !Loader::IsValidSMDH(smdh)) {
    throw std::runtime_error("no icon in " + rom);
  }
  Loader::SMDH data{};
  std::memcpy(&data, smdh.data(), sizeof(data));
  game.title = Common::UTF16BufferToUTF8(data.GetShortTitle(Loader::SMDH::TitleLanguage::English));
  for (const u16 pixel : data.GetIcon(true)) {
    game.icon.push_back(rgba(pixel));
  }
  game.iconSize = kLargeIcon;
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
    readSmdh(game);
    library.games_.push_back(std::move(game));
  }
  return library;
}

} // namespace z3d::app
