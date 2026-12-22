#include "saves_copy.hpp"

#include "base/file.hpp"

#include <lucent/log.h>
#include <lucent/platform.h>
#include <lucent/text.h>

#include <algorithm>
#include <stdexcept>
#include <string>
#include <system_error>

namespace z3d::app {
namespace {

namespace fs = std::filesystem;

// Where the core keeps the cartridge games' saves in a user folder: <title>/data/<archive>/, with
// the archive's own record beside that folder.
constexpr const char *kTitles = "Azahar/sdmc/Nintendo 3DS/00000000000000000000000000000000/"
                                "00000000000000000000000000000000/title/00040000";
constexpr const char *kData = "data";
constexpr const char *kAside = "data.z3d-new";

// A game that was only started has its archive's record and no file in the archive.
bool hasSave(const fs::path &data) {
  return fs::is_directory(data) &&
         std::ranges::any_of(fs::recursive_directory_iterator(data), [&](const auto &entry) {
           return entry.is_regular_file() && entry.path().parent_path() != data;
         });
}

// Each file is on the disk before the copy takes its place.
void copyFiles(const fs::path &from, const fs::path &to) {
  for (const auto &entry : fs::recursive_directory_iterator(from)) {
    const fs::path target = to / entry.path().lexically_relative(from);
    if (entry.is_directory()) {
      fs::create_directories(target);
      continue;
    }
    const setup::Bytes bytes = setup::readFile(entry.path());
    fs::create_directories(target.parent_path());
    std::string error;
    if (!lucent::platform::write_file_atomically(
            target, {reinterpret_cast<const char *>(bytes.data()), bytes.size()}, error)) {
      throw std::runtime_error("cannot write " + lucent::text::utf8(target) + ": " + error);
    }
  }
}

struct GameCopy {
  // The data folder it is copied from, and the game's folder it goes into.
  fs::path from;
  fs::path title;
};

void copyGame(const GameCopy &copy) {
  const auto &[from, title] = copy;
  const fs::path aside = title / kAside;
  try {
    fs::remove_all(aside);
    copyFiles(from, aside);
    // What is there holds no save (hasSave).
    fs::remove_all(title / kData);
    fs::rename(aside, title / kData);
  } catch (...) {
    std::error_code ignored;
    fs::remove_all(aside, ignored);
    throw;
  }
}

} // namespace

void copySaves(const std::vector<fs::path> &others, const fs::path &user) {
  for (const fs::path &other : others) {
    if (!fs::is_directory(other / kTitles)) {
      continue;
    }
    for (const auto &game : fs::directory_iterator(other / kTitles)) {
      const fs::path title = user / kTitles / game.path().filename();
      if (!hasSave(game.path() / kData) || hasSave(title / kData)) {
        continue;
      }
      copyGame({.from = game.path() / kData, .title = title});
      lucent::info("z3d", "saves: started from a copy of {}",
                   lucent::text::utf8(game.path() / kData));
    }
  }
}

} // namespace z3d::app
