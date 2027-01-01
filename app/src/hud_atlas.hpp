// The HUD's art at the window's size: port-assets SVGs, lettering and item icons rasterized into
// the one image the core draws quads of (Settings::values.overlay_image).
#pragma once

#include "common/settings.h"

#include <cstdint>
#include <filesystem>
#include <map>
#include <memory>
#include <string>
#include <string_view>
#include <tuple>
#include <vector>

struct TTF_Font;
struct SDL_Surface;

namespace z3d::app {

// A rectangle of the atlas, in its pixels; empty when the art could not be read.
struct HudSprite {
  float x = 0.0F;
  float y = 0.0F;
  float w = 0.0F;
  float h = 0.0F;
  // Lettering: the baseline's distance below the sprite's top.
  float base = 0.0F;
};

// Lettering's colour: white or the game's green for a full count, both with a dark outline, or
// dark for a key cap.
enum class HudInk : uint8_t { Light, Full, Dark };

class HudAtlas {
public:
  // `assets` is a port-assets checkout or copy: sets/<set>/<name>.svg and fonts/.
  explicit HudAtlas(std::filesystem::path assets);
  ~HudAtlas();
  HudAtlas(const HudAtlas &) = delete;
  HudAtlas &operator=(const HudAtlas &) = delete;
  HudAtlas(HudAtlas &&) = delete;
  HudAtlas &operator=(HudAtlas &&) = delete;

  // Each draws its art once per size and returns it again after that.
  // `tint` (0xRRGGBB) multiplies the art's colours: white art takes it, dark outlines stay.
  [[nodiscard]] HudSprite svg(const std::string &set, const std::string &name, int width,
                              int height, uint32_t tint = kNoTint);
  static constexpr uint32_t kNoTint = 0xFFFFFF;
  // The first `step` of `steps` parts of a ring's rim, clockwise from the top: a hold filling up.
  [[nodiscard]] HudSprite arc(int size, int step, int steps);
  // A dark rounded plate with a gold rim, for lettering to lie on; `lit` as the one chosen.
  [[nodiscard]] HudSprite plate(int width, int height, bool lit = false);
  // A light line for notes to stand on.
  [[nodiscard]] HudSprite bar(int width, int height);
  // Lettering in port-assets' key typeface with capitals `height` pixels tall, cut to its ink.
  [[nodiscard]] HudSprite text(const std::string &text, int height, HudInk ink);
  // The outline's width around lettering of that height that has one.
  [[nodiscard]] static int outline(int height);
  // A raster image (an item icon), <folder>/<name>.png, scaled to the size; `width` 0 keeps its
  // shape at `height`. Names are of one folder.
  [[nodiscard]] HudSprite image(const std::filesystem::path &folder, const std::string &name,
                                int width, int height);
  // At startup: throw, naming the file, unless that art can be read.
  void requireSvg(const std::string &set, const std::string &name) const;
  static void requireImage(const std::filesystem::path &file);

  // Drops every sprite: the window changed size.
  void clear();
  // The atlas as the core takes it; a new object whenever a sprite was added.
  [[nodiscard]] std::shared_ptr<const Settings::OverlayImage> image();

private:
  // What a sprite shows: `set` is the SVGs' set or the kind of the others, `tint` the colour or
  // what else tells two of a name and size apart. Looked up each frame, so by views, no text made.
  struct Look {
    std::string_view set;
    std::string_view name;
    int width = 0;
    int height = 0;
    uint32_t tint = kNoTint;
  };
  struct Key {
    std::string set;
    std::string name;
    int width = 0;
    int height = 0;
    uint32_t tint = kNoTint;
  };
  struct Before {
    using is_transparent = void;
    template <class A, class B> bool operator()(const A &a, const B &b) const {
      const auto order = [](const auto &key) {
        return std::tuple(key.width, key.height, key.tint, std::string_view(key.name),
                          std::string_view(key.set));
      };
      return order(a) < order(b);
    }
  };
  [[nodiscard]] const HudSprite *drawn(const Look &look) const;
  [[nodiscard]] HudSprite place(const Look &look, SDL_Surface *surface, float base = 0.0F);
  [[nodiscard]] SDL_Surface *lettering(const std::string &text, int height, HudInk ink,
                                       float &base);

  std::filesystem::path assets_;
  TTF_Font *font_ = nullptr;
  // A capital's height against the font's size.
  float capShare_ = 0.0F;
  std::map<Key, HudSprite, Before> sprites_;
  std::vector<uint8_t> pixels_;
  uint32_t height_ = 0;
  // The shelf being filled: its top, its height and how far along it is.
  uint32_t shelfTop_ = 0;
  uint32_t shelfHeight_ = 0;
  uint32_t shelfX_ = 0;
  uint64_t generation_ = 0;
  std::shared_ptr<const Settings::OverlayImage> image_;
};

} // namespace z3d::app
