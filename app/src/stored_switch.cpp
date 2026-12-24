#include "stored_switch.hpp"

#include <lucent/json.h>
#include <lucent/platform.h>

#include <fstream>
#include <iterator>
#include <stdexcept>
#include <utility>

namespace z3d::app {

StoredSwitch::StoredSwitch(std::filesystem::path stored, Key key)
    : stored_(std::move(stored)), key_(std::move(key)), on_(key_.unchosen) {
  if (stored_.empty()) {
    return;
  }
  std::ifstream file(stored_);
  if (!file) {
    return;
  }
  const std::string text((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
  std::string error;
  const auto document = lucent::json::parse(text, error);
  if (!document) {
    throw std::runtime_error(stored_.string() + " is not JSON " + error);
  }
  if (const lucent::json::Value *value = document->find(key_.name)) {
    if (value->boolean() == nullptr) {
      throw std::runtime_error(stored_.string() + ": " + key_.name + " must be true or false");
    }
    on_ = *value->boolean();
  }
}

void StoredSwitch::set(bool on) {
  on_ = on;
  if (stored_.empty()) {
    return;
  }
  std::string error;
  if (!lucent::platform::write_file_atomically(
          stored_, "{\"" + key_.name + "\": " + (on ? "true" : "false") + "}\n", error)) {
    throw std::runtime_error("cannot write " + stored_.string() + ": " + error);
  }
}

} // namespace z3d::app
