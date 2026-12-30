// A text a game waits for, which keyboard_screen.hpp asks the player: a new file's name. The
// console's keyboard applet (keyboard_applet.hpp) is one; a game that draws a keyboard of its own
// hands the question over in the link block instead (LinkName; patch/oot3d/asked_name.cpp).
#pragma once

#include "link_fields.hpp"

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>

namespace z3d::app {

class Emulator;

class AskedName {
public:
  AskedName() = default;
  virtual ~AskedName() = default;
  AskedName(const AskedName &) = delete;
  AskedName &operator=(const AskedName &) = delete;
  AskedName(AskedName &&) = delete;
  AskedName &operator=(AskedName &&) = delete;

  // The game waits for an answer.
  [[nodiscard]] virtual bool waiting() = 0;
  [[nodiscard]] virtual size_t longest() const = 0;
  [[nodiscard]] virtual bool cancellable() const = 0;
  // Why the game refused the last answer, or empty.
  [[nodiscard]] virtual std::string error() const = 0;
  // The first of the three files that are listed with the new one.
  [[nodiscard]] virtual uint32_t firstFile() const = 0;
  // Empty when the text is taken, else why it is not; the game then waits on.
  [[nodiscard]] virtual std::string confirm(const std::string &text) = 0;
  virtual void cancel() = 0;
};

// In the order of tools/z3dmods/slot_link.py's NAME_ANSWERS.
enum class NameAnswer : uint8_t { None, Given, Cancelled };

class LinkName final : public AskedName {
public:
  LinkName(Emulator &emulator, const std::filesystem::path &manifest);

  // The game's patch asks this way.
  [[nodiscard]] bool asks() const {
    return link_.has_value();
  }
  [[nodiscard]] bool waiting() override;
  [[nodiscard]] size_t longest() const override;
  [[nodiscard]] bool cancellable() const override {
    return true;
  }
  [[nodiscard]] std::string error() const override {
    return {};
  }
  [[nodiscard]] uint32_t firstFile() const override {
    return firstFile_;
  }
  [[nodiscard]] std::string confirm(const std::string &text) override;
  void cancel() override;

private:
  void answer(NameAnswer how);

  Emulator &emulator_;
  std::optional<LinkFields> link_;
  uint32_t firstFile_ = 0;
};

} // namespace z3d::app
