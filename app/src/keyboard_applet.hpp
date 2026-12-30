// The console's software keyboard as the core asks for it, held for the player: a game that opens
// it (MM3D's file select, without the patch) waits until name_keyboard.hpp has an answer. The
// core's own stand-in answers with the console's user name at once, which the tools' hidden runs
// keep.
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
  void ShowError(const std::string & /*error*/) override {
  }

  [[nodiscard]] bool waiting() override {
    return waiting_;
  }
  [[nodiscard]] size_t longest() const override {
    return config.max_text_length;
  }
  [[nodiscard]] bool cancellable() const override {
    return config.button_config == Frontend::ButtonConfig::Dual ||
           config.button_config == Frontend::ButtonConfig::Triple;
  }
  // With the keyboard's last button, its OK.
  [[nodiscard]] bool confirm(const std::string &text) override {
    const bool none = config.button_config == Frontend::ButtonConfig::None;
    return answer(text, none ? uint8_t{0} : static_cast<uint8_t>(config.button_config));
  }
  void cancel() override {
    (void)answer({}, 0);
  }

private:
  bool answer(const std::string &text, uint8_t button) {
    waiting_ = Finalize(text, button) != Frontend::ValidationError::None;
    return !waiting_;
  }

  bool waiting_ = false;
};

} // namespace z3d::app
