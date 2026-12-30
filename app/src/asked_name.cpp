#include "asked_name.hpp"

#include "emulator.hpp"

#include <SDL3/SDL.h>

#include <algorithm>
#include <array>
#include <span>

namespace z3d::app {
namespace {

constexpr size_t kLetters = 8;

} // namespace

LinkName::LinkName(Emulator &emulator, const std::filesystem::path &manifest)
    : emulator_(emulator), link_(LinkFields::read(manifest)) {
  if (link_ && !link_->has("name_asked")) {
    link_.reset();
  }
}

size_t LinkName::longest() const {
  return kLetters;
}

bool LinkName::waiting() {
  if (!link_) {
    return false;
  }
  // Each time: a loaded state or a patch read again brings its own.
  constexpr std::array<uint8_t, 1> kHere{1};
  std::array<uint8_t, 1> asked{};
  if (!emulator_.write(link_->at("name_screen"), kHere) ||
      !emulator_.read(link_->at("name_asked"), asked) || asked[0] == 0) {
    return false;
  }
  firstFile_ = asked[0] - 1U;
  return true;
}

std::string LinkName::confirm(const std::string &text) {
  if (std::ranges::all_of(text, [](char letter) {
        return letter == ' ';
      })) {
    return "Enter at least one letter";
  }
  // The screen takes Latin-1's characters alone, each one unit of UTF-16.
  std::array<uint8_t, 2 * kLetters> letters{};
  const char *rest = text.c_str();
  for (size_t at = 0; at < letters.size() && *rest != '\0'; at += 2) {
    const uint32_t letter = SDL_StepUTF8(&rest, nullptr);
    letters.at(at) = static_cast<uint8_t>(letter);
    letters.at(at + 1) = static_cast<uint8_t>(letter >> 8U);
  }
  if (link_) {
    (void)emulator_.write(link_->at("name"), letters);
  }
  answer(NameAnswer::Given);
  return {};
}

void LinkName::cancel() {
  answer(NameAnswer::Cancelled);
}

void LinkName::answer(NameAnswer how) {
  if (!link_) {
    return;
  }
  constexpr std::array<uint8_t, 1> kNone{};
  const std::array<uint8_t, 1> kind{static_cast<uint8_t>(how)};
  (void)emulator_.write(link_->at("name_answer"), kind);
  (void)emulator_.write(link_->at("name_asked"), kNone);
}

} // namespace z3d::app
