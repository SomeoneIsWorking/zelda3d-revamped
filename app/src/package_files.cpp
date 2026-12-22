#include "package_files.hpp"

#include "formats/utf8_path.hpp"

#include <SDL3/SDL.h>

#include <cstdlib>
#include <stdexcept>
#include <string>

namespace z3d::app {
namespace {

namespace fs = std::filesystem;

// The players' data folder keeps the name the first releases gave it, so their saves stay.
constexpr const char *kPlayerData = "z3d";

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

} // namespace

std::optional<PackageFiles> PackageFiles::beside() {
  const fs::path folder = programFolder();
  if (folder.empty() || !fs::is_directory(folder / "kit")) {
    return std::nullopt;
  }
  return PackageFiles{.kit = folder / "kit",
                      .font = folder / "fonts" / "OpenSans-Bold.ttf",
                      .assets = folder / "assets",
                      .portable = folder / "user"};
}

fs::path PackageFiles::user() const {
  if (fs::is_directory(portable)) {
    return portable;
  }
#ifdef _WIN32
  char *folder = SDL_GetPrefPath(nullptr, kPlayerData);
  if (folder == nullptr) {
    throw std::runtime_error(std::string("no folder for the player's data: ") + SDL_GetError());
  }
  const fs::path path = setup::utf8Path(folder);
  SDL_free(folder);
  return path;
#else
  const std::optional<fs::path> data = dataFolder();
  if (!data) {
    throw std::runtime_error("no folder for the player's data: HOME is not set");
  }
  return *data;
#endif
}

std::vector<fs::path> PackageFiles::usersThere() const {
  std::vector<fs::path> there;
  if (fs::is_directory(portable)) {
    there.push_back(portable);
  }
  if (const std::optional<fs::path> data = dataFolder(); data && fs::is_directory(*data)) {
    there.push_back(*data);
  }
  return there;
}

void PackageFiles::offerVulkan() {
#ifdef __APPLE__
  const fs::path driver = programFolder() / "vulkan" / "icd.d" / "MoltenVK_icd.json";
  if (fs::exists(driver)) {
    setenv("VK_DRIVER_FILES", driver.c_str(), 0);
  }
#endif
}

} // namespace z3d::app
