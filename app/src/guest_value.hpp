// Values in the game's memory and conditions on them, as the tables in z3d-options.json name them
// (the HUD's elements, the achievements): { address, bytes } with pointer, hop, mask and shift, and
// in a condition equals (one value or several), or least and most; except lists
// values it is not.
#pragma once

#include <lucent/json.h>

#include <cstdint>
#include <optional>
#include <string_view>
#include <vector>

namespace z3d::app {

class Emulator;

// A little-endian unsigned value in guest memory; `bytes` 0 is no value. With `pointer`, the
// address is an offset from what that guest pointer holds, or with `hop` from the pointer kept
// that far into what it holds (the player actor in the play state). A bit field is masked, then
// shifted down.
struct GuestValue {
  uint32_t address = 0;
  uint8_t bytes = 0;
  uint32_t pointer = 0;
  uint8_t shift = 0;
  uint32_t mask = UINT32_MAX;
  std::optional<uint32_t> hop = std::nullopt;

  static GuestValue parse(const lucent::json::Value &table);
  // The table at `key`; no value without one.
  static GuestValue parse(const lucent::json::Value &object, std::string_view key);
  // None when its memory is not there.
  [[nodiscard]] std::optional<uint32_t> read(const Emulator &emulator) const;
};

// Holds while the value reads `least` to `most`, or one of `among` where it names any, and never
// for one of `except`.
struct GuestCondition {
  GuestValue value;
  uint32_t least = 0;
  uint32_t most = 0;
  std::vector<uint32_t> among;
  std::vector<uint32_t> except;

  // The list at `key`; empty without one.
  static std::vector<GuestCondition> parse(const lucent::json::Value &object, std::string_view key);
  [[nodiscard]] bool holds(const Emulator &emulator) const;
};

// Whether every one holds; so without any.
[[nodiscard]] bool allHold(const std::vector<GuestCondition> &conditions, const Emulator &emulator);

// The whole number at `key` of a table, `otherwise` without one.
[[nodiscard]] uint32_t tableInteger(const lucent::json::Value &object, std::string_view key,
                                    uint32_t otherwise);

} // namespace z3d::app
