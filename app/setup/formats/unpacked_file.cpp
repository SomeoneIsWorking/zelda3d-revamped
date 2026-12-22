#include "formats/unpacked_file.hpp"

#include "formats/unreadable.hpp"
#include "formats/utf8_path.hpp"

#include <lucent/text.h>

#include <algorithm>
#include <stdexcept>
#include <string>

namespace z3d::setup {

UnpackedFile::UnpackedFile(const std::filesystem::path &target, std::string_view name) {
  const std::filesystem::path inside = utf8Path(name);
  if (inside.empty() || !inside.has_filename() || inside.has_root_path() ||
      std::find(inside.begin(), inside.end(), "..") != inside.end()) {
    throw Unreadable(std::string(name) + " leaves the archive's folder");
  }
  path_ = target / inside;
  std::filesystem::create_directories(path_.parent_path());
  stream_.open(path_, std::ios::binary | std::ios::trunc);
  if (!stream_) {
    throw std::runtime_error("cannot write " + lucent::text::utf8(path_));
  }
}

void UnpackedFile::write(View data) {
  stream_.write(reinterpret_cast<const char *>(data.data()),
                static_cast<std::streamsize>(data.size()));
}

void UnpackedFile::close() {
  stream_.close();
  if (!stream_) {
    throw std::runtime_error("cannot write " + lucent::text::utf8(path_));
  }
}

} // namespace z3d::setup
