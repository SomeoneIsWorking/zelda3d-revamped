#include "guest_value.hpp"

#include "emulator.hpp"

#include <algorithm>
#include <array>
#include <span>
#include <stdexcept>
#include <string>
#include <utility>

namespace z3d::app {
namespace {

// The whole numbers listed at `key`; empty without a list.
std::vector<uint32_t> listed(const lucent::json::Value &object, std::string_view key) {
  std::vector<uint32_t> found;
  const lucent::json::Value *list = object.find(key);
  if (list == nullptr || list->array() == nullptr) {
    return found;
  }
  for (const lucent::json::Value &value : *list->array()) {
    const std::optional<int64_t> number = value.integer();
    if (!number) {
      throw std::runtime_error("a condition's \"" + std::string(key) + "\" lists whole numbers");
    }
    found.push_back(static_cast<uint32_t>(*number));
  }
  return found;
}

} // namespace

uint32_t tableInteger(const lucent::json::Value &object, std::string_view key, uint32_t otherwise) {
  const lucent::json::Value *value = object.find(key);
  if (value == nullptr) {
    return otherwise;
  }
  if (!value->integer()) {
    throw std::runtime_error("\"" + std::string(key) + "\" is a whole number");
  }
  return static_cast<uint32_t>(*value->integer());
}

GuestValue GuestValue::parse(const lucent::json::Value &table) {
  GuestValue found{.address = tableInteger(table, "address", 0),
                   .bytes = static_cast<uint8_t>(tableInteger(table, "bytes", 0)),
                   .pointer = tableInteger(table, "pointer", 0),
                   .shift = static_cast<uint8_t>(tableInteger(table, "shift", 0)),
                   .mask = tableInteger(table, "mask", UINT32_MAX)};
  if (table.find("hop") != nullptr) {
    found.hop = tableInteger(table, "hop", 0);
  }
  return found;
}

GuestValue GuestValue::parse(const lucent::json::Value &object, std::string_view key) {
  const lucent::json::Value *value = object.find(key);
  return value != nullptr ? parse(*value) : GuestValue{};
}

std::optional<uint32_t> GuestValue::read(const Emulator &emulator) const {
  if (pointer != 0) {
    std::optional<uint32_t> base = GuestValue{pointer, sizeof(uint32_t)}.read(emulator);
    if (hop && base && *base != 0) {
      base = GuestValue{*base + *hop, sizeof(uint32_t)}.read(emulator);
    }
    return base && *base != 0 ? GuestValue{*base + address, bytes, 0, shift, mask}.read(emulator)
                              : std::nullopt;
  }
  std::array<uint8_t, sizeof(uint32_t)> held{};
  if (bytes == 0 || bytes > held.size() || !emulator.read(address, std::span(held).first(bytes))) {
    return std::nullopt;
  }
  uint32_t result = 0;
  for (size_t i = 0; i < bytes; ++i) {
    result |= static_cast<uint32_t>(held[i]) << (8 * i);
  }
  return (result & mask) >> shift;
}

std::vector<GuestCondition> GuestCondition::parse(const lucent::json::Value &object,
                                                  std::string_view key) {
  std::vector<GuestCondition> found;
  const lucent::json::Value *list = object.find(key);
  if (list == nullptr || list->array() == nullptr) {
    return found;
  }
  for (const lucent::json::Value &entry : *list->array()) {
    GuestCondition condition{GuestValue::parse(entry), 0, UINT32_MAX, {}, listed(entry, "except")};
    if (const lucent::json::Value *equals = entry.find("equals");
        equals != nullptr && equals->array() != nullptr) {
      condition.among = listed(entry, "equals");
    } else {
      condition.least = tableInteger(entry, "equals", tableInteger(entry, "least", 0));
      condition.most = tableInteger(entry, "equals", tableInteger(entry, "most", UINT32_MAX));
    }
    found.push_back(std::move(condition));
  }
  return found;
}

bool GuestCondition::holds(const Emulator &emulator) const {
  const std::optional<uint32_t> found = value.read(emulator);
  if (!found || std::ranges::find(except, *found) != except.end()) {
    return false;
  }
  return among.empty() ? *found >= least && *found <= most
                       : std::ranges::find(among, *found) != among.end();
}

bool allHold(const std::vector<GuestCondition> &conditions, const Emulator &emulator) {
  return std::ranges::all_of(conditions, [&emulator](const GuestCondition &condition) {
    return condition.holds(emulator);
  });
}

} // namespace z3d::app
