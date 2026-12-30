#include "button_icons.hpp"

#include <lucent/json.h>
#include <lucent/platform.h>

#include <algorithm>
#include <array>
#include <fstream>
#include <iterator>
#include <stdexcept>
#include <string>
#include <utility>

namespace z3d::app {
namespace {

constexpr const char *kKey = "icons";

struct Choice {
  // As the file has it.
  std::string_view code;
  std::string_view name;
  std::optional<PadArt> art;
};
constexpr std::array kChoices{Choice{"auto", "Automatic", std::nullopt},
                              Choice{"xbox", "Xbox", PadArt::Xbox},
                              Choice{"playstation", "PlayStation", PadArt::PlayStation}};

} // namespace

ButtonIcons::ButtonIcons(std::filesystem::path stored) : stored_(std::move(stored)) {
  std::ifstream file(stored_);
  if (stored_.empty() || !file) {
    return;
  }
  const std::string text((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
  std::string error;
  const auto document = lucent::json::parse(text, error);
  const lucent::json::Value *value = document ? document->find(kKey) : nullptr;
  const auto *found = value != nullptr && value->string() != nullptr
                          ? std::ranges::find(kChoices, *value->string(), &Choice::code)
                          : kChoices.end();
  if (found == kChoices.end()) {
    throw std::runtime_error(stored_.string() + " names no button icons " + error);
  }
  chosen_ = static_cast<size_t>(found - kChoices.begin());
}

std::optional<PadArt> ButtonIcons::chosen() const {
  return kChoices[chosen_].art;
}

std::string_view ButtonIcons::name() const {
  return kChoices[chosen_].name;
}

void ButtonIcons::step(int direction) {
  chosen_ = (chosen_ + (direction < 0 ? kChoices.size() - 1 : 1)) % kChoices.size();
  if (stored_.empty()) {
    return;
  }
  std::string error;
  if (!lucent::platform::write_file_atomically(stored_,
                                               "{\"" + std::string(kKey) + "\": \"" +
                                                   std::string(kChoices[chosen_].code) + "\"}\n",
                                               error)) {
    throw std::runtime_error("cannot write " + stored_.string() + ": " + error);
  }
}

} // namespace z3d::app
