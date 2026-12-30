// A text a game waits for, which name_keyboard.hpp asks the player: a new file's name. MM3D's patch
// asks through the link block and the game goes on behind (LinkName; patch/mm3d/asked_name.cpp);
// without it the game asks the console's keyboard (keyboard_applet.hpp).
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
  // Whether the text is taken; the game waits on otherwise.
  [[nodiscard]] virtual bool confirm(const std::string &text) = 0;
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
  [[nodiscard]] bool confirm(const std::string &text) override;
  void cancel() override;

private:
  void answer(NameAnswer how);

  Emulator &emulator_;
  std::optional<LinkFields> link_;
};

} // namespace z3d::app
