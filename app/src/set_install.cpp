#include "set_install.hpp"

#include "game_library.hpp"
#include "game_window.hpp"
#include "pad_input.hpp"

#include "base/refused.hpp"
#include "base/work.hpp"
#include "install/copied_pack.hpp"
#include "install/setup.hpp"

#include <lucent/json.h>
#include <lucent/log.h>
#include <lucent/text.h>

#include <algorithm>
#include <format>
#include <fstream>
#include <iostream>
#include <iterator>
#include <sstream>
#include <stdexcept>
#include <string_view>
#include <vector>

namespace z3d::app {
namespace {

// The manifest's key for what the set was made from (tools/z3dmods/set_inputs.py KEY).
constexpr std::string_view kInputs = "inputs";

setup::AppKeys appKeys() {
  std::ostringstream listing;
  PadInput::listKeys(listing);
  GameWindow::listKeys(listing);
  return setup::AppKeys(listing.str());
}

// The set's options manifest lies in the mods folder of its title.
std::string titleOf(const GameSetup &game) {
  return std::filesystem::path(game.options).parent_path().filename().string();
}

} // namespace

SetInstall::SetInstall(const setup::Kit &kit, const setup::PlayerFiles &player,
                       std::filesystem::path userDir)
    : kit_(kit), player_(player), userDir_(std::move(userDir)) {
}

SetInstall::~SetInstall() {
  if (worker_.joinable()) {
    setup::abandonWork();
    worker_.join();
  }
}

SetInstall::State SetInstall::state(const GameSetup &game) const {
  std::ifstream file(userDir_ / game.options);
  if (!file) {
    return State::Missing;
  }
  const std::string text((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
  std::string error;
  const auto manifest = lucent::json::parse(text, error);
  const lucent::json::Value *made = manifest ? manifest->find(kInputs) : nullptr;
  return made != nullptr && made->string() != nullptr && *made->string() == game.inputs &&
                 !setup::copiedPackChanged(textures(game),
                                           setup::copiedPackOf(userDir_, titleOf(game)))
             ? State::Ready
             : State::Outdated;
}

std::filesystem::path SetInstall::textures(const GameSetup &game) const {
  return setup::texturesOf(userDir_, titleOf(game));
}

bool SetInstall::plain(const GameSetup &game) const {
  // A pack is placed in a folder of its own.
  return state(game) != State::Missing && !std::filesystem::exists(textures(game) / "pack");
}

void SetInstall::say(const std::string &line) {
  setup::checkAbandoned();
  lucent::info("install", "{}", line);
  const std::scoped_lock lock(lineLock_);
  line_ = line;
}

std::string SetInstall::lastLine() const {
  const std::scoped_lock lock(lineLock_);
  return line_;
}

void SetInstall::work(const std::string &name) {
  try {
    setup::setUp(kit_, setup::gameNamed(name), player_, userDir_, appKeys(),
                 [this](const std::string &line) {
                   say(line);
                 });
    succeeded_ = true;
  } catch (const setup::Refused &refused) {
    failure_ = refused.what();
    refused_ = true;
    lucent::info("install", "refused: {}", failure_);
  } catch (const std::exception &error) {
    failure_ = error.what();
    lucent::error("install", "{}", failure_);
  }
  ended_ = true;
}

void SetInstall::start(const GameSetup &game) {
  if (worker_.joinable()) {
    throw std::logic_error("a setup is already running");
  }
  game_ = game;
  line_.clear();
  failure_.clear();
  refused_ = false;
  succeeded_ = false;
  ended_ = false;
  lucent::info("install", "setting up {}", lucent::text::utf8(game.rom));
  worker_ = std::thread(&SetInstall::work, this, game.name);
}

bool SetInstall::running() {
  if (!worker_.joinable()) {
    return false;
  }
  if (!ended_) {
    return true;
  }
  worker_.join();
  succeeded_ = succeeded_ && state(game_) == State::Ready;
  fresh_ = fresh_ || succeeded_;
  lucent::info("install", "the setup ended, the set is {}", succeeded_ ? "in place" : "missing");
  return false;
}

void takeFolders(setup::PlayerFiles &player, const AppConfig &config) {
  if (!config.roms.empty()) {
    player.takeRoms(config.roms);
  }
  if (!config.mods.empty()) {
    player.takeMods(config.mods);
  }
}

void forgetSets(const setup::Kit &kit, const std::filesystem::path &userDir) {
  for (const setup::GameName &game : setup::kGames) {
    std::filesystem::remove(userDir / setup::manifestOf(setup::GameSet::load(kit, game).titleId));
  }
}

void takeHanded(const setup::Kit &kit, setup::PlayerFiles &player, const AppConfig &config) {
  for (const auto &[game, dump] : config.dumps) {
    player.takeDump(setup::gameNamed(game), dump);
  }
  if (config.mods.empty() || config.mods == player.mods()) {
    return;
  }
  // Before the folder is kept: ended in between, the sets are still made from it.
  forgetSets(kit, config.userDir);
  player.takeMods(config.mods);
}

namespace {

// A launcher reads a line at a time.
std::string oneLine(std::string text) {
  for (size_t end = text.find('\n'); end != std::string::npos; end = text.find('\n', end)) {
    text.replace(end, 1, ". ");
  }
  return text;
}

} // namespace

int prepareAlone(const AppConfig &config) {
  const setup::Kit kit(config.kit);
  setup::PlayerFiles player(kit, config.userDir);
  for (const auto &[game, dump] : config.dumps) {
    try {
      player.takeDump(setup::gameNamed(game), dump);
    } catch (const setup::Refused &refused) {
      std::cout << "wrong-input " << game << ' ' << oneLine(refused.what()) << '\n' << std::flush;
      return 1;
    }
  }
  takeHanded(kit, player, config);
  const SetInstall install(kit, player, config.userDir);
  std::vector<std::string> wanted;
  for (const auto &[game, dump] : config.dumps) {
    if (install.wanted(GameLibrary::setupOf(kit, setup::gameNamed(game), dump))) {
      wanted.push_back(game);
    }
  }
  if (wanted.empty()) {
    std::cout << "progress 1 Already built\n" << std::flush;
    return 0;
  }
  // How many lines a setup says depends on what it downloads: each takes this share of what is
  // left.
  constexpr double kStage = 0.2;
  const double share = 1.0 / static_cast<double>(wanted.size());
  double left = 1.0;
  try {
    for (const std::string &game : wanted) {
      const double after = left - share;
      setup::setUp(kit, setup::gameNamed(game), player, config.userDir, appKeys(),
                   [&](const std::string &line) {
                     left -= (left - after) * kStage;
                     std::cout << std::format("progress {:.2f} {}\n", 1.0 - left, oneLine(line))
                               << std::flush;
                   });
      left = after;
    }
  } catch (const setup::Refused &refused) {
    std::cout << refused.what() << '\n' << std::flush;
    return 1;
  }
  std::cout << "progress 1 Ready to play\n" << std::flush;
  return 0;
}

int setUpAlone(const AppConfig &config) {
  try {
    const setup::Kit kit(config.kit);
    setup::PlayerFiles player(kit, config.userDir);
    takeFolders(player, config);
    setup::setUp(kit, setup::gameNamed(config.setUp), player, config.userDir, appKeys(),
                 [](const std::string &line) {
                   std::cout << line << '\n' << std::flush;
                 });
    return 0;
  } catch (const setup::Refused &refused) {
    std::cerr << refused.what() << '\n';
    return 1;
  }
}

} // namespace z3d::app
