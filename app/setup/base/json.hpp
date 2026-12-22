// Our own JSON tables read with every value wanted: a missing or mistyped one throws, named.
#pragma once

#include <lucent/json.h>

#include <cstdint>
#include <filesystem>
#include <string>
#include <string_view>

namespace z3d::setup::json {

using lucent::json::Array;
using lucent::json::Object;
using lucent::json::Value;

[[nodiscard]] Value load(const std::filesystem::path &path);

// The member `key`; throws when there is none.
[[nodiscard]] const Value &at(const Value &object, std::string_view key);
[[nodiscard]] const std::string &string(const Value &value);
[[nodiscard]] int64_t integer(const Value &value);
[[nodiscard]] double real(const Value &value);
[[nodiscard]] bool boolean(const Value &value);
[[nodiscard]] const Array &array(const Value &value);
[[nodiscard]] const Object &object(const Value &value);

// The member's value, or `otherwise` when there is none.
[[nodiscard]] std::string string(const Value &object, std::string_view key,
                                 std::string_view otherwise);
[[nodiscard]] int64_t integer(const Value &object, std::string_view key, int64_t otherwise);
[[nodiscard]] double real(const Value &object, std::string_view key, double otherwise);
[[nodiscard]] bool boolean(const Value &object, std::string_view key, bool otherwise);

} // namespace z3d::setup::json
