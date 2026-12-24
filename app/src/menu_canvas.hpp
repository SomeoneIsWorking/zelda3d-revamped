// What the picker and its screens draw with between games: an SDL renderer on the game window,
// the outline font and the hints that say what the host's inputs do there. The core's Vulkan
// renderer takes the window after it is gone.
#pragma once

#include "pad_input.hpp"
#include "window_presence.hpp"

#include <SDL3/SDL_rect.h>
#include <lucent/count_histogram.h>
#include <lucent/thread_work_counter.h>

#include <compare>
#include <cstdint>
#include <filesystem>
#include <map>
#include <span>
#include <string>
#include <string_view>
#include <tuple>
#include <utility>
#include <vector>

struct SDL_Renderer;
struct SDL_Texture;
struct TTF_Font;
struct TTF_Text;
struct TTF_TextEngine;

namespace z3d::app {

class GameWindow;
struct TapTarget;
struct AppConfig;

struct Rgb {
  uint8_t r;
  uint8_t g;
  uint8_t b;
  auto operator<=>(const Rgb &) const = default;
};
inline constexpr Rgb kMenuBackground{18, 20, 26};
inline constexpr Rgb kMenuTile{34, 38, 48};
inline constexpr Rgb kMenuSelected{224, 186, 72};
inline constexpr Rgb kMenuText{236, 238, 242};
inline constexpr Rgb kMenuDim{150, 156, 170};

// A box with round corners: its radius, fill, and an edge drawn inside it.
struct BoxStyle {
  float radius = 0.0F;
  Rgb fill{};
  Rgb edge{};
  float border = 0.0F;
  auto operator<=>(const BoxStyle &) const = default;
};

// What some of the host's inputs do on a screen: each input, then the words.
struct Hint {
  std::vector<Prompt> by;
  std::string words;
};

class MenuCanvas {
public:
  // Writes in the config's font and draws the hints' pad glyphs and key caps from its assets.
  MenuCanvas(GameWindow &window, const AppConfig &config);
  ~MenuCanvas();
  MenuCanvas(const MenuCanvas &) = delete;
  MenuCanvas &operator=(const MenuCanvas &) = delete;
  MenuCanvas(MenuCanvas &&) = delete;
  MenuCanvas &operator=(MenuCanvas &&) = delete;

  [[nodiscard]] SDL_Renderer *renderer() const {
    return renderer_;
  }
  [[nodiscard]] TTF_TextEngine *engine() const {
    return engine_;
  }
  [[nodiscard]] TTF_Font *font() const {
    return font_;
  }

  // The output's size in pixels, each at least 1.
  [[nodiscard]] SDL_FPoint size() const;
  void clear() const;
  void fill(Rgb color, const SDL_FRect &rect) const;
  // Smooth at the size it is drawn; `rect` goes to whole pixels.
  void box(const SDL_FRect &rect, const BoxStyle &style) const;
  // Text at the font's size now; the caller destroys it.
  [[nodiscard]] TTF_Text *text(const std::string &line, Rgb color) const;
  // Text drawn with its top left at (x, y).
  void draw(TTF_Text *text, float x, float y) const;
  // The menu font at `size` pixels: a copy of it per size, so that drawing at several sizes in a
  // frame never flushes a font's glyphs. `face` is a font file beside the menu font instead of it.
  [[nodiscard]] TTF_Font *font(float size, const std::string &face = {}) const;
  // `line` laid out in `font` (one of font(size)'s) and `color`, made once and kept while each
  // frame draws it; the canvas owns it.
  [[nodiscard]] TTF_Text *label(TTF_Font *font, const std::string &line, Rgb color) const;
  // Shows the frame, then drops the labels and fonts it did not use.
  void present() const;

  // What the canvas has done since it was made, in counts the host does not move: texts laid
  // out, font glyph caches found flushed when one was laid out, and draws.
  struct Work {
    uint64_t layouts = 0;
    uint64_t flushes = 0;
    uint64_t draws = 0;
  };
  [[nodiscard]] const Work &work() const {
    return work_;
  }

  // A hint's art against its words' size.
  static constexpr float kHintArtShare = 1.35F;
  // One line of hints as `device` shows them: pad glyphs, or the caps of the keys, or on touch
  // the words alone, each a button (what only moves the cursor is left out). A click or a tap on a
  // hint presses its first input. Its words are
  // `size` tall, or smaller when the line is wider than `width`; `at` is its top left corner,
  // or the middle of its top edge when `centred`. The font keeps its size.
  void hints(std::span<const Hint> line, HostDevice device, SDL_FPoint at, float size, float width,
             bool centred) const;
  // The same line on a light ground: its right end at `right`, its words in `ink` and the font
  // `face`.
  void hintsFromRight(std::span<const Hint> line, HostDevice device, SDL_FPoint right, float size,
                      Rgb ink, const std::string &face) const;
  // One input's art `tall` pixels high at `at`; gives its width.
  float prompt(const Prompt &by, HostDevice device, SDL_FPoint at, float tall, bool draw) const;
  // A picture file as tall as `box`, about its middle, at `share` of its strength; nothing when it
  // cannot be read.
  void picture(const std::filesystem::path &file, const SDL_FRect &box, float share) const;

private:
  // Everything made of textures, which each frame makes again as it needs it.
  void dropTextures();
  // Draws only when `draw`, and gives the width it takes.
  struct Words {
    Rgb ink = kMenuDim;
    std::string face;
    // A tile of the ink under the D-pad's glyphs, whose pressed arm is white, for a light ground.
    bool tiled = false;
  };
  float hintLine(std::span<const Hint> line, HostDevice device, SDL_FPoint at, float size,
                 bool draw, const Words &words) const;
  float touchHint(const Hint &hint, SDL_FPoint at, float size, bool draw, const Words &words) const;
  // A set's art `height` pixels tall, made once per height.
  [[nodiscard]] SDL_Texture *art(std::string_view set, std::string_view name, int width,
                                 int height) const;

  struct Art {
    SDL_Texture *texture = nullptr;
    int height = 0;
  };
  struct Sized {
    TTF_Font *font;
    uint32_t generation;
    bool used;
  };
  struct Label {
    TTF_Text *text;
    bool used;
  };
  using LabelKey = std::tuple<TTF_Font *, std::string, uint32_t>;

#ifdef __APPLE__
  // The Vulkan instance and surface the renderer is given (VkInstance and VkSurfaceKHR), made by
  // the canvas so that MoltenVK, a portability driver, is enumerated and the window's one
  // CAMetalLayer is drawn to.
  void *vkInstance_ = nullptr;
  uint64_t vkSurface_ = 0;
#endif
  GameWindow &window_;
  SDL_Renderer *renderer_ = nullptr;
  TTF_TextEngine *engine_ = nullptr;
  TTF_Font *font_ = nullptr;
  std::filesystem::path assets_;
  std::filesystem::path fontFolder_;
  mutable std::map<BoxStyle, SDL_Texture *> boxes_;
  mutable std::map<std::string, Art> art_;
  // By file; the texture null for one that cannot be read.
  mutable std::map<std::filesystem::path, Art> pictures_;
  mutable std::map<std::pair<std::string, float>, Sized> fonts_;
  mutable std::map<LabelKey, Label> labels_;
  // The frame's hints, for the window once it is shown.
  mutable std::vector<TapTarget> targets_;
  mutable Work work_;
  mutable uint32_t generation_ = 0;
  WindowPresence::Watch presence_;
};

// A screen's cost per frame on its canvas, logged as `[perf] <name> ...` lines when it ends: the
// thread's instructions retired, the canvas's layouts, flushes and draws.
class MenuMeter {
public:
  MenuMeter(const MenuCanvas &canvas, std::string name);
  ~MenuMeter();
  MenuMeter(const MenuMeter &) = delete;
  MenuMeter &operator=(const MenuMeter &) = delete;
  MenuMeter(MenuMeter &&) = delete;
  MenuMeter &operator=(MenuMeter &&) = delete;

  // A frame was presented.
  void frame();

private:
  const MenuCanvas &canvas_;
  std::string name_;
  lucent::perf::ThreadWorkCounter counter_;
  uint64_t work_ = 0;
  MenuCanvas::Work canvasWork_;
  lucent::perf::CountHistogram instructions_;
  lucent::perf::CountHistogram layouts_;
  lucent::perf::CountHistogram flushes_;
  lucent::perf::CountHistogram draws_;
};

[[nodiscard]] SDL_FPoint textSize(TTF_Text *text);

} // namespace z3d::app
