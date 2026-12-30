#include "install/copied_pack.hpp"

#include "install/placed_folder.hpp"

#include <lucent/text.h>

#include <algorithm>
#include <array>
#include <string_view>
#include <system_error>
#include <utility>

namespace z3d::setup {
namespace {

namespace fs = std::filesystem;

// The folders a setup places at the first level (setup.cpp).
constexpr std::array<std::string_view, 4> kPlaced{"pack", "variants", "z3dmods-hud",
                                                  "z3dmods-text"};
constexpr const char *kConfig = "pack.json";
constexpr std::array<std::string_view, 2> kImages{".png", ".dds"};

constexpr const char *kCopiedPacks = "copied-textures";

bool hasCopied(const fs::path &textures) {
  std::error_code none;
  return std::ranges::any_of(
      fs::directory_iterator(textures, none), [](const fs::directory_entry &entry) {
        const auto among = [](const auto &names, const fs::path &name) {
          return std::ranges::find(names, lucent::text::utf8(name)) != names.end();
        };
        // The files a system leaves in any folder it shows are no pack's.
        return entry.is_directory() ? !among(kPlaced, entry.path().filename())
                                    : among(kImages, entry.path().extension());
      });
}

bool holdsFiles(const fs::path &folder) {
  return fs::is_directory(folder) && !fs::is_empty(folder);
}

} // namespace

fs::path copiedPackOf(const fs::path &user, const std::string &titleId) {
  return user / kCopiedPacks / titleId;
}

bool copiedPackChanged(const fs::path &textures, const fs::path &kept) {
  return hasCopied(textures) || holdsFiles(kept) != fs::is_directory(textures / kCopiedPlace);
}

CopiedPack::CopiedPack(fs::path textures, fs::path kept)
    : textures_(std::move(textures)), kept_(std::move(kept)) {
}

void CopiedPack::keep() {
  if (!hasCopied(textures_)) {
    return;
  }
  files_ = PlacedFolder::others(textures_);
  std::vector<fs::path> wanted = files_;
  // The same settings as the last pack's are on the setup's record, and name these files too.
  if (const fs::path config = textures_ / kConfig;
      fs::exists(config) && std::ranges::find(files_, config) == files_.end()) {
    wanted.push_back(config);
  }
  for (const fs::path &file : wanted) {
    const fs::path target = kept_ / file.lexically_relative(textures_);
    fs::create_directories(target.parent_path());
    fs::remove(target);
    std::error_code apart;
    fs::create_hard_link(file, target, apart);
    if (apart) {
      fs::copy_file(file, target);
    }
  }
}

std::optional<fs::path> CopiedPack::folder() const {
  return holdsFiles(kept_) ? std::optional(kept_) : std::nullopt;
}

void CopiedPack::takeOut() const {
  for (const fs::path &file : files_) {
    fs::remove(file);
  }
}

} // namespace z3d::setup
