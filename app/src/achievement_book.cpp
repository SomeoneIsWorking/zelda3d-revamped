#include "achievement_book.hpp"

#include <lucent/json.h>
#include <lucent/log.h>
#include <lucent/platform.h>
#include <lucent/text.h>

#include <fstream>
#include <iterator>
#include <optional>
#include <stdexcept>
#include <string_view>
#include <utility>

namespace z3d::app {
namespace {

// The table in a file; none without the file.
std::optional<lucent::json::Value> documentAt(const std::filesystem::path &path) {
  std::ifstream file(path);
  if (!file) {
    return std::nullopt;
  }
  const std::string text((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
  std::string error;
  auto document = lucent::json::parse(text, error);
  if (!document) {
    throw std::runtime_error(path.string() + " is not JSON " + error);
  }
  return document;
}

std::string required(const lucent::json::Value &table, std::string_view key) {
  const lucent::json::Value *value = table.find(key);
  if (value == nullptr || value->string() == nullptr) {
    throw std::runtime_error("an achievement wants \"" + std::string(key) + "\"");
  }
  return *value->string();
}

bool flag(const lucent::json::Value &table, std::string_view key) {
  const lucent::json::Value *value = table.find(key);
  return value != nullptr && value->boolean() != nullptr && *value->boolean();
}

// Written beside the file, then renamed onto it. The game goes on without: the next one earned
// writes all of it again.
void write(const std::filesystem::path &path, const std::string &text) {
  std::error_code none;
  std::filesystem::create_directories(path.parent_path(), none);
  std::string error;
  if (!lucent::platform::write_file_atomically(path, text, error)) {
    lucent::error("achievement", "cannot write {}: {}", path.string(), error);
  }
}

} // namespace

AchievementBook::AchievementBook(const std::vector<Source> &sources, Files files)
    : files_(std::move(files)) {
  for (const Source &source : sources) {
    const auto document = documentAt(source.manifest);
    const lucent::json::Value *table = document ? document->find("achievements") : nullptr;
    const lucent::json::Value *list = table != nullptr ? table->find("list") : nullptr;
    if (list == nullptr || list->array() == nullptr) {
      continue;
    }
    Game game{.name = required(*table, "game"),
              .icons = source.set / required(*table, "icons"),
              .playing = GuestCondition::parse(*table, "playing"),
              .list = {},
              .earned = {}};
    for (const lucent::json::Value &entry : *list->array()) {
      game.list.push_back({.id = required(entry, "id"),
                           .title = required(entry, "title"),
                           .text = required(entry, "text"),
                           .art = required(entry, "art"),
                           .secret = flag(entry, "secret"),
                           .when = GuestCondition::parse(entry, "when")});
    }
    load(game);
    order_.push_back(source.set);
    games_.emplace(source.set, std::move(game));
  }
  writeOpenSu();
}

const AchievementBook::Game *AchievementBook::game(const std::filesystem::path &set) const {
  const auto found = games_.find(set);
  return found != games_.end() ? &found->second : nullptr;
}

const AchievementBook::Game *AchievementBook::named(const std::string &name) const {
  for (const auto &[set, game] : games_) {
    if (game.name == name) {
      return &game;
    }
  }
  return nullptr;
}

bool AchievementBook::keep(const Game &game, const Achievement &achievement, Earned earned) {
  Game *known = nullptr;
  for (auto &[set, one] : games_) {
    if (&one == &game) {
      known = &one;
    }
  }
  if (known == nullptr) {
    throw std::logic_error("an achievement of a game the book has not");
  }
  const auto [entry, added] = known->earned.try_emplace(achievement.id, earned);
  const Earned before = added ? Earned{} : entry->second;
  if (!added) {
    const bool better = earned.at != 0 && (before.at == 0 || (before.casual && !earned.casual));
    if (!better) {
      return false;
    }
    entry->second = earned;
  }
  lucent::info("achievement", "{} ({}){}", achievement.id, achievement.title,
               earned.at == 0  ? ", had earlier"
               : earned.casual ? ", casual"
                               : "");
  save(*known);
  writeOpenSu();
  return earned.at != 0 && before.at == 0;
}

void AchievementBook::load(Game &game) const {
  const auto document = documentAt(files_.kept / (game.name + ".json"));
  const lucent::json::Value *list = document ? document->find("earned") : nullptr;
  if (list == nullptr || list->array() == nullptr) {
    return;
  }
  for (const lucent::json::Value &entry : *list->array()) {
    const lucent::json::Value *at = entry.find("at");
    game.earned[required(entry, "id")] = {.at = at != nullptr ? at->integer().value_or(0) : 0,
                                          .casual = flag(entry, "casual")};
  }
}

void AchievementBook::save(const Game &game) const {
  std::string text = "{\"earned\": [";
  for (const char *between = "\n"; const auto &[id, earned] : game.earned) {
    text += between;
    text += "  {\"id\": " + lucent::text::json_quote(id) +
            ", \"at\": " + std::to_string(earned.at) +
            ", \"casual\": " + (earned.casual ? "true" : "false") + "}";
    between = ",\n";
  }
  text += "\n]}\n";
  write(files_.kept / (game.name + ".json"), text);
}

void AchievementBook::writeOpenSu() const {
  if (files_.openSu.empty()) {
    return;
  }
  using lucent::text::json_quote;
  std::string text = "{\"achievements\": [";
  const char *between = "\n";
  for (const std::filesystem::path &set : order_) {
    const Game &game = games_.at(set);
    for (const Achievement &one : game.list) {
      text += between;
      text += "  {\"id\": " + json_quote(one.id) + ", \"title\": " + json_quote(one.title) +
              ", \"text\": " + json_quote(one.text);
      if (one.secret) {
        text += ", \"secret\": true";
      }
      const std::filesystem::path picture = game.icons / (one.art + ".png");
      std::error_code none;
      if (std::filesystem::exists(picture, none)) {
        text += ", \"picture\": " +
                json_quote(lucent::text::utf8(std::filesystem::absolute(picture, none)));
      }
      if (const auto earned = game.earned.find(one.id); earned != game.earned.end()) {
        text += ", \"unlocked\": " + std::to_string(earned->second.at);
      }
      text += '}';
      between = ",\n";
    }
  }
  text += "\n]}\n";
  write(files_.openSu, text);
}

} // namespace z3d::app
