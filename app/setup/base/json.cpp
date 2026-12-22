#include "base/json.hpp"

#include "base/file.hpp"

#include <stdexcept>
#include <utility>

namespace z3d::setup::json {
namespace {

template <typename T> const T &wanted(const T *found, std::string_view kind) {
  if (found == nullptr) {
    throw std::runtime_error("a table's value is not " + std::string(kind));
  }
  return *found;
}

template <typename T, typename Read>
T memberOr(const Value &object, std::string_view key, T otherwise, const Read &read) {
  const Value *found = object.find(key);
  return found == nullptr ? std::move(otherwise) : T(read(*found));
}

} // namespace

Value load(const std::filesystem::path &path) {
  const Bytes text = readFile(path);
  std::string error;
  auto value =
      lucent::json::parse({reinterpret_cast<const char *>(text.data()), text.size()}, error);
  if (!value) {
    throw std::runtime_error(path.filename().string() + ": " + error);
  }
  return *std::move(value);
}

const Value &at(const Value &object, std::string_view key) {
  const Value *found = object.find(key);
  if (found == nullptr) {
    throw std::runtime_error("a table has no " + std::string(key));
  }
  return *found;
}

const std::string &string(const Value &value) {
  return wanted(value.string(), "a string");
}

int64_t integer(const Value &value) {
  const auto number = value.integer();
  return wanted(number ? &*number : nullptr, "a whole number");
}

double real(const Value &value) {
  const auto number = value.real();
  return wanted(number ? &*number : nullptr, "a number");
}

bool boolean(const Value &value) {
  return wanted(value.boolean(), "true or false");
}

const Array &array(const Value &value) {
  return wanted(value.array(), "a list");
}

const Object &object(const Value &value) {
  return wanted(value.object(), "a table");
}

std::string string(const Value &object, std::string_view key, std::string_view otherwise) {
  return memberOr(object, key, std::string(otherwise), [](const Value &value) {
    return string(value);
  });
}

int64_t integer(const Value &object, std::string_view key, int64_t otherwise) {
  return memberOr(object, key, otherwise, [](const Value &value) {
    return integer(value);
  });
}

double real(const Value &object, std::string_view key, double otherwise) {
  return memberOr(object, key, otherwise, [](const Value &value) {
    return real(value);
  });
}

bool boolean(const Value &object, std::string_view key, bool otherwise) {
  return memberOr(object, key, otherwise, [](const Value &value) {
    return boolean(value);
  });
}

} // namespace z3d::setup::json
