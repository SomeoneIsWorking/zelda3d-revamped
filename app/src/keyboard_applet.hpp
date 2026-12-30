// The console's software keyboard as the core asks for it, held for the player: a game that opens
// it (file select's name) waits until keyboard_screen.hpp has an answer. The core's own stand-in
// answers with the console's user name at once, which the tools' hidden runs keep.
#pragma once

#include "asked_name.hpp"

#include <core/frontend/applets/swkbd.h>

#include <cstdint>
#include <string>

namespace z3d::app {

class KeyboardApplet final : public Frontend::SoftwareKeyboard, public AskedName {
public:
  void Execute(const Frontend::KeyboardConfig &asked) override {
    SoftwareKeyboard::Execute(asked);
    waiting_ = true;
  }
  void ShowError(const std::string &error) override {
    error_ = error;
  }

  [[nodiscard]] bool waiting() override {
    return waiting_;
  }
  [[nodiscard]] size_t longest() const override {
    return config.max_text_length;
  }
  [[nodiscard]] std::string error() const override {
    return error_;
  }
  [[nodiscard]] bool cancellable() const override {
    return config.button_config == Frontend::ButtonConfig::Dual ||
           config.button_config == Frontend::ButtonConfig::Triple;
  }
  [[nodiscard]] uint32_t firstFile() const override {
    return 0;
  }
  // With the keyboard's last button, its OK.
  [[nodiscard]] std::string confirm(const std::string &text) override {
    const bool none = config.button_config == Frontend::ButtonConfig::None;
    return refusal(answer(text, none ? uint8_t{0} : static_cast<uint8_t>(config.button_config)));
  }
  void cancel() override {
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

  static std::string refusal(Frontend::ValidationError error) {
    using Frontend::ValidationError;
    switch (error) {
    case ValidationError::None:
      return {};
    case ValidationError::EmptyInputNotAllowed:
    case ValidationError::BlankInputNotAllowed:
      return "Enter at least one letter";
    case ValidationError::MaxLengthExceeded:
      return "That is too long";
    case ValidationError::FixedLengthRequired:
      return "That is too short";
    case ValidationError::MaxDigitsExceeded:
      return "That has too many digits";
    default:
      return "The game does not take that";
    }
  }

  bool waiting_ = false;
  std::string error_;
};

} // namespace z3d::app
