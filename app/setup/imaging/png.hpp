// PNG files.
#pragma once

#include "imaging/image.hpp"

#include <filesystem>

namespace z3d::setup {

// The image as RGBA, whatever the file's own pixels are.
[[nodiscard]] Image readPng(View file);
[[nodiscard]] Image readPng(const std::filesystem::path &file);

// `image` as a PNG of its own channels.
[[nodiscard]] Bytes writePng(const Image &image);

} // namespace z3d::setup
