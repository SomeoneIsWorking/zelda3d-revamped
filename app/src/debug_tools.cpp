#include "debug_tools.hpp"

#include "emulator.hpp"
#include "local_time.hpp"

#include <lucent/json.h>
#include <lucent/log.h>

#include <array>
#include <chrono>
#include <ctime>
#include <fstream>
#include <iterator>
#include <stdexcept>
#include <utility>

namespace z3d::app {
namespace {

std::optional<lucent::json::Value> readJson(const std::filesystem::path &path) {
  std::ifstream file(path);
  if (!file) {
    return std::nullopt;
  }
  const std::string json((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
  std::string error;
  auto document = lucent::json::parse(json, error);
  if (!document) {
    throw std::runtime_error(path.string() + " is not JSON " + error);
  }
  return document;
}

std::string text(const lucent::json::Value &object, std::string_view key) {
  const lucent::json::Value *value = object.find(key);
  return value != nullptr && value->string() != nullptr ? *value->string() : std::string();
}

uint16_t number(const lucent::json::Value &object, std::string_view key) {
  const lucent::json::Value *value = object.find(key);
  const auto integer = value != nullptr ? value->integer() : std::nullopt;
  if (!integer || *integer < 0 || *integer > UINT16_MAX) {
    throw std::runtime_error("debug: \"" + std::string(key) + "\" wants a 16-bit number");
  }
  return static_cast<uint16_t>(*integer);
}

const lucent::json::Array &list(const lucent::json::Value &object, std::string_view key) {
  static const lucent::json::Array kNone;
  const lucent::json::Value *value = object.find(key);
  return value != nullptr && value->array() != nullptr ? *value->array() : kNone;
}

// The sidecar beside a saved state: the set it was made with and when.
std::filesystem::path sidecar(const std::filesystem::path &state) {
  return std::filesystem::path(state).concat(".json");
}

std::string now() {
  return localTime(std::chrono::system_clock::to_time_t(std::chrono::system_clock::now()),
                   "%m-%d %H:%M");
}

} // namespace

DebugTools::DebugTools(Emulator &emulator, Files files)
    : emulator_(emulator), stateFile_(std::move(files.state)), uses_(files.used ? 1 : 0) {
  const std::optional<lucent::json::Value> document = readJson(files.manifest);
  if (!document) {
    return;
  }
  inputs_ = text(*document, "inputs");
  const lucent::json::Value *debug = document->find("debug");
  std::optional<LinkFields> link = LinkFields::read(files.manifest);
  if (debug == nullptr || !link || !link->has("debug_ask")) {
    return;
  }
  link_ = std::move(link);
  for (const lucent::json::Value &area : list(*debug, "areas")) {
    DebugArea found{text(area, "name"), {}};
    for (const lucent::json::Value &place : list(area, "places")) {
      found.places.push_back({text(place, "name"), number(place, "entrance")});
    }
    areas_.push_back(std::move(found));
  }
  for (const lucent::json::Value &time : list(*debug, "times")) {
    times_.push_back({text(time, "label"), number(time, "clock"), number(time, "day")});
  }
}

DebugState DebugTools::state() const {
  std::array<uint8_t, 1> byte{};
  if (!link_ || !emulator_.read(link_->at("debug_state"), byte) ||
      byte[0] > static_cast<uint8_t>(DebugState::Down)) {
    return DebugState::NotInPlay;
  }
  return static_cast<DebugState>(byte[0]);
}

std::string_view DebugTools::refusal(DebugState state) {
  switch (state) {
  case DebugState::Ready:
    return {};
  case DebugState::NotInPlay:
    return "no file is loaded";
  case DebugState::Cutscene:
    return "a cutscene is playing";
  case DebugState::SceneChange:
    return "the scene is changing";
  case DebugState::Busy:
    return "a text box, menu or door holds Link";
  case DebugState::Down:
    return "Link is down";
  }
  return "the game is busy";
}

bool DebugTools::ask(DebugAsk what, uint16_t first, uint16_t second) {
  const DebugState now = state();
  if (now != DebugState::Ready || !link_) {
    lucent::info("menu", "debug: refused: {}", refusal(now));
    return false;
  }
  return send(what, first, second);
}

bool DebugTools::send(DebugAsk what, uint16_t first, uint16_t second) {
  if (!link_) {
    return false;
  }
  const uint32_t both = first | static_cast<uint32_t>(second) << 16U;
  const std::array<uint8_t, 4> values{static_cast<uint8_t>(both), static_cast<uint8_t>(both >> 8U),
                                      static_cast<uint8_t>(both >> 16U),
                                      static_cast<uint8_t>(both >> 24U)};
  const std::array<uint8_t, 1> kind{static_cast<uint8_t>(what)};
  ++uses_;
  // The values first: the patch reads them once it sees the ask.
  return emulator_.write(link_->at("debug_value"), values) &&
         emulator_.write(link_->at("debug_ask"), kind);
}

bool DebugTools::warp(const DebugPlace &place) {
  if (!ask(DebugAsk::Warp, place.entrance, 0)) {
    return false;
  }
  lucent::info("menu", "debug: warp to {} (entrance 0x{:04X})", place.name, place.entrance);
  return true;
}

bool DebugTools::refill() {
  if (!ask(DebugAsk::Refill, 0, 0)) {
    return false;
  }
  lucent::info("menu", "debug: refill");
  return true;
}

bool DebugTools::setTime(const DebugTime &time) {
  if (!ask(DebugAsk::Time, time.clock, time.day)) {
    return false;
  }
  lucent::info("menu", "debug: time {}", time.label);
  return true;
}

bool DebugTools::loadFile(uint16_t number) {
  if (!link_ || state() != DebugState::NotInPlay || !send(DebugAsk::File, number, 0)) {
    return false;
  }
  lucent::info("menu", "debug: file {}", number);
  return true;
}

std::optional<std::string> DebugTools::savedState() const {
  std::error_code error;
  if (!std::filesystem::exists(stateFile_, error)) {
    return std::nullopt;
  }
  const std::optional<lucent::json::Value> facts = readJson(sidecar(stateFile_));
  return facts ? text(*facts, "saved") : std::string();
}

bool DebugTools::saveState() {
  const std::optional<std::vector<uint8_t>> state = emulator_.saveState();
  if (!state) {
    lucent::warn("menu", "debug: the core made no state");
    return false;
  }
  std::error_code error;
  std::filesystem::create_directories(stateFile_.parent_path(), error);
  std::ofstream file(stateFile_, std::ios::binary);
  file.write(reinterpret_cast<const char *>(state->data()),
             static_cast<std::streamsize>(state->size()));
  std::ofstream facts(sidecar(stateFile_));
  facts << "{\"inputs\": \"" << inputs_ << "\", \"saved\": \"" << now() << "\"}\n";
  if (!file || !facts) {
    lucent::warn("menu", "debug: cannot write {}", stateFile_.string());
    return false;
  }
  lucent::info("menu", "debug: state saved, {} bytes", state->size());
  return true;
}

bool DebugTools::loadState() {
  std::ifstream file(stateFile_, std::ios::binary);
  if (!file) {
    lucent::info("menu", "debug: no state saved");
    return false;
  }
  const std::optional<lucent::json::Value> facts = readJson(sidecar(stateFile_));
  if (!facts || text(*facts, "inputs") != inputs_) {
    // A state carries the game files and patch of its run (docs/app.md "Options").
    lucent::info("menu", "debug: the state was saved with another install of the game's set");
    return false;
  }
  std::vector<uint8_t> state((std::istreambuf_iterator<char>(file)),
                             std::istreambuf_iterator<char>());
  if (!emulator_.loadState(std::move(state))) {
    lucent::warn("menu", "debug: the core refused the state");
    return false;
  }
  ++uses_;
  lucent::info("menu", "debug: state loaded");
  return true;
}

} // namespace z3d::app
