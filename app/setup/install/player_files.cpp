#include "install/player_files.hpp"

#include "base/file.hpp"
#include "base/player_storage.hpp"
#include "base/refused.hpp"
#include "formats/ctr.hpp"

#include <lucent/text.h>

#include <algorithm>
#include <cctype>
#include <set>
#include <utility>
#include <vector>

namespace z3d::setup {
namespace {

namespace fs = std::filesystem;

constexpr std::string_view kFolders = "folders.json";

bool dumpNamed(const fs::path &file) {
  std::string suffix = lucent::text::utf8(file.extension());
  std::ranges::transform(suffix, suffix.begin(), [](unsigned char letter) {
    return static_cast<char>(std::tolower(letter));
  });
  return suffix == ".3ds" || suffix == ".cci";
}

// The files that lie in `folder` itself, sorted; none when there is no such folder.
std::vector<fs::path> filesOf(const fs::path &folder) {
  std::vector<fs::path> files;
  if (isChosen(folder)) {
    files = chosenFiles(folder);
    std::erase_if(files, [&folder](const fs::path &file) {
      return file.parent_path() != folder;
    });
  } else if (fs::is_directory(folder)) {
    for (const auto &entry : fs::directory_iterator(folder)) {
      if (entry.is_regular_file()) {
        files.push_back(entry.path());
      }
    }
  }
  std::ranges::sort(files);
  return files;
}

fs::path folderOf(const json::Value &folders, std::string_view key) {
  const std::string text = json::string(folders, key, "");
  return {std::u8string(text.begin(), text.end())};
}

} // namespace

std::map<std::string, fs::path> dumpsIn(const Kit &kit, const fs::path &folder) {
  std::map<std::string, fs::path> found;
  std::set<std::string> ours;
  for (const GameName &game : kGames) {
    ours.insert(GameSet::load(kit, game).titleId);
  }
  for (const fs::path &file : filesOf(folder)) {
    if (!dumpNamed(file)) {
      continue;
    }
    try {
      const std::string title = ctr::Ncch::open(file).titleId();
      if (ours.contains(title)) {
        found.try_emplace(title, file);
      }
    } catch (const Refused &) {
      // Not a dump this app can read: the folder may hold any game.
      continue;
    }
  }
  return found;
}

PlayerFiles::PlayerFiles(const Kit &kit, fs::path user) : kit_(kit), user_(std::move(user)) {
  if (!fs::exists(user_ / kFolders)) {
    return;
  }
  const json::Value folders = json::load(user_ / kFolders);
  roms_ = folderOf(folders, "roms");
  mods_ = folderOf(folders, "mods");
  dumps_ = dumpsIn(kit_, roms_);
}

void PlayerFiles::takeRoms(const fs::path &folder) {
  auto dumps = dumpsIn(kit_, folder);
  if (dumps.empty()) {
    std::string names;
    for (const GameName &game : kGames) {
      names += (names.empty() ? "" : " or ") + std::string(game.title);
    }
    throw Refused("No dump of " + names + " is in " + shownFolder(folder) +
                  "\nChoose the folder that holds your .3ds or .cci files");
  }
  roms_ = folder;
  dumps_ = std::move(dumps);
  keep();
}

void PlayerFiles::takeMods(const fs::path &folder) {
  mods_ = folder;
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
  text += "\n}\n";
  writeFile(user_ / kFolders, {reinterpret_cast<const uint8_t *>(text.data()), text.size()});
}

} // namespace z3d::setup
