// One on or off choice of the player's in a JSON file of its own: {"<key>": true}.
#pragma once

#include <filesystem>
#include <string>

namespace z3d::app {

class StoredSwitch {
public:
  struct Key {
    std::string name;
    // Until the player chooses.
    bool unchosen = true;
  };

  // An empty path keeps `unchosen` and saves nothing.
  StoredSwitch(std::filesystem::path stored, Key key);

  [[nodiscard]] bool on() const {
    return on_;
  }
  void set(bool on);

private:
  std::filesystem::path stored_;
  Key key_;
  bool on_;
};

} // namespace z3d::app
