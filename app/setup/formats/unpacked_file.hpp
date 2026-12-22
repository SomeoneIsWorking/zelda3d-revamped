// One file of an archive as it is written out.
#pragma once

#include "base/bytes.hpp"

#include <filesystem>
#include <fstream>
#include <string_view>

namespace z3d::setup {

class UnpackedFile {
public:
  // `name` (UTF-8, "/" between its parts) under `target`, its folders made. Throws Unreadable for a
  // name that leaves `target`.
  UnpackedFile(const std::filesystem::path &target, std::string_view name);
  void write(View data);
  void close();

private:
  std::filesystem::path path_;
  std::ofstream stream_;
};

} // namespace z3d::setup
