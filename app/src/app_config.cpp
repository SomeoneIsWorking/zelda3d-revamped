#include "app_config.hpp"

#include "package_files.hpp"

#include "formats/utf8_path.hpp"
#include "install/game_set.hpp"

#include <SDL3/SDL_stdinc.h>

#include <algorithm>
#include <sstream>
#include <stdexcept>
#include <utility>

namespace z3d::app {
namespace {

constexpr std::string_view kUsage =
    "usage: z3d [--roms <folder of game dumps>] [--mods <folder of mod downloads>] | "
    "z3d --play <oot3d|mm3d> [--oot3d <dump>] [--mm3d <dump>] [--mods <dir>] | "
    "z3d --prepare [--oot3d <dump>] [--mm3d <dump>] [--mods <dir>] | "
    "z3d --help | z3d --keys | z3d --set-up <oot3d|mm3d> --kit <dir> --user <dir> [--roms <dir>] "
    "[--mods <dir>] | z3d --user <dir> (--rom <3ds> [--textures] [--options "
    "<json>] [--option <id>=<value>]... [--menu-font <file beside --font>] | "
    "--kit <dir> --font <ttf> --assets <dir>) [--assets <dir>] [--title <text>] "
    "[--app-id <id>] [--resolution <1..10>] [--hidden [--window <w>x<h>]] [--dump-textures] "
    "[--record <dir>] "
    "[--microphone <file>]";

constexpr uint32_t kMaxResolution = 10;

constexpr const char *kDataVariable = "Z3D_APP_DATA";
constexpr const char *kLauncherDataVariable = "RECOMPLAUNCHER_DATA";
constexpr const char *kLauncherModeVariable = "RECOMPLAUNCHER_MODE";
constexpr const char *kTestPadVariable = "Z3D_TEST_PAD";
constexpr const char *kDebugChannelVariable = "Z3D_DEBUG_CHANNEL";
constexpr const char *kSilentVariable = "Z3D_SILENT";
constexpr const char *kUnpacedVariable = "Z3D_UNPACED";
constexpr const char *kUpdateApiVariable = "Z3D_UPDATE_API";
constexpr const char *kOpenSuAchievementsVariable = "OPENSU_ACHIEVEMENTS_FILE";

std::pair<std::string, uint8_t> parseOption(const std::string &text) {
  const size_t equals = text.find('=');
  if (equals == std::string::npos) {
    throw std::invalid_argument("--option wants <id>=<value>");
  }
  return {text.substr(0, equals), static_cast<uint8_t>(std::stoul(text.substr(equals + 1)))};
}

// --oot3d, --mm3d: a game's name as a flag.
constexpr std::string_view kLong = "--";
bool isGame(std::string_view flag) {
  return flag.starts_with(kLong) && std::ranges::any_of(setup::kGames, [&](const auto &game) {
           return game.name == flag.substr(kLong.size());
         });
}

// In UTF-8 on Windows too, where the C library's are in the ANSI code page.
std::string variable(const char *name) {
  const char *value = SDL_getenv(name);
  return value != nullptr ? value : "";
}

uint32_t parseResolution(const std::string &text) {
  const unsigned long value = std::stoul(text);
  if (value < 1 || value > kMaxResolution) {
    throw std::invalid_argument("--resolution wants 1.." + std::to_string(kMaxResolution));
  }
  return static_cast<uint32_t>(value);
}

FrameSize parseWindow(const std::string &text) {
  constexpr unsigned kLargest = 8192;
  FrameSize size;
  char by = 0;
  std::istringstream sides(text);
  if (!(sides >> size.width >> by >> size.height) || by != 'x' || size.width == 0 ||
      size.height == 0 || size.width > kLargest || size.height > kLargest) {
    throw std::invalid_argument("--window wants <width>x<height>");
  }
  return size;
}

} // namespace

AppConfig AppConfig::parse(int argc, char **argv) {
  AppConfig config;
  GameSetup game;
  for (int i = 1; i < argc; ++i) {
    std::string_view flag = argv[i];
    std::optional<std::string> joined;
    if (const size_t equals = flag.find('=');
        flag.starts_with("--") && equals != std::string_view::npos) {
      joined = flag.substr(equals + 1);
      flag = flag.substr(0, equals);
    }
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
    if (flag == "--prepare") {
      config.prepare = true;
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
    if (!joined && i + 1 >= argc) {
      throw std::invalid_argument(std::string(flag) + " wants a value");
    }
    const std::string value = joined ? *joined : argv[++i];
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
    } else if (flag == "--play") {
      config.play = setup::gameNamed(value).name;
    } else if (isGame(flag)) {
      config.dumps.insert_or_assign(std::string(flag.substr(kLong.size())),
                                    std::filesystem::absolute(path));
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
    } else if (flag == "--window") {
      config.window = parseWindow(value);
    } else if (flag == "--record") {
      config.record = path;
    } else if (flag == "--microphone") {
      config.microphone = path;
    } else {
      throw std::invalid_argument("unknown flag " + std::string(flag));
    }
  }
  // A launcher that lists each game by itself starts one with --title alone (X-OpenSU-Games).
  if (game.rom.empty() && config.play.empty() &&
      std::ranges::find(setup::kGames, config.title, &setup::GameName::name) !=
          setup::kGames.end()) {
    config.play = std::exchange(config.title, AppConfig{}.title);
  }
  if (!game.rom.empty()) {
    config.game = game;
  } else if (config.kit.empty()) {
    if (const std::optional<PackageFiles> package = PackageFiles::beside()) {
      config.kit = package->kit;
      config.font = package->font;
      config.assets = package->assets;
      if (config.userDir.empty()) {
        if (const std::string given = variable(kLauncherDataVariable); !given.empty()) {
          config.launched = true;
          config.userDir = setup::utf8Path(given);
          config.ownUserDirs = package->usersThere();
        } else {
          const std::string data = variable(kDataVariable);
          if (data.empty()) {
            config.dataPlace.emplace(package->data);
          } else {
            config.userDir = setup::utf8Path(data);
          }
        }
      }
    }
  }
  config.bigPicture = variable(kLauncherModeVariable) == "bigpicture";
  config.testPad = variable(kTestPadVariable) == "1";
  if (const std::string port = variable(kDebugChannelVariable); !port.empty()) {
    config.debugChannel = static_cast<uint16_t>(std::stoul(port));
  }
  config.silent = config.hidden || variable(kSilentVariable) == "1";
  config.unpaced = config.hidden || variable(kUnpacedVariable) == "1";
  config.updateApi = variable(kUpdateApiVariable);
  config.openSuAchievements = setup::utf8Path(variable(kOpenSuAchievementsVariable));
  if (config.dataPlace) {
    config.userDir = config.dataPlace->current();
  }
  if (!config.setUp.empty() || config.prepare) {
    if (config.kit.empty() || config.userDir.empty()) {
      throw std::invalid_argument(std::string(kUsage));
    }
    return config;
  }
  const bool picker =
      !config.kit.empty() && !config.font.empty() && !config.assets.empty() && !config.hidden;
  if (config.userDir.empty() || config.game.has_value() == picker ||
      (config.game && !config.play.empty())) {
    throw std::invalid_argument(std::string(kUsage));
  }
  if (config.hidden && config.resolution == 0) {
    config.resolution = 1;
  }
  return config;
}

} // namespace z3d::app
