#include "install/game_set.hpp"

#include <algorithm>
#include <charconv>
#include <stdexcept>

namespace z3d::setup {
namespace {

std::optional<std::string> maybe(const json::Value &table, std::string_view key) {
  const json::Value *value = table.find(key);
  return value == nullptr ? std::nullopt : std::optional(json::string(*value));
}

std::map<std::string, std::string> strings(const json::Value *table) {
  std::map<std::string, std::string> found;
  if (table != nullptr) {
    for (const auto &[key, value] : json::object(*table)) {
      found.emplace(key, json::string(value));
    }
  }
  return found;
}

uint32_t address(const std::string &text) {
  constexpr std::string_view kHex = "0x";
  uint32_t value = 0;
  const char *end = text.data() + text.size();
  if (!text.starts_with(kHex) ||
      std::from_chars(text.data() + kHex.size(), end, value, 16).ptr != end) {
    throw std::runtime_error(text + " is not an address");
  }
  return value;
}

source_check::Source sourceOf(const json::Value &table) {
  return {.name = json::string(json::at(table, "name")),
          .origin = json::string(json::at(table, "from"))};
}

std::vector<KnownDump> dumpsOf(const json::Value &table) {
  std::vector<KnownDump> found;
  for (const json::Value &dump : json::array(table)) {
    found.push_back({.size = json::integer(json::at(dump, "size")),
                     .crc32 = json::string(json::at(dump, "crc32"))});
  }
  return found;
}

BaseMod baseMod(const json::Value &table) {
  BaseMod base{.source = sourceOf(table),
               .codePatch = json::string(json::at(table, "code_patch")),
               .exheader = json::string(json::at(table, "exheader")),
               .romfs = maybe(table, "romfs"),
               .digests = strings(&json::at(table, "sha256")),
               .download = {}};
  if (const json::Value *download = table.find("download")) {
    base.download = mod_download::Download{.files = strings(download->find("files")),
                                           .archive = json::string(*download, "archive", ""),
                                           .digest = json::string(*download, "sha256", ""),
                                           .folder = json::string(*download, "folder", "")};
  }
  if (base.digests.size() != (base.romfs ? 3U : 2U) || !base.digests.contains(base.codePatch) ||
      !base.digests.contains(base.exheader) ||
      (base.romfs && !base.digests.contains(*base.romfs))) {
    throw std::runtime_error("the base mod's hashes do not cover exactly its files");
  }
  return base;
}

} // namespace

const GameName &gameNamed(std::string_view name) {
  const auto *const found = std::ranges::find(kGames, name, &GameName::name);
  if (found == kGames.end()) {
    throw std::invalid_argument("no set for a game named " + std::string(name));
  }
  return *found;
}

GameSet GameSet::load(const Kit &kit, const GameName &game) {
  const json::Value table = kit.table("sets/" + std::string(game.name) + ".json");
  GameSet set{.game = &game,
              .titleId = json::string(json::at(table, "title_id")),
              .dump = json::string(json::at(table, "dump")),
              .knownDumps = dumpsOf(json::at(table, "dumps")),
              .refusedEdition = json::string(json::at(table, "refused_edition")),
              .codeDigest = json::string(json::at(table, "code_sha256")),
              .base = {},
              .textures = {},
              .payload = address(json::string(json::at(table, "payload"))),
              .stairs = maybe(table, "stairs"),
              .grass = maybe(table, "grass"),
              .ivy = maybe(table, "ivy"),
              .stems = {},
              .regions = {},
              .regionWalls = json::Value(json::Object()),
              .chains = strings(table.find("chains")),
              .chests = maybe(table, "chests"),
              .hud = json::string(json::at(table, "hud")),
              .text = json::string(json::at(table, "text"))};
  if (const json::Value *base = table.find("base")) {
    set.base = baseMod(*base);
  }
  if (const json::Value *pack = table.find("textures")) {
    set.textures = PackOf{.source = sourceOf(*pack),
                          .folder = json::string(json::at(*pack, "folder")),
                          .digest = json::string(json::at(*pack, "sha256")),
                          .fixes = maybe(*pack, "fixes")};
  }
  if (const json::Value *vines = table.find("vines")) {
    set.stems = maybe(*vines, "stems");
    set.regions = maybe(*vines, "regions");
    if (const json::Value *walls = vines->find("region_walls")) {
      set.regionWalls = *walls;
    }
  }
  return set;
}

} // namespace z3d::setup
