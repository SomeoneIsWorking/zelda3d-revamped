#include "link_fields.hpp"

#include <lucent/json.h>

#include <fstream>
#include <iterator>
#include <stdexcept>

namespace z3d::app {

std::optional<LinkFields> LinkFields::read(const std::filesystem::path &manifest) {
  std::ifstream file(manifest);
  if (!file) {
    return std::nullopt;
  }
  const std::string json((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
  std::string error;
  const auto document = lucent::json::parse(json, error);
  if (!document) {
    throw std::runtime_error(manifest.string() + " is not JSON " + error);
  }
  const lucent::json::Value *link = document->find("link");
  const lucent::json::Object *table = link != nullptr ? link->object() : nullptr;
  if (table == nullptr) {
    return std::nullopt;
  }
  LinkFields out;
  out.manifest_ = manifest;
  for (const auto &[name, value] : *table) {
    if (const auto integer = value.integer()) {
      out.fields_.emplace(name, static_cast<uint32_t>(*integer));
    }
  }
  return out;
}

bool LinkFields::has(std::string_view name) const {
  return fields_.find(name) != fields_.end();
}

uint32_t LinkFields::at(std::string_view name) const {
  const auto found = fields_.find(name);
  if (found == fields_.end()) {
    throw std::runtime_error(manifest_.string() + ": \"link\" wants " + std::string(name) +
                             "; install the game's set again");
  }
  return found->second;
}

} // namespace z3d::app
