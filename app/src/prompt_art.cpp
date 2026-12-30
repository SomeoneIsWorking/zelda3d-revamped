#include "prompt_art.hpp"

#include <lucent/text.h>

#include <SDL3/SDL_iostream.h>
#include <SDL3_image/SDL_image.h>

#include <algorithm>
#include <cmath>
#include <string>

namespace z3d::app {

std::filesystem::path setArtFile(const std::filesystem::path &assets, std::string_view set,
                                 std::string_view name) {
  return assets / "sets" / set / (std::string(name) + ".svg");
}

SDL_Surface *loadSetArt(const std::filesystem::path &assets, std::string_view set,
                        std::string_view name, int width, int height) {
  SDL_IOStream *stream =
      SDL_IOFromFile(lucent::text::utf8(setArtFile(assets, set, name)).c_str(), "rb");
  if (stream == nullptr) {
    return nullptr;
  }
  SDL_Surface *surface = IMG_LoadSizedSVG_IO(stream, width, height);
  SDL_CloseIO(stream);
  return surface;
}

SDL_Surface *drawnSvg(const std::string &art, int width, int height) {
  SDL_IOStream *stream = SDL_IOFromConstMem(art.data(), art.size());
  SDL_Surface *surface = stream != nullptr ? IMG_LoadSizedSVG_IO(stream, width, height) : nullptr;
  if (stream != nullptr) {
    SDL_CloseIO(stream);
  }
  return surface;
}

SDL_Surface *loadPicture(const std::filesystem::path &file, int width, int height) {
  SDL_Surface *loaded = IMG_Load(lucent::text::utf8(file).c_str());
  if (loaded == nullptr) {
    return nullptr;
  }
  if (width <= 0 && loaded->h > 0) {
    width = std::max(
        1, static_cast<int>(std::lround(static_cast<float>(loaded->w) * static_cast<float>(height) /
                                        static_cast<float>(loaded->h))));
  }
  SDL_Surface *scaled = SDL_ScaleSurface(loaded, width, height, SDL_SCALEMODE_LINEAR);
  SDL_DestroySurface(loaded);
  return scaled;
}

} // namespace z3d::app
