#include "app_config.hpp"

#include "package_files.hpp"

#include "formats/utf8_path.hpp"

#include <cstdlib>
#include <stdexcept>
#include <utility>

namespace z3d::app {
namespace {

constexpr std::string_view kUsage =
    "usage: z3d [--roms <folder of your game dumps>] [--mods <folder of your mod downloads>] | "
    "z3d --help | z3d --keys | z3d --set-up <oot3d|mm3d> --kit <dir> --user <dir> [--roms <dir>] "
    "[--mods <dir>] | z3d --user <dir> (--rom <3ds> [--textures] [--options "
    "<json>] [--option <id>=<value>]... [--menu-font <file beside --font>] | "
    "--kit <dir> --font <ttf> --assets <dir>) [--assets <dir>] [--title <text>] "
    "[--app-id <id>] [--resolution <1..10>] [--hidden] [--dump-textures] [--record <dir>]";

constexpr uint32_t kMaxResolution = 10;

constexpr const char *kDataVariable = "Z3D_APP_DATA";
constexpr const char *kTestPadVariable = "Z3D_TEST_PAD";
constexpr const char *kSilentVariable = "Z3D_SILENT";
constexpr const char *kUnpacedVariable = "Z3D_UNPACED";

std::pair<std::string, uint8_t> parseOption(const std::string &text) {
  const size_t equals = text.find('=');
  if (equals == std::string::npos) {
    throw std::invalid_argument("--option wants <id>=<value>");
  }
  return {text.substr(0, equals), static_cast<uint8_t>(std::stoul(text.substr(equals + 1)))};
}

uint32_t parseResolution(const std::string &text) {
  const unsigned long value = std::stoul(text);
  if (value < 1 || value > kMaxResolution) {
    throw std::invalid_argument("--resolution wants 1.." + std::to_string(kMaxResolution));
  }
  return static_cast<uint32_t>(value);
}

} // namespace

AppConfig AppConfig::parse(int argc, char **argv) {
  AppConfig config;
  GameSetup game;
  for (int i = 1; i < argc; ++i) {
    const std::string_view flag = argv[i];
    if (flag == "--help" || flag == "-h") {
      config.help = std::string(kUsage);
      return config;
    }
    if (flag == "--keys") {
      config.listKeys = true;
      return config;
    }
    if (flag == "--hidden") {
      config.hidden = true;
      continue;
    }
    if (flag == "--dump-textures") {
      config.dumpTextures = true;
      continue;
    }
    if (flag == "--textures") {
      game.customTextures = true;
      continue;
    }
    if (i + 1 >= argc) {
      throw std::invalid_argument(std::string(flag) + " wants a value");
    }
    const std::string value = argv[++i];
    const std::filesystem::path path = setup::utf8Path(value);
    if (flag == "--rom") {
      game.rom = path;
    } else if (flag == "--options") {
      game.options = path;
    } else if (flag == "--option") {
      config.options.push_back(parseOption(value));
    } else if (flag == "--kit") {
      config.kit = path;
    } else if (flag == "--roms") {
      config.roms = std::filesystem::absolute(path);
    } else if (flag == "--mods") {
      config.mods = std::filesystem::absolute(path);
    } else if (flag == "--set-up") {
      config.setUp = value;
    } else if (flag == "--font") {
      config.font = path;
    } else if (flag == "--menu-font") {
      game.menuFont = value;
    } else if (flag == "--assets") {
      config.assets = path;
    } else if (flag == "--user") {
      config.userDir = path;
    } else if (flag == "--title") {
      config.title = value;
    } else if (flag == "--app-id") {
      config.appId = value;
    } else if (flag == "--resolution") {
      config.resolution = parseResolution(value);
    } else if (flag == "--record") {
      config.record = path;
    } else {
      throw std::invalid_argument("unknown flag " + std::string(flag));
    }
  }
  if (!game.rom.empty()) {
    config.game = game;
  } else if (config.kit.empty()) {
    if (const std::optional<PackageFiles> package = PackageFiles::beside()) {
      const char *data = std::getenv(kDataVariable);
      config.kit = package->kit;
      config.font = package->font;
      config.assets = package->assets;
      if (config.userDir.empty()) {
        config.userDir = data != nullptr && *data != '\0' ? setup::utf8Path(data) : package->user;
      }
    }
  }
  const char *testPad = std::getenv(kTestPadVariable);
  config.testPad = testPad != nullptr && std::string_view(testPad) == "1";
  const char *silent = std::getenv(kSilentVariable);
  config.silent = config.hidden || (silent != nullptr && std::string_view(silent) == "1");
  const char *unpaced = std::getenv(kUnpacedVariable);
  config.unpaced = config.hidden || (unpaced != nullptr && std::string_view(unpaced) == "1");
  if (!config.setUp.empty()) {
    if (config.kit.empty() || config.userDir.empty()) {
      throw std::invalid_argument(std::string(kUsage));
    }
    return config;
  }
  const bool picker =
      !config.kit.empty() && !config.font.empty() && !config.assets.empty() && !config.hidden;
  if (config.userDir.empty() || config.game.has_value() == picker) {
    throw std::invalid_argument(std::string(kUsage));
  }
  if (config.hidden && config.resolution == 0) {
    config.resolution = 1;
  }
  return config;
}

} // namespace z3d::app
