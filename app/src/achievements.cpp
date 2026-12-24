#include "achievements.hpp"

#include "debug_tools.hpp"

#include <lucent/json.h>
#include <lucent/log.h>
#include <lucent/platform.h>

#include <chrono>
#include <fstream>
#include <iterator>
#include <optional>
#include <stdexcept>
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
  return *std::move(document);
}

std::string required(const lucent::json::Value &table, std::string_view key) {
  const lucent::json::Value *value = table.find(key);
  if (value == nullptr || value->string() == nullptr) {
    throw std::runtime_error("an achievement wants \"" + std::string(key) + "\"");
  }
  return *value->string();
}

} // namespace

Achievements::Achievements(Emulator &emulator, const DebugTools &debug,
                           const std::filesystem::path &manifest, std::filesystem::path stored)
    : emulator_(emulator), debug_(debug), stored_(std::move(stored)) {
  const auto document = documentAt(manifest);
  const lucent::json::Value *table = document ? document->find("achievements") : nullptr;
  const lucent::json::Value *list = table != nullptr ? table->find("list") : nullptr;
  if (list == nullptr || list->array() == nullptr) {
    return;
  }
  playing_ = GuestCondition::parse(*table, "playing");
  for (const lucent::json::Value &entry : *list->array()) {
    entries_.push_back({.id = required(entry, "id"),
                        .title = required(entry, "title"),
                        .when = GuestCondition::parse(entry, "when")});
  }
  load();
  frameObservation_ = emulator_.onFrame([this] {
    update();
  });
}

void Achievements::update() {
  if (!allHold(playing_, emulator_)) {
    inPlay_ = false;
    return;
  }
  // A file just loaded, or the Debug menu's doing (a loaded state too): what holds now was not
  // earned.
  const bool given = !inPlay_ || debug_.uses() != debugUses_;
  inPlay_ = true;
  debugUses_ = debug_.uses();
  for (Entry &entry : entries_) {
    const bool holds = allHold(entry.when, emulator_);
    if (holds && !entry.held) {
      if (given) {
        keep(entry, {});
      } else {
        const auto now = std::chrono::system_clock::now().time_since_epoch();
        keep(entry, {.at = std::chrono::duration_cast<std::chrono::seconds>(now).count(),
                     .casual = debugUses_ != 0});
      }
    }
    entry.held = holds;
  }
}

// One had earlier can still be earned in play, and a casual one without the Debug menu.
void Achievements::keep(const Entry &entry, Earned earned) {
  const auto [known, added] = earned_.try_emplace(entry.id, earned);
  if (!added) {
    const Earned &before = known->second;
    const bool better = earned.at != 0 && (before.at == 0 || (before.casual && !earned.casual));
    if (!better) {
      return;
    }
    known->second = earned;
  }
  lucent::info("achievement", "{} ({}){}", entry.id, entry.title,
               earned.at == 0  ? ", had earlier"
               : earned.casual ? ", casual"
                               : "");
  save();
}

void Achievements::load() {
  const auto document = documentAt(stored_);
  const lucent::json::Value *list = document ? document->find("earned") : nullptr;
  if (list == nullptr || list->array() == nullptr) {
    return;
  }
  for (const lucent::json::Value &entry : *list->array()) {
    const lucent::json::Value *at = entry.find("at");
    const lucent::json::Value *casual = entry.find("casual");
    earned_[required(entry, "id")] = {.at = at != nullptr ? at->integer().value_or(0) : 0,
                                      .casual = casual != nullptr && casual->boolean() != nullptr &&
                                                *casual->boolean()};
  }
}

void Achievements::save() const {
  std::string text = "{\"earned\": [";
  for (const char *between = "\n"; const auto &[id, earned] : earned_) {
    text += between;
    text += "  {\"id\": \"" + id + "\", \"at\": " + std::to_string(earned.at) +
            ", \"casual\": " + (earned.casual ? "true" : "false") + "}";
    between = ",\n";
  }
  text += "\n]}\n";
  std::filesystem::create_directories(stored_.parent_path());
  std::string error;
  if (!lucent::platform::write_file_atomically(stored_, text, error)) {
    // The game goes on; the next one earned tries again.
    lucent::error("achievement", "cannot write {}: {}", stored_.string(), error);
  }
}

} // namespace z3d::app
