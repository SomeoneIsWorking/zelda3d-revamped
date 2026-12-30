#include "typed_name.hpp"

#include "game_window.hpp"
#include "pad_input.hpp"
#include "typed_text.hpp"

#include <SDL3/SDL.h>
#include <lucent/log.h>

#include <array>
#include <functional>

namespace z3d::app {
namespace {

constexpr uint16_t kBackspace = 0x08;
constexpr uint16_t kEnter = 0x0D;
constexpr uint16_t kEscape = 0x1B;

} // namespace

TypedName::TypedName(Emulator &emulator, GameWindow &window, PadInput &pad,
                     const std::filesystem::path &manifest)
    : emulator_(emulator), window_(window), pad_(pad), link_(LinkFields::read(manifest)) {
  if (link_ && link_->has("name_entry")) {
    frameObservation_ = emulator_.onFrame([this] {
      update();
    });
  }
}

TypedName::~TypedName() {
  enter(NameEntry::None);
}

void TypedName::update() {
  if (!link_) {
    return;
  }
  const LinkFields &link = *link_;
  // Each time: a loaded state or a patch read again brings its own.
  std::array<uint8_t, 1> entry{};
  if (!emulator_.read(link.at("name_entry"), entry)) {
    entry = {};
  }
  enter(static_cast<NameEntry>(entry[0]));
  if (waiting_.empty()) {
    return;
  }
  std::array<uint8_t, 2> taken{};
  if (emulator_.read(link.at("name_typed"), taken) && taken == std::array<uint8_t, 2>{}) {
    const uint16_t next = waiting_.front();
    waiting_.pop_front();
    const std::array<uint8_t, 2> given{static_cast<uint8_t>(next),
                                       static_cast<uint8_t>(next >> 8U)};
    (void)emulator_.write(link.at("name_typed"), given);
  }
}

void TypedName::enter(NameEntry entry) {
  if (entry == entry_) {
    return;
  }
  const bool letters = entry == NameEntry::Letters;
  if (letters != (entry_ == NameEntry::Letters)) {
    waiting_.clear();
    pad_.typeText(letters);
    lucent::info("menu", "the game's keyboard: {}", letters ? "takes letters" : "done");
  }
  text_ = letters ? std::make_unique<TypedText>(window_.sdlWindow()) : nullptr;
  entry_ = entry;
  window_.listen(entry == NameEntry::None ? std::function<void(const SDL_Event &)>()
                                          : [this](const SDL_Event &event) {
                                              typed(event);
                                            });
}

void TypedName::typed(const SDL_Event &event) {
  const size_t before = waiting_.size();
  if (event.type == SDL_EVENT_KEY_DOWN) {
    const SDL_Scancode key = event.key.scancode;
    const bool enter = key == SDL_SCANCODE_RETURN || key == SDL_SCANCODE_KP_ENTER;
    if (key == SDL_SCANCODE_BACKSPACE) {
      waiting_.push_back(kBackspace);
    } else if (enter && !event.key.repeat && (event.key.mod & SDL_KMOD_ALT) == 0) {
      waiting_.push_back(kEnter);
    } else if ((key == kSettingsKey || key == kBackKey) && !event.key.repeat) {
      waiting_.push_back(kEscape);
    }
  } else if (entry_ == NameEntry::Letters) {
    for (const uint16_t character : typedCharacters(event)) {
      waiting_.push_back(character);
    }
  }
  if (waiting_.size() > before) {
    pad_.setDevice(HostDevice::Keyboard);
  }
}

} // namespace z3d::app
