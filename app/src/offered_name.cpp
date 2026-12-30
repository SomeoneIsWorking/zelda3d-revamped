#include "offered_name.hpp"

#include <lucent/log.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <fstream>
#include <optional>
#include <string_view>
#include <vector>

namespace z3d::app {
namespace {

namespace fs = std::filesystem;

constexpr std::array<std::string_view, 3> kNames{"Link", "Lonk", "Lunk"};
// Where the core keeps the cartridge games' saves in a user folder.
constexpr const char *kTitles = "Azahar/sdmc/Nintendo 3DS/00000000000000000000000000000000/"
                                "00000000000000000000000000000000/title";
constexpr const char *kArchive = "data/00000001";
constexpr std::size_t kTitleHigh = 8;
constexpr std::size_t kNameLength = 8;

// The name's place in a file, save0.bin to save2.bin, eight UTF-16 characters (decomp,
// docs/save.md).
constexpr std::streamoff kName = 0x128;

// Empty for an erased file. A letter outside ASCII makes it none of the names offered.
std::optional<std::string> nameIn(const fs::path &file) {
  std::ifstream in(file, std::ios::binary);
  std::array<char, 2 * kNameLength> raw{};
  if (!in.seekg(kName) || !in.read(raw.data(), raw.size())) {
    return std::nullopt;
  }
  std::string name;
  for (std::size_t i = 0; i < raw.size() && (raw.at(i) != 0 || raw.at(i + 1) != 0); i += 2) {
    name.push_back(raw.at(i + 1) == 0 ? raw.at(i) : '?');
  }
  return name;
}

} // namespace

std::string offeredName(const fs::path &userDir, const std::string &title) {
  std::vector<std::string> taken;
  if (title.size() > kTitleHigh) {
    // The core writes the folders' names in small letters.
    std::string low = title.substr(kTitleHigh);
    std::ranges::transform(low, low.begin(), [](char digit) {
      return digit >= 'A' && digit <= 'F' ? static_cast<char>(digit - 'A' + 'a') : digit;
    });
    const fs::path files = userDir / kTitles / title.substr(0, kTitleHigh) / low / kArchive;
    for (std::size_t file = 0; file < kNames.size(); ++file) {
      if (const auto name = nameIn(files / ("save" + std::to_string(file) + ".bin"))) {
        taken.push_back(*name);
      }
    }
  }
  const auto free = std::ranges::find_if(kNames, [&](std::string_view name) {
    return std::ranges::find(taken, name) == taken.end();
  });
  return std::string(free == kNames.end() ? kNames.front() : *free);
}

} // namespace z3d::app
