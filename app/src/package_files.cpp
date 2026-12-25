#include "package_files.hpp"

#include "formats/utf8_path.hpp"

#include <SDL3/SDL.h>

#include <algorithm>
#include <cstdlib>
#include <stdexcept>
#include <string>

namespace z3d::app {
namespace {

namespace fs = std::filesystem;

// The players' data folder keeps the name the first releases gave it, so their saves stay.
constexpr const char *kPlayerData = "z3d";
#ifdef __APPLE__
// The driver files the Vulkan loader takes, alone.
constexpr const char *kVulkanDriver = "VK_DRIVER_FILES";
#endif

// Where the program is; in a macOS bundle, its Resources.
fs::path programFolder() {
  const char *folder = SDL_GetBasePath();
  return folder == nullptr ? fs::path() : setup::utf8Path(folder);
}

// The players' data folder on this system, made or not; nothing when the system names none.
std::optional<fs::path> dataFolder() {
#ifdef _WIN32
  const wchar_t *data = _wgetenv(L"APPDATA");
  if (data == nullptr || *data == L'\0') {
    return std::nullopt;
  }
  return fs::path(data) / kPlayerData;
#else
  // On macOS too, where the first releases kept it.
  if (const char *data = std::getenv("XDG_DATA_HOME"); data != nullptr && *data != '\0') {
    return fs::path(data) / kPlayerData;
  }
  const char *home = std::getenv("HOME");
  if (home == nullptr || *home == '\0') {
    return std::nullopt;
  }
  return fs::path(home) / ".local" / "share" / kPlayerData;
#endif
}

// Whether the player's data can be kept beside the program: not in an AppImage, which is read only,
// nor in a macOS app, which an update replaces whole.
bool holdsData() {
#ifdef __APPLE__
  return false;
#else
  return std::getenv("APPIMAGE") == nullptr;
#endif
}

} // namespace

std::optional<PackageFiles> PackageFiles::beside() {
  const fs::path folder = programFolder();
  if (folder.empty() || !fs::is_directory(folder / "kit")) {
    return std::nullopt;
  }
  const std::optional<fs::path> data = dataFolder();
  if (!data) {
    throw std::runtime_error("no folder for the player's data: the system names none");
  }
  return PackageFiles{.kit = folder / "kit",
                      .font = folder / "fonts" / "OpenSans-Bold.ttf",
                      .assets = folder / "assets",
                      .data = {.program = holdsData() ? folder : fs::path(),
                               .portable_name = "user",
                               .usual = *data,
                               .folder_name = "Zelda3D Revamped",
                               .marker = "folders.json"}};
}

std::vector<fs::path> PackageFiles::usersThere() const {
  std::vector<fs::path> there;
  for (const fs::path &folder : {setup_ui::DataPlace(data).current(), data.usual}) {
    if (fs::is_directory(folder) && std::ranges::find(there, folder) == there.end()) {
      there.push_back(folder);
    }
  }
  return there;
}

PackageFiles::OwnVulkan::OwnVulkan() {
#ifdef __APPLE__
  const fs::path driver = programFolder() / "vulkan" / "icd.d" / "MoltenVK_icd.json";
  if (fs::exists(driver) && std::getenv(kVulkanDriver) == nullptr) {
    offered_ = setenv(kVulkanDriver, driver.c_str(), 0) == 0;
  }
  // By default SDL looks for the loader by its other name first, which may be another one's.
  const fs::path loader = programFolder() / "lib" / "libvulkan.dylib";
  if (fs::exists(loader)) {
    SDL_SetHint(SDL_HINT_VULKAN_LIBRARY, loader.c_str());
  }
#endif
}

PackageFiles::OwnVulkan::~OwnVulkan() {
#ifdef __APPLE__
  if (offered_) {
    unsetenv(kVulkanDriver);
  }
#endif
}

} // namespace z3d::app
