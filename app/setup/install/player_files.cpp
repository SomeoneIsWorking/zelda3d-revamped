#include "install/player_files.hpp"

#include "base/file.hpp"
#include "base/player_storage.hpp"
#include "base/refused.hpp"
#include "base/work.hpp"
#include "formats/ctr.hpp"
#include "formats/utf8_path.hpp"
#include "install/dump.hpp"

#include <lucent/text.h>

#include <algorithm>
#include <cctype>
#include <iterator>
#include <utility>
#include <vector>

namespace z3d::setup {
namespace {

namespace fs = std::filesystem;

constexpr std::string_view kFolders = "folders.json";
constexpr std::string_view kDumps = "dumps";
constexpr std::string_view kFound = "found";

bool dumpNamed(const fs::path &file) {
  std::string suffix = lucent::text::utf8(file.extension());
  std::ranges::transform(suffix, suffix.begin(), [](unsigned char letter) {
    return static_cast<char>(std::tolower(letter));
  });
  return suffix == ".3ds" || suffix == ".cci";
}

fs::path folderOf(const json::Value &folders, std::string_view key) {
  return utf8Path(json::string(folders, key, ""));
}

std::string everyGame() {
  std::string names;
  for (const GameName &game : kGames) {
    names += (names.empty() ? "" : " or ") + std::string(game.title);
  }
  return names;
}

[[noreturn]] void refuseFolder(const fs::path &folder, const std::string &names) {
  // By its name alone; a drive has none, and a chosen one's is not the player's.
  const fs::path named =
      folder.has_filename() ? folder.filename() : folder.parent_path().filename();
  const std::string shown = isChosen(folder) || named.empty()
                                ? shownFolder(folder)
                                : "\u201C" + lucent::text::utf8(named) + "\u201D";
  throw Refused("No dump of " + names + " is in " + shown +
                "\nChoose the folder that holds the .3ds or .cci files");
}

bool dumpThere(const fs::path &dump) {
  return isChosen(dump) ? openPlayerFile(dump).stream != nullptr : fs::exists(dump);
}

Dumps dumpsOf(const json::Value &folders, std::string_view key) {
  Dumps dumps;
  if (const json::Value *kept = folders.find(key)) {
    for (const auto &[title, file] : json::object(*kept)) {
      const fs::path dump = utf8Path(json::string(file));
      if (dumpThere(dump)) {
        dumps.insert_or_assign(title, dump);
      }
    }
  }
  return dumps;
}

bool playable(const GameSet &set, const fs::path &dump) {
  try {
    (void)readDump(set, dump);
    return true;
  } catch (const Refused &) {
    return false;
  }
}

bool within(const fs::path &path, const fs::path &folder) {
  const fs::path from = path.lexically_relative(folder);
  return !from.empty() && *from.begin() != "..";
}

} // namespace

Dumps dumpsIn(const Kit &kit, const fs::path &folder, const fs::path &except, Depth depth) {
  std::map<std::string, std::vector<fs::path>> found;
  for (const fs::path &file : playerTree(folder, depth, except)) {
    if (!dumpNamed(file)) {
      continue;
    }
    checkAbandoned();
    try {
      found[ctr::Ncch::open(file).titleId()].push_back(file);
    } catch (const Refused &) {
      // Not a dump this app can read: the folder may hold any game.
      continue;
    }
  }
  Dumps dumps;
  for (const GameName &game : kGames) {
    const GameSet set = GameSet::load(kit, game);
    const auto ours = found.find(set.titleId);
    if (ours == found.end()) {
      continue;
    }
    std::vector<fs::path> &files = ours->second;
    std::ranges::stable_sort(files, {}, [](const fs::path &file) {
      return std::distance(file.begin(), file.end());
    });
    auto best = files.begin();
    if (files.size() > 1) {
      best = std::ranges::find_if(files, [&set](const fs::path &file) {
        return playable(set, file);
      });
      if (best == files.end()) {
        best = files.begin();
      }
    }
    dumps.emplace(set.titleId, *best);
  }
  return dumps;
}

PlayerFiles::PlayerFiles(const Kit &kit, fs::path user) : kit_(kit), user_(std::move(user)) {
  if (!fs::exists(user_ / kFolders)) {
    return;
  }
  const json::Value folders = json::load(user_ / kFolders);
  roms_ = folderOf(folders, "roms");
  mods_ = folderOf(folders, "mods");
  handed_ = dumpsOf(folders, kDumps);
  found_ = dumpsOf(folders, kFound);
  if (!roms_.empty() && found_.size() < kGames.size()) {
    // A game the player had no dump of may have come since: a start looks where it is quick to.
    const Dumps more =
        dumpsIn(kit_, roms_, user_, found_.empty() ? Depth::Whole : Depth::FolderAlone);
    const size_t known = found_.size();
    found_.insert(more.begin(), more.end());
    if (found_.size() != known) {
      keep();
    }
  }
  dumps_ = found_;
  for (const auto &[title, dump] : handed_) {
    dumps_.insert_or_assign(title, dump);
  }
}

std::vector<fs::path> PlayerFiles::folders() const {
  std::vector<fs::path> both;
  for (const fs::path &folder : {roms_, mods_}) {
    if (!folder.empty() && (both.empty() || both.front() != folder)) {
      both.push_back(folder);
    }
  }
  return both;
}

void PlayerFiles::takeFolder(const fs::path &folder, Dumps found, const GameName *wanted) {
  if (wanted != nullptr) {
    const bool brings = std::ranges::any_of(found, [this](const auto &dump) {
      return !dumps_.contains(dump.first);
    });
    if (!brings && !found.contains(GameSet::load(kit_, *wanted).titleId)) {
      refuseFolder(folder, std::string(wanted->title));
    }
  }
  if (!found.empty()) {
    bool kept = false;
    for (const auto &[title, dump] : dumps_) {
      if (!found.contains(title) && dumpThere(dump)) {
        found.emplace(title, dump);
        kept = true;
      }
    }
    // The folder of those kept may hold their mods too.
    if (kept && mods_.empty() && !roms_.empty() && !within(roms_, folder)) {
      mods_ = roms_;
    }
    if (!mods_.empty() && within(mods_, folder)) {
      mods_.clear();
    }
    takeDumps(folder, std::move(found));
  } else if (dumps_.empty()) {
    refuseFolder(folder, everyGame());
  } else {
    takeMods(folder);
  }
}

void PlayerFiles::takeRoms(const fs::path &folder) {
  Dumps found = dumpsIn(kit_, folder, user_);
  if (found.empty()) {
    refuseFolder(folder, everyGame());
  }
  takeDumps(folder, std::move(found));
}

void PlayerFiles::takeDumps(const fs::path &folder, Dumps found) {
  roms_ = folder;
  handed_.clear();
  found_ = std::move(found);
  dumps_ = found_;
  keep();
}

void PlayerFiles::takeMods(const fs::path &folder) {
  mods_ = folder;
  keep();
}

void PlayerFiles::takeDump(const GameName &game, const fs::path &file) {
  const GameSet set = GameSet::load(kit_, game);
  if (const auto known = handed_.find(set.titleId);
      known != handed_.end() && known->second == file) {
    return;
  }
  (void)readDump(set, file);
  handed_.insert_or_assign(set.titleId, file);
  dumps_.insert_or_assign(set.titleId, file);
  keep();
}

void PlayerFiles::keep() const {
  std::string text = "{";
  for (const auto &[key, folder] : {std::pair("roms", &roms_), std::pair("mods", &mods_)}) {
    if (!folder->empty()) {
      text += (text.size() > 1 ? ",\n  " : "\n  ") + lucent::text::json_quote(key) + ": " +
              lucent::text::json_quote(lucent::text::utf8(*folder));
    }
  }
  for (const auto &[key, dumps] : {std::pair(kFound, &found_), std::pair(kDumps, &handed_)}) {
    if (dumps->empty()) {
      continue;
    }
    std::string files;
    for (const auto &[title, file] : *dumps) {
      files += (files.empty() ? "" : ", ") + lucent::text::json_quote(title) + ": " +
               lucent::text::json_quote(lucent::text::utf8(file));
    }
    text +=
        (text.size() > 1 ? ",\n  " : "\n  ") + lucent::text::json_quote(key) + ": {" + files + "}";
  }
  text += "\n}\n";
  writeFile(user_ / kFolders, {reinterpret_cast<const uint8_t *>(text.data()), text.size()});
}

} // namespace z3d::setup
