#include "set_install.hpp"

#include "game_window.hpp"
#include "pad_input.hpp"

#include "base/refused.hpp"
#include "base/work.hpp"
#include "install/setup.hpp"

#include <lucent/json.h>
#include <lucent/log.h>
#include <lucent/text.h>

#include <algorithm>
#include <fstream>
#include <iostream>
#include <iterator>
#include <sstream>
#include <stdexcept>
#include <string_view>

namespace z3d::app {
namespace {

// The manifest's key for what the set was made from (tools/z3dmods/set_inputs.py KEY).
constexpr std::string_view kInputs = "inputs";

const setup::GameName &gameNamed(std::string_view name) {
  const auto *const game = std::ranges::find(setup::kGames, name, &setup::GameName::name);
  if (game == setup::kGames.end()) {
    throw std::invalid_argument("no set for a game named " + std::string(name));
  }
  return *game;
}

setup::AppKeys appKeys() {
  std::ostringstream listing;
  PadInput::listKeys(listing);
  GameWindow::listKeys(listing);
  return setup::AppKeys(listing.str());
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
  return made != nullptr && made->string() != nullptr && *made->string() == game.inputs
             ? State::Ready
             : State::Outdated;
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
    setup::setUp(kit_, gameNamed(name), player_, userDir_, appKeys(),
                 [this](const std::string &line) {
                   say(line);
                 });
    succeeded_ = true;
  } catch (const setup::Refused &refused) {
    failure_ = refused.what();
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

int setUpAlone(const AppConfig &config) {
  try {
    const setup::Kit kit(config.kit);
    setup::PlayerFiles player(kit, config.userDir);
    takeFolders(player, config);
    setup::setUp(kit, gameNamed(config.setUp), player, config.userDir, appKeys(),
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
