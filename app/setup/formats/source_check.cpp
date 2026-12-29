#include "formats/source_check.hpp"

#include "base/player_storage.hpp"
#include "base/player_tree.hpp"
#include "base/work.hpp"
#include "formats/archive.hpp"
#include "formats/digest.hpp"
#include "formats/unreadable.hpp"
#include "formats/utf8_path.hpp"

#include <lucent/log.h>
#include <lucent/text.h>

#include <algorithm>
#include <set>
#include <utility>
#include <vector>

namespace z3d::setup::source_check {
namespace {

namespace fs = std::filesystem;
using lucent::text::utf8;

std::vector<fs::path> filesIn(const Places &places) {
  std::vector<fs::path> found;
  for (const fs::path &folder : places.folders) {
    const std::vector<fs::path> files = playerTree(folder, Depth::Whole, places.except);
    found.insert(found.end(), files.begin(), files.end());
  }
  return found;
}

void unpackOnce(const fs::path &archive, const Say &say, const fs::path &target) {
  if (fs::exists(target)) {
    return;
  }
  const std::string name = utf8(archive.filename());
  say("Unpacking " + name);
  // Whole under its own name only: an unpacking that stopped is done again.
  fs::path partial = target;
  partial += ".partial";
  fs::remove_all(partial);
  fs::create_directories(partial.parent_path());
  try {
    unpackArchive(archive, partial);
  } catch (const Unreadable &error) {
    fs::remove_all(partial);
    say(name + " does not open here: " + error.what());
    return;
  }
  fs::rename(partial, target);
}

} // namespace

std::string digest(const fs::path &path) {
  if (fs::is_regular_file(path)) {
    return sha256File(path);
  }
  std::vector<std::pair<std::string, fs::path>> files;
  for (const auto &entry : fs::recursive_directory_iterator(path)) {
    if (entry.is_regular_file()) {
      const std::u8string name = entry.path().lexically_relative(path).generic_u8string();
      files.emplace_back(std::string(name.begin(), name.end()), entry.path());
    }
  }
  std::sort(files.begin(), files.end());
  const auto lines = each(files, [](const auto &file) {
    return sha256File(file.second) + "  " + file.first + "\n";
  });
  std::string listing;
  for (const std::string &line : lines) {
    listing += line;
  }
  return sha256(View(reinterpret_cast<const uint8_t *>(listing.data()), listing.size()));
}

void unpack(const Places &places, const fs::path &into,
            const std::function<bool(const fs::path &file)> &wanted, const Say &say) {
  for (const fs::path &folder : places.folders) {
    for (const fs::path &archive : playerTree(folder, Depth::Whole, places.except)) {
      const auto stem = archiveStem(utf8(archive.filename()));
      if (!stem) {
        continue;
      }
      const fs::path named = utf8Path(*stem);
      const fs::path target =
          (into / archive.parent_path().lexically_relative(folder) / named).lexically_normal();
      if (fs::exists(target) || (!isChosen(archive) && fs::exists(archive.parent_path() / named))) {
        continue;
      }
      try {
        if (archiveHolds(archive, [&](std::string_view name) {
              return wanted(named / utf8Path(name));
            })) {
          unpackOnce(archive, say, target);
        }
      } catch (const Unreadable &error) {
        lucent::info("install", "{} does not open here: {}", utf8(archive.filename()),
                     error.what());
      }
    }
  }
}

std::optional<fs::path> packOf(const fs::path &file, std::string_view named) {
  const std::string name = utf8(file.filename());
  if (!name.starts_with("tex1_") || !name.ends_with(".png")) {
    return std::nullopt;
  }
  const fs::path folder = utf8Path(named);
  for (fs::path at = file.parent_path(); at.has_filename(); at = at.parent_path()) {
    if (at.filename() == folder) {
      return at;
    }
  }
  return std::nullopt;
}

std::optional<fs::path> findPack(std::string_view named, const Places &places,
                                 const std::string &name, std::string_view expected,
                                 const Say &say) {
  std::set<fs::path> packs;
  for (const fs::path &file : filesIn(places)) {
    if (auto pack = packOf(file, named)) {
      packs.insert(*std::move(pack));
    }
  }
  for (const fs::path &pack : packs) {
    if (digest(pack) == expected) {
      return pack;
    }
  }
  if (!packs.empty()) {
    say("The texture pack in " + utf8(*packs.begin()) + " is not used: " + name +
        " is not the version this setup was made for");
  }
  return std::nullopt;
}

} // namespace z3d::setup::source_check
