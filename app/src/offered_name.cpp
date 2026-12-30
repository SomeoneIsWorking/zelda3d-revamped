#include "offered_name.hpp"

#include <lucent/log.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <fstream>
#include <optional>
#include <string_view>
#include <system_error>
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

// The name's place in a file, eight UTF-16 characters: OoT3D's SaveContext.playerName in save00.bin
// and MM3D's in save0.bin (decomp, docs/save.md).
struct Layout {
  std::size_t stem;
  std::streamoff name;
};
constexpr std::array kLayouts{Layout{.stem = std::string_view("save00").size(), .name = 0x1C},
                              Layout{.stem = std::string_view("save0").size(), .name = 0x128}};

// The file's number from 0: the stem's last digit.
uint32_t numberOf(const fs::path &file) {
  const std::string stem = file.stem().string();
  return stem.empty() ? 0U : static_cast<uint32_t>(stem.back() - '0');
}

// Empty for an erased file. A letter outside ASCII makes it none of the names offered.
std::optional<std::string> nameIn(const fs::path &file) {
  const std::string stem = file.stem().string();
  const auto layout = std::ranges::find(kLayouts, stem.size(), &Layout::stem);
  if (!stem.starts_with("save") || layout == kLayouts.end()) {
    return std::nullopt;
  }
  std::ifstream in(file, std::ios::binary);
  std::array<char, 2 * kNameLength> raw{};
  if (!in.seekg(layout->name) || !in.read(raw.data(), raw.size())) {
    return std::nullopt;
  }
  std::string name;
  for (std::size_t i = 0; i < raw.size() && (raw.at(i) != 0 || raw.at(i + 1) != 0); i += 2) {
    name.push_back(raw.at(i + 1) == 0 ? raw.at(i) : '?');
  }
  return name;
}

} // namespace

std::string offeredName(const fs::path &userDir, const std::string &title, uint32_t firstFile) {
  std::vector<std::string> taken;
  if (title.size() > kTitleHigh) {
    // The core writes the folders' names in small letters.
    std::string low = title.substr(kTitleHigh);
    std::ranges::transform(low, low.begin(), [](char digit) {
      return digit >= 'A' && digit <= 'F' ? static_cast<char>(digit - 'A' + 'a') : digit;
    });
    std::error_code none;
    for (const auto &entry : fs::directory_iterator(
             userDir / kTitles / title.substr(0, kTitleHigh) / low / kArchive, none)) {
      const uint32_t number = numberOf(entry.path());
      if (number < firstFile || number >= firstFile + kNames.size()) {
        continue;
      }
      if (const auto name = nameIn(entry.path())) {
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
