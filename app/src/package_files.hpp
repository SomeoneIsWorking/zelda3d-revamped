// A package's layout around the app (tools/z3dmods/package.py): what it needs beside it.
#pragma once

#include <filesystem>
#include <optional>
#include <vector>

namespace z3d::app {

struct PackageFiles {
  // What the setup takes from us (setup::Kit).
  std::filesystem::path kit;
  // The picker's font, the games' beside it.
  std::filesystem::path font;
  // port-assets' glyphs and key typeface.
  std::filesystem::path assets;
  // user/ in the package, which holds the player's data when it exists.
  std::filesystem::path portable;

  // The package this program is in; nothing for a checkout's build.
  [[nodiscard]] static std::optional<PackageFiles> beside();
  // The player's data: the portable folder when that exists, else in their data folder.
  [[nodiscard]] std::filesystem::path user() const;
  // Both of those that exist, the one the app takes first.
  [[nodiscard]] std::vector<std::filesystem::path> usersThere() const;
  // macOS: hands the Vulkan loader the package's own driver, and SDL the loader the core opens, for
  // as long as it lives: made before anything opens Vulkan. A new version that takes this one's
  // place is started without it, as `open` garbles a path with letters past ASCII in the
  // environment.
  class OwnVulkan {
  public:
    OwnVulkan();
    ~OwnVulkan();
    OwnVulkan(const OwnVulkan &) = delete;
    OwnVulkan &operator=(const OwnVulkan &) = delete;
    OwnVulkan(OwnVulkan &&) = delete;
    OwnVulkan &operator=(OwnVulkan &&) = delete;

  private:
#ifdef __APPLE__
    bool offered_ = false;
#endif
  };
};

} // namespace z3d::app
