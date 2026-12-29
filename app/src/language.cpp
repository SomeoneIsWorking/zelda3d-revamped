#include "language.hpp"

#include "core/hle/service/cfg/cfg.h"

#include <SDL3/SDL_locale.h>
#include <SDL3/SDL_stdinc.h>
#include <lucent/json.h>
#include <lucent/log.h>
#include <lucent/platform.h>

#include <algorithm>
#include <array>
#include <fstream>
#include <iterator>
#include <memory>
#include <optional>
#include <span>
#include <stdexcept>
#include <string>
#include <utility>

namespace z3d::app {
namespace {

constexpr const char *kKey = "language";

struct Spoken {
  // ISO 639, as the file and the computer name it.
  std::string_view code;
  std::string_view name;
  Service::CFG::SystemLanguage system;
};
// What the USA dumps hold.
constexpr std::array kSpoken{Spoken{"en", "English", Service::CFG::LANGUAGE_EN},
                             Spoken{"fr", "Français", Service::CFG::LANGUAGE_FR},
                             Spoken{"es", "Español", Service::CFG::LANGUAGE_ES}};

std::optional<size_t> spoken(std::string_view code) {
  const auto found = std::ranges::find(kSpoken, code, &Spoken::code);
  return found != kSpoken.end() ? std::optional<size_t>(found - kSpoken.begin()) : std::nullopt;
}

// The first of the computer's languages that the games have, else English.
size_t computers() {
  int count = 0;
  const std::unique_ptr<SDL_Locale *, decltype(&SDL_free)> locales(SDL_GetPreferredLocales(&count),
                                                                   SDL_free);
  if (locales != nullptr) {
    for (const SDL_Locale *locale : std::span(locales.get(), static_cast<size_t>(count))) {
      if (const auto found = spoken(locale->language)) {
        return *found;
      }
    }
  }
  return 0;
}

// The player's choice; none until they make one.
std::optional<size_t> kept(const std::filesystem::path &stored) {
  std::ifstream file(stored);
  if (!file) {
    return std::nullopt;
  }
  const std::string text((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
  std::string error;
  const auto document = lucent::json::parse(text, error);
  const lucent::json::Value *value = document ? document->find(kKey) : nullptr;
  const auto found =
      value != nullptr && value->string() != nullptr ? spoken(*value->string()) : std::nullopt;
  if (!found) {
    throw std::runtime_error(stored.string() + " names no language of the games " + error);
  }
  return found;
}

} // namespace

Language::Language(std::filesystem::path stored) : stored_(std::move(stored)) {
  const auto mine = kept(stored_);
  chosen_ = mine ? *mine : computers();
  lucent::info("z3d", "language: {}{}", kSpoken[chosen_].code, mine ? "" : ", the computer's");
}

std::string_view Language::name() const {
  return kSpoken[chosen_].name;
}

uint8_t Language::system() const {
  return static_cast<uint8_t>(kSpoken[chosen_].system);
}

void Language::step(int direction) {
  chosen_ = (chosen_ + (direction < 0 ? kSpoken.size() - 1 : 1)) % kSpoken.size();
  std::string error;
  if (!lucent::platform::write_file_atomically(stored_,
                                               "{\"" + std::string(kKey) + "\": \"" +
                                                   std::string(kSpoken[chosen_].code) + "\"}\n",
                                               error)) {
    throw std::runtime_error("cannot write " + stored_.string() + ": " + error);
  }
}

} // namespace z3d::app
