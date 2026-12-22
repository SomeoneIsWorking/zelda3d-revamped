// The console's software keyboard as the core asks for it, held for the player: a game that opens
// it (file select's name) waits until keyboard_screen.hpp has an answer. The core's own stand-in
// answers with the console's user name at once, which the tools' hidden runs keep.
#pragma once

#include <core/frontend/applets/swkbd.h>

#include <cstdint>
#include <string>

namespace z3d::app {

class KeyboardApplet : public Frontend::SoftwareKeyboard {
public:
  void Execute(const Frontend::KeyboardConfig &asked) override {
    SoftwareKeyboard::Execute(asked);
    waiting_ = true;
  }
  void ShowError(const std::string &error) override {
    error_ = error;
  }

  // The game waits for an answer.
  [[nodiscard]] bool waiting() const {
    return waiting_;
  }
  [[nodiscard]] const Frontend::KeyboardConfig &asked() const {
    return config;
  }
  // Why the game refused the last answer, or empty.
  [[nodiscard]] const std::string &error() const {
    return error_;
  }
  [[nodiscard]] bool cancellable() const {
    return config.button_config == Frontend::ButtonConfig::Dual ||
           config.button_config == Frontend::ButtonConfig::Triple;
  }
  // The text with the keyboard's last button, its OK; the game waits on when it breaks a rule.
  [[nodiscard]] Frontend::ValidationError confirm(const std::string &text) {
    const bool none = config.button_config == Frontend::ButtonConfig::None;
    return answer(text, none ? uint8_t{0} : static_cast<uint8_t>(config.button_config));
  }
  void cancel() {
    (void)answer({}, 0);
  }

private:
  Frontend::ValidationError answer(const std::string &text, uint8_t button) {
    const Frontend::ValidationError refused = Finalize(text, button);
    if (refused == Frontend::ValidationError::None) {
      waiting_ = false;
      error_.clear();
    }
    return refused;
  }

  bool waiting_ = false;
  std::string error_;
};

} // namespace z3d::app
