#include "formats/archive.hpp"

#include "base/player_storage.hpp"
#include "formats/sevenzip.hpp"
#include "formats/tar.hpp"
#include "formats/unreadable.hpp"
#include "formats/zip_names.hpp"

#include <lucent/text.h>
#include <lucent/zip.h>

#include <algorithm>
#include <array>
#include <limits>
#include <vector>

namespace z3d::setup {
namespace {

constexpr std::array<std::string_view, 6> kSuffixes{".zip",    ".7z",  ".tar",
                                                    ".tar.gz", ".tgz", ".tar.xz"};

std::string lowerName(const std::filesystem::path &archive) {
  return lucent::text::ascii_lower(lucent::text::utf8(archive.filename()));
}

PlayerFile opened(const std::filesystem::path &archive) {
  PlayerFile file = openPlayerFile(archive);
  if (!file.stream) {
    throw Unreadable("it cannot be opened");
  }
  return file;
}

void unzip(const std::filesystem::path &archive, const std::filesystem::path &target) {
  // The player chose the archive, and a texture pack is gigabytes.
  constexpr auto any = std::numeric_limits<uint64_t>::max();
  std::vector<std::filesystem::path> files;
  std::string error;
  const lucent::zip::ExtractionLimits none{.max_archive_bytes = any,
                                           .max_extracted_bytes = any,
                                           .max_entry_bytes = any,
                                           .max_entries = std::numeric_limits<size_t>::max()};
  const bool whole =
      isChosen(archive)
          ? lucent::zip::extract_archive(openChosenBytes(archive).view, target, files, error, none)
          : lucent::zip::extract_archive(archive, target, files, error, none);
  if (!whole) {
    throw Unreadable(error);
  }
}

} // namespace

std::optional<std::string> archiveStem(std::string_view file) {
  const std::string lower = lucent::text::ascii_lower(file);
  for (const std::string_view suffix : kSuffixes) {
    if (lower.ends_with(suffix)) {
      return std::string(file.substr(0, file.size() - suffix.size()));
    }
  }
  return std::nullopt;
}

bool archiveHolds(const std::filesystem::path &archive,
                  const std::function<bool(std::string_view name)> &wanted) {
  const std::string name = lowerName(archive);
  const PlayerFile file = opened(archive);
  if (name.ends_with(".zip")) {
    return std::ranges::any_of(zipNames(file), wanted);
  }
  if (name.ends_with(".7z")) {
    return std::ranges::any_of(sevenzip::names(*file.stream), wanted);
  }
  return tar::holds(file, wanted);
}

void unpackArchive(const std::filesystem::path &archive, const std::filesystem::path &target) {
  const std::string name = lowerName(archive);
  if (name.ends_with(".zip")) {
    unzip(archive, target);
    return;
  }
  const PlayerFile file = opened(archive);
  if (name.ends_with(".7z")) {
    sevenzip::extract(*file.stream, target);
  } else {
    tar::extract(file, target);
  }
}

} // namespace z3d::setup
