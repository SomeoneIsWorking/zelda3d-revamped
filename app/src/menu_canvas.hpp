// What the picker and its screens draw with between games: an SDL renderer on the game window,
// the outline font and the hints that say what the host's inputs do there. The core's Vulkan
// renderer takes the window after it is gone.
#pragma once

#include "frame.hpp"
#include "pad_input.hpp"

#include <SDL3/SDL_rect.h>
#include <lucent/count_histogram.h>
#include <lucent/thread_work_counter.h>

#include <cstdint>
#include <filesystem>
#include <map>
#include <span>
#include <string>
#include <string_view>
#include <tuple>
#include <vector>

struct SDL_Renderer;
struct SDL_Texture;
struct TTF_Font;
struct TTF_Text;
struct TTF_TextEngine;

namespace z3d::app {

class GameWindow;

struct Rgb {
  uint8_t r;
  uint8_t g;
  uint8_t b;
};
inline constexpr Rgb kMenuBackground{18, 20, 26};
inline constexpr Rgb kMenuTile{34, 38, 48};
inline constexpr Rgb kMenuSelected{224, 186, 72};
inline constexpr Rgb kMenuText{236, 238, 242};
inline constexpr Rgb kMenuDim{150, 156, 170};

// What some of the host's inputs do on a screen: each input, then the words.
struct Hint {
  std::vector<Prompt> by;
  std::string words;
};

class MenuCanvas {
public:
  // `assets` is a port-assets copy, whose pad glyphs and key caps the hints draw.
  MenuCanvas(GameWindow &window, const std::filesystem::path &font, std::filesystem::path assets);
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
  // The frame into `texture`, made again when its size changed; `grey` shows it grey at
  // kGreyLight, as a game that is held.
  void upload(SDL_Texture *&texture, const Frame &frame, bool grey) const;
  static constexpr float kGreyLight = 0.5F;
  // Text at the font's size now; the caller destroys it.
  [[nodiscard]] TTF_Text *text(const std::string &line, Rgb color) const;
  // Text drawn with its top left at (x, y).
  void draw(TTF_Text *text, float x, float y) const;
  // The menu font at `size` pixels: a copy of it per size, so that drawing at several sizes in a
  // frame never flushes a font's glyphs.
  [[nodiscard]] TTF_Font *font(float size) const;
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
  // One line of hints as `device` shows them: pad glyphs, or the caps of the keys. Its words are
  // `size` tall, or smaller when the line is wider than `width`; `at` is its top left corner,
  // or the middle of its top edge when `centred`. The font keeps its size.
  void hints(std::span<const Hint> line, HostDevice device, SDL_FPoint at, float size, float width,
             bool centred) const;

private:
  // Both draw only when `draw`, and give the width they take.
  float hintLine(std::span<const Hint> line, HostDevice device, SDL_FPoint at, float size, bool draw) const;
  float prompt(const Prompt &by, HostDevice device, SDL_FPoint at, float tall, bool draw) const;
  // A set's art `height` pixels tall, made once per height.
  [[nodiscard]] SDL_Texture *art(std::string_view set, std::string_view name, int width, int height) const;

  struct Art {
    SDL_Texture *texture;
    int height;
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
  SDL_Renderer *renderer_ = nullptr;
  TTF_TextEngine *engine_ = nullptr;
  TTF_Font *font_ = nullptr;
  std::filesystem::path assets_;
  mutable std::map<std::string, Art> art_;
  mutable std::map<float, Sized> fonts_;
  mutable std::map<LabelKey, Label> labels_;
  mutable Work work_;
  mutable uint32_t generation_ = 0;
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
