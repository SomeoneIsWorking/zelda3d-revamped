#include "imaging/png.hpp"

#include <SDL3/SDL.h>
#include <SDL3_image/SDL_image.h>

#include <algorithm>
#include <fstream>
#include <iterator>
#include <memory>
#include <stdexcept>

namespace z3d::setup {
namespace {

struct Freed {
  void operator()(SDL_Surface *surface) const {
    SDL_DestroySurface(surface);
  }
};
using Surface = std::unique_ptr<SDL_Surface, Freed>;

[[noreturn]] void fail(const char *what) {
  throw std::runtime_error(std::string(what) + ": " + SDL_GetError());
}

struct Closed {
  void operator()(SDL_IOStream *stream) const {
    SDL_CloseIO(stream);
  }
};

} // namespace

Image readPng(View file) {
  SDL_IOStream *stream = SDL_IOFromConstMem(file.data(), file.size());
  const Surface loaded(stream != nullptr ? IMG_LoadTyped_IO(stream, true, "PNG") : nullptr);
  if (loaded == nullptr) {
    fail("a PNG that does not read");
  }
  // Of 16 bits a channel the high byte is kept, as Pillow does; SDL's own conversion rounds.
  const bool deep = SDL_BITSPERPIXEL(loaded->format) > 32;
  const Surface rgba(
      SDL_ConvertSurface(loaded.get(), deep ? SDL_PIXELFORMAT_RGBA64 : SDL_PIXELFORMAT_RGBA32));
  if (rgba == nullptr) {
    fail("a PNG that does not convert");
  }
  Image out({rgba->w, rgba->h}, 4);
  const size_t values = static_cast<size_t>(rgba->w) * 4;
  for (int y = 0; y < rgba->h; ++y) {
    const uint8_t *row =
        static_cast<const uint8_t *>(rgba->pixels) + static_cast<ptrdiff_t>(y) * rgba->pitch;
    if (deep) {
      std::transform(reinterpret_cast<const uint16_t *>(row),
                     reinterpret_cast<const uint16_t *>(row) + values, out.at(0, y),
                     [](uint16_t value) {
                       return static_cast<uint8_t>(value >> 8);
                     });
    } else {
      std::copy_n(row, values, out.at(0, y));
    }
  }
  return out;
}

Image readPng(const std::filesystem::path &file) {
  std::ifstream stream(file, std::ios::binary);
  if (!stream) {
    throw std::runtime_error("no file " + file.string());
  }
  const Bytes bytes{std::istreambuf_iterator<char>(stream), std::istreambuf_iterator<char>()};
  return readPng(View(bytes));
}

Bytes writePng(const Image &image) {
  if (image.channels != 4 && image.channels != 3) {
    throw std::invalid_argument("a PNG of neither RGB nor RGBA");
  }
  // SDL reads the pixels and never writes them here.
  const Surface surface(SDL_CreateSurfaceFrom(
      image.size.width, image.size.height,
      image.channels == 4 ? SDL_PIXELFORMAT_RGBA32 : SDL_PIXELFORMAT_RGB24,
      const_cast<uint8_t *>(image.pixels.data()), image.size.width * image.channels));
  const std::unique_ptr<SDL_IOStream, Closed> stream(SDL_IOFromDynamicMem());
  if (surface == nullptr || stream == nullptr ||
      !IMG_SavePNG_IO(surface.get(), stream.get(), false)) {
    fail("a PNG that does not write");
  }
  const auto size = SDL_GetIOSize(stream.get());
  Bytes out(static_cast<size_t>(std::max<Sint64>(size, 0)));
  if (SDL_SeekIO(stream.get(), 0, SDL_IO_SEEK_SET) != 0 ||
      SDL_ReadIO(stream.get(), out.data(), out.size()) != out.size()) {
    fail("a PNG that does not write");
  }
  return out;
}

} // namespace z3d::setup
