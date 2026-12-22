#include "base/file.hpp"

#include <fstream>

namespace z3d::setup {

Bytes readFile(const std::filesystem::path &path) {
  std::ifstream file(path, std::ios::binary);
  Bytes data(file ? std::filesystem::file_size(path) : 0);
  if (!file || !file.read(reinterpret_cast<char *>(data.data()),
                          static_cast<std::streamsize>(data.size()))) {
    throw std::runtime_error("cannot read " + path.string());
  }
  return data;
}

void writeFile(const std::filesystem::path &path, View data) {
  std::filesystem::create_directories(path.parent_path());
  std::ofstream file(path, std::ios::binary | std::ios::trunc);
  file.write(reinterpret_cast<const char *>(data.data()),
             static_cast<std::streamsize>(data.size()));
  file.close();
  if (!file) {
    throw std::runtime_error("cannot write " + path.string());
  }
}

} // namespace z3d::setup
