#include "formats/source_check.hpp"

#include "base/present.hpp"
#include "base/player_storage.hpp"
#include "base/refused.hpp"
#include "base/work.hpp"
#include "formats/archive.hpp"
#include "formats/digest.hpp"
#include "formats/unreadable.hpp"
#include "formats/utf8_path.hpp"

#include <lucent/text.h>

#include <algorithm>
#include <iterator>
#include <utility>
#include <vector>

namespace z3d::setup::source_check {
namespace {

namespace fs = std::filesystem;
using lucent::text::utf8;

// Everything under `folder` that `wanted` takes, sorted; nothing when there is no such folder.
template <typename Wanted>
std::vector<fs::path> under(const fs::path &folder, const Wanted &wanted) {
  std::vector<fs::path> found;
  if (fs::is_directory(folder)) {
    for (const auto &entry : fs::recursive_directory_iterator(folder)) {
      if (wanted(entry)) {
        found.push_back(entry.path());
      }
    }
  }
  std::sort(found.begin(), found.end());
  return found;
}

std::vector<fs::path> foldersCalled(const fs::path &folder, std::string_view named) {
  return under(folder, [name = utf8Path(named)](const fs::directory_entry &entry) {
    return entry.path().filename() == name && entry.is_directory();
  });
}

bool isPack(const fs::path &folder) {
  const auto images = fs::recursive_directory_iterator(folder);
  return std::any_of(begin(images), end(images), [](const fs::directory_entry &entry) {
    const std::string name = utf8(entry.path().filename());
    return name.starts_with("tex1_") && name.ends_with(".png");
  });
}

// The archive's folder beside it.
fs::path unpackedAt(const fs::path &archive, const std::string &stem) {
  return archive.parent_path() / utf8Path(stem);
}

bool notUnpacked(const fs::directory_entry &entry) {
  const std::string name = utf8(entry.path().filename());
  const std::string lower = lucent::text::ascii_lower(name);
  if (!entry.is_regular_file()) {
    return false;
  }
  if (lower.ends_with(".rar") || lower.ends_with(".tar.bz2")) {
    return true;
  }
  const auto stem = archiveStem(name);
  return stem && !fs::exists(unpackedAt(entry.path(), *stem));
}

void unpackOnce(const fs::path &archive, const fs::path &target, const Say &say) {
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

// `folder` is the player's own on a desktop; on Android it is where the app unpacks their archives.
std::string whereItGoes([[maybe_unused]] const fs::path &folder) {
#ifdef __ANDROID__
  return "Leave the download as it is in your mods folder";
#else
  return "Unpack it into " + utf8(folder);
#endif
}

[[noreturn]] void refuse(std::string lines, const fs::path &folder, const Source &source) {
  lines += "\nGet it from " + source.origin + "\n" + whereItGoes(folder);
  std::vector<std::string> archives;
  for (const fs::path &archive : under(folder, notUnpacked)) {
    archives.push_back(utf8(archive.filename()));
  }
  std::sort(archives.begin(), archives.end());
  if (!archives.empty()) {
    lines += "\nThis setup cannot open " + joined(archives) + ": unpack them there yourself";
  }
  throw Refused(lines);
}

[[noreturn]] void refuseMissing(const fs::path &folder, const Source &source) {
  refuse(source.name + " is missing from your mods folder", folder, source);
}

std::string otherVersion(const Source &source) {
  return source.name + " is not the version this setup was made for";
}

fs::path wholeOf(const std::vector<fs::path> &found, const fs::path &folder, const Source &source,
                 std::string_view expected) {
  for (const fs::path &candidate : found) {
    if (digest(candidate) == expected) {
      return candidate;
    }
  }
  if (found.empty()) {
    refuseMissing(folder, source);
  }
  std::vector<std::string> places;
  places.reserve(found.size());
  for (const fs::path &place : found) {
    places.push_back(utf8(place.lexically_relative(folder)));
  }
  refuse(otherVersion(source) + "\nDifferent: " + joined(places), folder, source);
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

void unpack(const fs::path &folder, const Say &say) {
  const auto archives = under(folder, [](const fs::directory_entry &entry) {
    return entry.is_regular_file() && archiveStem(utf8(entry.path().filename()));
  });
  for (const fs::path &archive : archives) {
    const std::string name = utf8(archive.filename());
    unpackOnce(archive, unpackedAt(archive, present(archiveStem(name), "archive called " + name)),
               say);
  }
}

void unpackChosen(const fs::path &folder, const fs::path &into, const Say &say) {
  for (const fs::path &archive : chosenFiles(folder)) {
    if (const auto stem = archiveStem(utf8(archive.filename()))) {
      const fs::path place = into / archive.parent_path().lexically_relative(folder);
      unpackOnce(archive, place.lexically_normal() / utf8Path(*stem), say);
    }
  }
}

fs::path findFiles(const fs::path &folder, const Source &source, std::string_view anchor,
                   const std::map<std::string, std::string> &expected) {
  const fs::path file = utf8Path(anchor);
  std::optional<Faults> least;
  for (const fs::path &found : under(folder, [&](const fs::directory_entry &entry) {
         return entry.path().filename() == file.filename() && entry.is_regular_file();
       })) {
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
    refuseMissing(folder, source);
  }
  std::string lines = otherVersion(source);
  if (!least->different.empty()) {
    lines += "\nDifferent: " + joined(least->different);
  }
  if (!least->missing.empty()) {
    lines += "\nMissing: " + joined(least->missing);
  }
  refuse(std::move(lines), folder, source);
}

fs::path findFolder(const fs::path &folder, const Source &source, std::string_view named,
                    std::string_view expected) {
  return wholeOf(foldersCalled(folder, named), folder, source, expected);
}

std::optional<fs::path> findPack(std::string_view named, const fs::path &folder,
                                 const Source &source, std::string_view expected) {
  std::vector<fs::path> packs = foldersCalled(folder, named);
  std::erase_if(packs, [](const fs::path &found) {
    return !isPack(found);
  });
  if (packs.empty()) {
    return std::nullopt;
  }
  return wholeOf(packs, folder, source, expected);
}

} // namespace z3d::setup::source_check
