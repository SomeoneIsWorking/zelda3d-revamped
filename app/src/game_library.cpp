#include "game_library.hpp"

#include "common/string_util.h"
#include "core/loader/loader.h"
#include "core/loader/smdh.h"

#include <lucent/json.h>
#include <lucent/text.h>

#include <cstring>
#include <fstream>
#include <iterator>
#include <stdexcept>

namespace z3d::app {
namespace {

constexpr int kLargeIcon = 48;

const std::string &member(const lucent::json::Value &entry, std::string_view key) {
  const lucent::json::Value *value = entry.find(key);
  if (value == nullptr || value->string() == nullptr) {
    throw std::runtime_error("library entry wants a string \"" + std::string(key) + "\"");
  }
  return *value->string();
}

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

GameLibrary GameLibrary::load(const std::filesystem::path &path) {
  std::ifstream file(path);
  const std::string text((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
  std::string error;
  const auto document = lucent::json::parse(text, error);
  if (!document || document->array() == nullptr) {
    throw std::runtime_error("library " + path.string() + " is not a JSON array " + error);
  }
  GameLibrary library;
  for (const lucent::json::Value &entry : *document->array()) {
    Game game;
    game.setup.rom = member(entry, "rom");
    const lucent::json::Value *textures = entry.find("textures");
    game.setup.customTextures =
        textures != nullptr && textures->boolean() != nullptr && *textures->boolean();
    if (const lucent::json::Value *options = entry.find("options");
        options != nullptr && options->string() != nullptr) {
      game.setup.options = *options->string();
    }
    if (const lucent::json::Value *inputs = entry.find("inputs");
        inputs != nullptr && inputs->string() != nullptr) {
      game.setup.inputs = *inputs->string();
    }
    if (const lucent::json::Value *font = entry.find("font");
        font != nullptr && font->string() != nullptr) {
      game.setup.menuFont = *font->string();
    }
    readSmdh(game);
    library.games_.push_back(std::move(game));
  }
  return library;
}

} // namespace z3d::app
