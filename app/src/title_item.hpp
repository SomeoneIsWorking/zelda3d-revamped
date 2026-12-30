// The item that stands for a game on the title picker, turning: its model, read from the player's
// dump. OoT3D's is the Ocarina of Time, MM3D's Majora's Mask. A game without a dump has a box with
// question marks on its sides.
#pragma once

#include "imaging/image.hpp"
#include "window_presence.hpp"

#include <SDL3/SDL_pixels.h>
#include <SDL3/SDL_rect.h>

#include <array>
#include <cstdint>
#include <filesystem>
#include <string_view>
#include <vector>

struct SDL_Renderer;
struct SDL_Texture;

namespace z3d::app {

class TitleItem {
public:
  // `game` is the name its set goes by ("oot3d", "mm3d"); `window` tells when `renderer`'s textures
  // are gone.
  TitleItem(SDL_Renderer *renderer, WindowPresence &window, std::string_view game,
            const std::filesystem::path &dump);
  // The box.
  TitleItem(SDL_Renderer *renderer, WindowPresence &window, std::string_view game);
  ~TitleItem();
  TitleItem(const TitleItem &) = delete;
  TitleItem &operator=(const TitleItem &) = delete;
  TitleItem(TitleItem &&) = delete;
  TitleItem &operator=(TitleItem &&) = delete;

  struct Look {
    // Radians it has turned from facing the player.
    float turn = 0.0F;
    bool grey = false;
    bool operator==(const Look &) const = default;
  };
  // The light it gives off, behind where draw() puts it in the same `radius`: `strength` 0 to 1.
  struct Light {
    float radius = 0.0F;
    float strength = 0.0F;
  };
  void glow(SDL_FPoint centre, const Light &light) const;
  // Inside a circle of `radius` round `centre`, whichever way it is turned.
  void draw(SDL_FPoint centre, float radius, const Look &look, float alpha);

private:
  TitleItem(SDL_Renderer *renderer, WindowPresence &window, const SDL_FColor &light);
  using Vector = std::array<float, 3>;
  struct Vertex {
    // Its middle at the origin, its farthest point 1 from it.
    Vector position;
    Vector normal;
    SDL_FPoint uv;
  };
  struct Skin {
    SDL_Texture *color = nullptr;
    SDL_Texture *grey = nullptr;
  };
  struct Triangle {
    std::array<uint32_t, 3> corners;
    size_t skin;
  };

  // Its middle to the origin and its farthest point 1 from it.
  void settle();
  void render(int side, const Look &look);
  void makeTextures();
  void dropTextures();

  SDL_Renderer *renderer_;
  std::vector<Vertex> vertices_;
  std::vector<Triangle> triangles_;
  // The skins' pictures in colour, for textures made again.
  std::vector<setup::Image> images_;
  std::vector<Skin> skins_;
  SDL_FColor light_;
  float front_ = 0.0F;
  // How far it leans toward the player.
  float lean_ = 0.0F;
  SDL_Texture *halo_ = nullptr;
  // The item drawn at twice its size, kept while nothing about it changes.
  SDL_Texture *drawn_ = nullptr;
  Look drawnLook_;
  WindowPresence::Watch presence_;
};

} // namespace z3d::app
