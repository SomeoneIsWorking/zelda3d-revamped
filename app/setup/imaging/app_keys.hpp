// The app's key and mouse bindings, as `z3d --keys` lists them (app/src/pad_input.hpp listKeys): a
// line a binding, `<table>\t<name>\t<key>`, the key by SDL's name.
#pragma once

#include <map>
#include <string>
#include <string_view>

namespace z3d::setup {

class AppKeys {
public:
  explicit AppKeys(std::string_view listing);

  // The first key of a `<table> <name>`; a mouse button's is its number. Throws when there is none.
  [[nodiscard]] const std::string &key(std::string_view binding) const;
  [[nodiscard]] static bool isMouse(std::string_view binding);

private:
  std::map<std::string, std::string, std::less<>> keys_;
};

} // namespace z3d::setup
