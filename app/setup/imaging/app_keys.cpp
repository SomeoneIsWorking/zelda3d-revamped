#include "imaging/app_keys.hpp"

#include <stdexcept>

namespace z3d::setup {

AppKeys::AppKeys(std::string_view listing) {
  while (!listing.empty()) {
    const size_t end = listing.find_first_of("\r\n");
    const std::string_view line = listing.substr(0, end);
    listing.remove_prefix(end == std::string_view::npos ? listing.size() : end + 1);
    if (line.empty()) {
      continue;
    }
    const size_t name = line.find('\t');
    const size_t key = name == std::string_view::npos ? name : line.find('\t', name + 1);
    if (key == std::string_view::npos) {
      throw std::runtime_error("not a key binding: " + std::string(line));
    }
    std::string binding(line.substr(0, key));
    binding[name] = ' ';
    keys_.try_emplace(std::move(binding), line.substr(key + 1));
  }
}

const std::string &AppKeys::key(std::string_view binding) const {
  const auto found = keys_.find(binding);
  if (found == keys_.end()) {
    throw std::runtime_error("the app binds no key to " + std::string(binding));
  }
  return found->second;
}

bool AppKeys::isMouse(std::string_view binding) {
  return binding.starts_with("mouse ");
}

} // namespace z3d::setup
