#include "formats/archive.hpp"

#include "base/player_storage.hpp"
#include "formats/sevenzip.hpp"
#include "formats/tar.hpp"
#include "formats/unreadable.hpp"

#include <lucent/text.h>
#include <lucent/zip.h>

#include <array>
#include <fstream>
#include <limits>
#include <vector>

namespace z3d::setup {
namespace {

constexpr std::array<std::string_view, 6> kSuffixes{".zip",    ".7z",  ".tar",
                                                    ".tar.gz", ".tgz", ".tar.xz"};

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
          ? lucent::zip::extract_archive(ChosenBytes(archive).view(), target, files, error, none)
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

void unpackArchive(const std::filesystem::path &archive, const std::filesystem::path &target) {
  const std::string name = lucent::text::ascii_lower(lucent::text::utf8(archive.filename()));
  if (name.ends_with(".zip")) {
    unzip(archive, target);
  } else if (name.ends_with(".7z")) {
    const PlayerFile file = openPlayerFile(archive);
    if (!file.stream) {
      throw Unreadable("it cannot be opened");
    }
    sevenzip::extract(*file.stream, target);
  } else {
    tar::extract(archive, target);
  }
}

} // namespace z3d::setup
