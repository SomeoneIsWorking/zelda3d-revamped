// Whose buttons a pad's prompts show: an Xbox pad's or a PlayStation one's. One choice for every
// game, kept in a JSON file of its own ({"icons": "playstation"}). Until the player chooses, and
// with "auto", the pad last pressed says it; Steam's own pad says Xbox whatever is behind it, which
// the choice is for.
#pragma once

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <string_view>

namespace z3d::app {

enum class PadArt : uint8_t { Xbox, PlayStation };

class ButtonIcons {
public:
  // An empty path keeps "auto" and saves nothing.
  explicit ButtonIcons(std::filesystem::path stored);

  // None for the pad's own.
  [[nodiscard]] std::optional<PadArt> chosen() const;
  [[nodiscard]] std::string_view name() const;
  // The next one, or the one before for -1, round from either end; saved.
  void step(int direction);

private:
  std::filesystem::path stored_;
  size_t chosen_ = 0;
};

} // namespace z3d::app
