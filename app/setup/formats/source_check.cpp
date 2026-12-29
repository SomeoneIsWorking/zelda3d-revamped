#include "formats/source_check.hpp"

#include "base/player_storage.hpp"
#include "base/player_tree.hpp"
#include "base/refused.hpp"
#include "base/work.hpp"
#include "formats/archive.hpp"
#include "formats/digest.hpp"
#include "formats/unreadable.hpp"
#include "formats/utf8_path.hpp"

#include <lucent/log.h>
#include <lucent/text.h>

#include <algorithm>
#include <iterator>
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

std::string joined(const std::vector<std::string> &names) {
  std::string out;
  for (const std::string &name : names) {
    out += (out.empty() ? "" : ", ") + name;
  }
  return out;
}

// An archive the setup never opens.
bool unopened(const fs::path &file) {
  const std::string lower = lucent::text::ascii_lower(utf8(file.filename()));
  return lower.ends_with(".rar") || lower.ends_with(".tar.bz2");
}

[[noreturn]] void refuse(std::string lines, const Places &places, const Source &source) {
  constexpr size_t kNamed = 3;
  lines += "\nGet it from " + source.origin + "\nLeave the download in your games folder";
  std::vector<std::string> archives;
  for (const fs::path &file : filesIn(places)) {
    if (unopened(file)) {
      archives.push_back(utf8(file.filename()));
    }
  }
  if (!archives.empty()) {
    const size_t more = archives.size() - std::min(archives.size(), kNamed);
    archives.resize(archives.size() - more);
    lines += "\nThis setup cannot open " + joined(archives) +
             (more == 0 ? "" : " and " + std::to_string(more) + " more") +
             ": if it is in there, unpack it yourself";
  }
  throw Refused(lines);
}

std::string otherVersion(const Source &source) {
  return source.name + " is not the version this setup was made for";
}

// A candidate's entries that are not the set's.
struct Faults {
  std::vector<std::string> different;
  std::vector<std::string> missing;
  [[nodiscard]] size_t count() const {
    return different.size() + missing.size();
  }
};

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

fs::path findFiles(const Places &places, const Source &source, std::string_view anchor,
                   const std::map<std::string, std::string> &expected) {
  const fs::path file = utf8Path(anchor);
  std::optional<Faults> least;
  for (const fs::path &found : filesIn(places)) {
    if (found.filename() != file.filename()) {
      continue;
    }
    fs::path root = found;
    for (auto depth = std::distance(file.begin(), file.end()); depth != 0; --depth) {
      root = root.parent_path();
    }
    if (!fs::is_regular_file(root / file)) {
      continue;
    }
    Faults faults;
    for (const auto &[entry, wanted] : expected) {
      const fs::path path = root / utf8Path(entry);
      if (!fs::exists(path)) {
        faults.missing.push_back(entry);
      } else if (digest(path) != wanted) {
        faults.different.push_back(entry);
      }
    }
    if (faults.count() == 0) {
      return root;
    }
    if (!least || faults.count() < least->count()) {
      least = std::move(faults);
    }
  }
  if (!least) {
    refuse(source.name + " is missing from your games folder", places, source);
  }
  std::string lines = otherVersion(source);
  if (!least->different.empty()) {
    lines += "\nDifferent: " + joined(least->different);
  }
  if (!least->missing.empty()) {
    lines += "\nMissing: " + joined(least->missing);
  }
  refuse(std::move(lines), places, source);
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

std::optional<fs::path> findPack(std::string_view named, const Places &places, const Source &source,
                                 std::string_view expected, const Say &say) {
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
    say("The texture pack in " + utf8(*packs.begin()) + " is not used: " + otherVersion(source));
  }
  return std::nullopt;
}

} // namespace z3d::setup::source_check
