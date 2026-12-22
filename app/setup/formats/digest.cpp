#include "formats/digest.hpp"

#include <lucent/content.h>

#include <stdexcept>

namespace z3d::setup {

std::string sha256(View data) {
  return lucent::content::sha256_hex(lucent::content::sha256(std::as_bytes(data)));
}

std::string sha256File(const std::filesystem::path &path) {
  std::string error;
  const auto digest = lucent::content::sha256_file(path, error);
  if (!digest) {
    throw std::runtime_error(error);
  }
  return lucent::content::sha256_hex(*digest);
}

} // namespace z3d::setup
