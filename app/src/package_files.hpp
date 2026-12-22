// A package's layout around the app (tools/z3dmods/package.py): what it needs beside it.
#pragma once

#include <filesystem>
#include <optional>

namespace z3d::app {

struct PackageFiles {
  // What the setup takes from us (setup::Kit).
  std::filesystem::path kit;
  // The picker's font, the games' beside it.
  std::filesystem::path font;
  // port-assets' glyphs and key typeface.
  std::filesystem::path assets;
  // The player's data: user/ in the package when that exists, else in their data folder.
  std::filesystem::path user;

  // The package this program is in; nothing for a checkout's build.
  [[nodiscard]] static std::optional<PackageFiles> beside();
  // macOS: hands the Vulkan loader the package's own driver, before anything opens it.
  static void offerVulkan();
};

} // namespace z3d::app
