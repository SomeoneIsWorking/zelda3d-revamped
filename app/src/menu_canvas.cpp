#include "menu_canvas.hpp"

#include "app_config.hpp"
#include "game_window.hpp"
#include "prompt_art.hpp"

#include <lucent/log.h>
#include <lucent/text.h>

#include <SDL3/SDL.h>
#include <SDL3_ttf/SDL_ttf.h>

#ifdef __APPLE__
#define VK_USE_PLATFORM_METAL_EXT
#include <SDL3/SDL_vulkan.h>
#include <dlfcn.h>
#include <vulkan/vulkan.h>
#endif

#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <utility>

namespace z3d::app {
namespace {

std::runtime_error sdlError(const char *what) {
  return std::runtime_error(std::string(what) + ": " + SDL_GetError());
}

#ifdef __APPLE__
// SDL's Vulkan renderer makes an instance that leaves portability drivers out, and MoltenVK is
// one; its own surface would also be a second Metal view over the window's layer, which the core
// draws to after the canvas is gone. The canvas makes both and hands them over.
template <typename F> F vkFunction(VkInstance instance, const char *name) {
  const auto get =
      reinterpret_cast<PFN_vkGetInstanceProcAddr>(SDL_Vulkan_GetVkGetInstanceProcAddr());
  // NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast)
  const auto found = reinterpret_cast<F>(get(instance, name));
  if (found == nullptr) {
    throw std::runtime_error(std::string("no Vulkan function ") + name);
  }
  return found;
}

// Keeps the Vulkan library loaded for the life of the process. SDL takes the one the core has
// loaded without a hold on it, and the core lets go of it when it remakes its renderer, as a
// loaded state has it do while the menu is open.
void holdVulkanLibrary() {
  static void *held = nullptr;
  if (held != nullptr) {
    return;
  }
  Dl_info info{};
  // NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast)
  const auto *entry = reinterpret_cast<const void *>(SDL_Vulkan_GetVkGetInstanceProcAddr());
  if (dladdr(entry, &info) != 0) {
    held = dlopen(info.dli_fname, RTLD_NOW | RTLD_LOCAL);
  }
  if (held == nullptr) {
    const char *error = dlerror();
    lucent::warn("menu", "the Vulkan library is not held: {}", error != nullptr ? error : "");
  }
}

VkInstance portableInstance() {
  if (!SDL_Vulkan_LoadLibrary(nullptr)) {
    throw sdlError("SDL_Vulkan_LoadLibrary");
  }
  holdVulkanLibrary();
  Uint32 count = 0;
  const char *const *sdlNames = SDL_Vulkan_GetInstanceExtensions(&count);
  std::vector<const char *> names(sdlNames, sdlNames + count);
  for (const char *wanted : {VK_KHR_PORTABILITY_ENUMERATION_EXTENSION_NAME,
                             VK_KHR_GET_PHYSICAL_DEVICE_PROPERTIES_2_EXTENSION_NAME}) {
    if (std::ranges::none_of(names, [&](const char *name) {
          return std::string_view(name) == wanted;
        })) {
      names.push_back(wanted);
    }
  }
  VkApplicationInfo app{.sType = VK_STRUCTURE_TYPE_APPLICATION_INFO,
                        .apiVersion = VK_API_VERSION_1_1};
  const VkInstanceCreateInfo info{.sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO,
                                  .flags = VK_INSTANCE_CREATE_ENUMERATE_PORTABILITY_BIT_KHR,
                                  .pApplicationInfo = &app,
                                  .enabledExtensionCount = static_cast<uint32_t>(names.size()),
                                  .ppEnabledExtensionNames = names.data()};
  VkInstance instance = VK_NULL_HANDLE;
  const VkResult made = vkFunction<PFN_vkCreateInstance>(VK_NULL_HANDLE, "vkCreateInstance")(
      &info, nullptr, &instance);
  if (made != VK_SUCCESS) {
    throw std::runtime_error("vkCreateInstance: " + std::to_string(made));
  }
  return instance;
}

VkSurfaceKHR layerSurface(VkInstance instance, const void *layer) {
  const VkMetalSurfaceCreateInfoEXT info{.sType = VK_STRUCTURE_TYPE_METAL_SURFACE_CREATE_INFO_EXT,
                                         .pLayer = static_cast<const CAMetalLayer *>(layer)};
  VkSurfaceKHR surface = VK_NULL_HANDLE;
  const VkResult made = vkFunction<PFN_vkCreateMetalSurfaceEXT>(
      instance, "vkCreateMetalSurfaceEXT")(instance, &info, nullptr, &surface);
  if (made != VK_SUCCESS) {
    throw std::runtime_error("vkCreateMetalSurfaceEXT: " + std::to_string(made));
  }
  return surface;
}
#endif

// Shares of a hint's art: the gap after it, the space between two hints, a cap's lettering and
// the room beside a word on a cap.
constexpr float kHintGap = 0.35F;
constexpr float kHintSpace = 1.1F;
constexpr float kCapLabelShare = 0.5F;
constexpr float kCapWordRoom = 0.7F;
constexpr Rgb kCapInk{24, 24, 30};
constexpr float kTileRadius = 0.2F;
// A hint's button on touch: its height and the room beside its words against a hint's art, the
// words on a light ground's button, and the least a finger is given to hit, in points.
constexpr float kTouchHintTall = 1.3F;
constexpr float kTouchHintRoom = 0.6F;
constexpr float kTouchHintSpace = 0.6F;
constexpr Rgb kTouchHintPaper{236, 224, 196};
constexpr float kTouchLeast = 40.0F;

} // namespace

MenuCanvas::MenuCanvas(GameWindow &window, const AppConfig &config)
    : window_(window), assets_(config.assets), fontFolder_(config.font.parent_path()),
      presence_(window.presence().watch([this](SurfaceChange change) {
        if (change == SurfaceChange::RendererRemade) {
          dropTextures();
          engine_ = TTF_CreateRendererTextEngine(renderer_);
        }
      })) {
  window.awaitSurface();
#ifdef __APPLE__
  auto *const instance = portableInstance();
  vkInstance_ = instance;
  const VkSurfaceKHR surface = layerSurface(instance, window.GetWindowInfo().render_surface);
  vkSurface_ = reinterpret_cast<uint64_t>(surface);
  const SDL_PropertiesID props = SDL_CreateProperties();
  SDL_SetPointerProperty(props, SDL_PROP_RENDERER_CREATE_WINDOW_POINTER, window.sdlWindow());
  SDL_SetStringProperty(props, SDL_PROP_RENDERER_CREATE_NAME_STRING, "vulkan");
  SDL_SetPointerProperty(props, SDL_PROP_RENDERER_CREATE_VULKAN_INSTANCE_POINTER, instance);
  SDL_SetNumberProperty(props, SDL_PROP_RENDERER_CREATE_VULKAN_SURFACE_NUMBER,
                        static_cast<Sint64>(vkSurface_));
  renderer_ = SDL_CreateRendererWithProperties(props);
  SDL_DestroyProperties(props);
#else
  renderer_ = SDL_CreateRenderer(window.sdlWindow(), "vulkan");
#endif
  if (renderer_ == nullptr) {
    throw sdlError("SDL_CreateRenderer");
  }
  SDL_SetRenderVSync(renderer_, 1);
  if (!TTF_Init()) {
    throw sdlError("TTF_Init");
  }
  engine_ = TTF_CreateRendererTextEngine(renderer_);
  font_ = TTF_OpenFont(lucent::text::utf8(config.font).c_str(), 1.0F);
  if (engine_ == nullptr || font_ == nullptr) {
    throw sdlError("TTF_OpenFont");
  }
}

void MenuCanvas::dropTextures() {
  for (const auto &[name, made] : art_) {
    SDL_DestroyTexture(made.texture);
  }
  for (const auto &[file, made] : pictures_) {
    SDL_DestroyTexture(made.texture);
  }
  for (const auto &[style, texture] : boxes_) {
    SDL_DestroyTexture(texture);
  }
  for (const auto &[key, made] : labels_) {
    TTF_DestroyText(made.text);
  }
  art_.clear();
  pictures_.clear();
  boxes_.clear();
  labels_.clear();
  if (engine_ != nullptr) {
    TTF_DestroyRendererTextEngine(engine_);
    engine_ = nullptr;
  }
}

MenuCanvas::~MenuCanvas() {
  dropTextures();
  for (const auto &[size, made] : fonts_) {
    TTF_CloseFont(made.font);
  }
  TTF_CloseFont(font_);
  TTF_Quit();
  SDL_DestroyRenderer(renderer_);
#ifdef __APPLE__
  // The renderer does not own what it was given; the core makes its own after this.
  auto *const instance = static_cast<VkInstance>(vkInstance_);
  if (vkSurface_ != 0) {
    vkFunction<PFN_vkDestroySurfaceKHR>(instance, "vkDestroySurfaceKHR")(
        instance, reinterpret_cast<VkSurfaceKHR>(vkSurface_), nullptr);
  }
  if (instance != VK_NULL_HANDLE) {
    vkFunction<PFN_vkDestroyInstance>(instance, "vkDestroyInstance")(instance, nullptr);
  }
#endif
}

SDL_FPoint MenuCanvas::size() const {
  int w = 0;
  int h = 0;
  SDL_GetCurrentRenderOutputSize(renderer_, &w, &h);
  return {static_cast<float>(std::max(w, 1)), static_cast<float>(std::max(h, 1))};
}

void MenuCanvas::clear() const {
  // The setup screen (folder_setup.hpp) draws through a clip of its own.
  SDL_SetRenderClipRect(renderer_, nullptr);
  SDL_SetRenderDrawColor(renderer_, kMenuBackground.r, kMenuBackground.g, kMenuBackground.b,
                         SDL_ALPHA_OPAQUE);
  SDL_RenderClear(renderer_);
}

void MenuCanvas::fill(Rgb color, const SDL_FRect &rect) const {
  SDL_SetRenderDrawColor(renderer_, color.r, color.g, color.b, SDL_ALPHA_OPAQUE);
  SDL_RenderFillRect(renderer_, &rect);
}

TTF_Text *MenuCanvas::text(const std::string &line, Rgb color) const {
  TTF_Text *made = TTF_CreateText(engine_, font_, line.c_str(), line.size());
  if (made == nullptr) {
    throw sdlError("TTF_CreateText");
  }
  TTF_SetTextColor(made, color.r, color.g, color.b, SDL_ALPHA_OPAQUE);
  ++work_.layouts;
  const uint32_t generation = TTF_GetFontGeneration(font_);
  work_.flushes += generation != generation_ ? 1 : 0;
  generation_ = generation;
  return made;
}

void MenuCanvas::draw(TTF_Text *text, float x, float y) const {
  TTF_DrawRendererText(text, x, y);
  ++work_.draws;
}

void MenuCanvas::box(const SDL_FRect &rect, const BoxStyle &style) const {
  // The corners and one pixel of each edge; the rest is stretched.
  const int corner = static_cast<int>(std::ceil(std::max(style.radius, style.border))) + 1;
  SDL_Texture *&texture = boxes_[style];
  if (texture == nullptr) {
    const int side = 2 * corner + 1;
    std::vector<uint32_t> pixels(static_cast<size_t>(side) * side);
    // How much of a pixel is inside a rounded box `inset` within the piece.
    const auto covered = [&](const SDL_Point &pixel, float inset) {
      const float half = static_cast<float>(side) / 2.0F - inset;
      const float radius = std::max(style.radius - inset, 0.0F);
      const auto past = [&](int at) {
        return std::abs(static_cast<float>(at) + 0.5F - static_cast<float>(side) / 2.0F) - half +
               radius;
      };
      const float outside =
          std::hypot(std::max(past(pixel.x), 0.0F), std::max(past(pixel.y), 0.0F)) +
          std::min(std::max(past(pixel.x), past(pixel.y)), 0.0F) - radius;
      return std::clamp(0.5F - outside, 0.0F, 1.0F);
    };
    for (int y = 0; y < side; ++y) {
      for (int x = 0; x < side; ++x) {
        const float inner = style.border > 0.0F ? covered({x, y}, style.border) : 1.0F;
        const auto mixed = [inner](uint8_t edge, uint8_t fill) {
          return static_cast<uint32_t>(
              std::lround(std::lerp(static_cast<float>(edge), static_cast<float>(fill), inner)));
        };
        pixels[static_cast<size_t>(y) * side + x] =
            static_cast<uint32_t>(std::lround(covered({x, y}, 0.0F) * 255.0F)) << 24U |
            mixed(style.edge.r, style.fill.r) << 16U | mixed(style.edge.g, style.fill.g) << 8U |
            mixed(style.edge.b, style.fill.b);
      }
    }
    texture = SDL_CreateTexture(renderer_, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STATIC, side,
                                side);
    if (texture == nullptr) {
      throw sdlError("SDL_CreateTexture");
    }
    SDL_UpdateTexture(texture, nullptr, pixels.data(), side * 4);
    SDL_SetTextureBlendMode(texture, SDL_BLENDMODE_BLEND);
    SDL_SetTextureScaleMode(texture, SDL_SCALEMODE_NEAREST);
  }
  const float left = std::round(rect.x);
  const float top = std::round(rect.y);
  const SDL_FRect whole{left, top, std::round(rect.x + rect.w) - left,
                        std::round(rect.y + rect.h) - top};
  const auto cut = static_cast<float>(corner);
  SDL_RenderTexture9Grid(renderer_, texture, nullptr, cut, cut, cut, cut, 1.0F, &whole);
  ++work_.draws;
}

TTF_Font *MenuCanvas::font(float size, const std::string &face) const {
  const std::pair key{face, size};
  if (const auto found = fonts_.find(key); found != fonts_.end()) {
    found->second.used = true;
    return found->second.font;
  }
  TTF_Font *made = face.empty()
                       ? TTF_CopyFont(font_)
                       : TTF_OpenFont(lucent::text::utf8(fontFolder_ / face).c_str(), size);
  if (made == nullptr || !TTF_SetFontSize(made, size)) {
    TTF_CloseFont(made);
    throw sdlError("menu font");
  }
  fonts_[key] = {made, TTF_GetFontGeneration(made), true};
  return made;
}

TTF_Text *MenuCanvas::label(TTF_Font *font, const std::string &line, Rgb color) const {
  const LabelKey key{font, line,
                     static_cast<uint32_t>(color.r) << 16U | static_cast<uint32_t>(color.g) << 8U |
                         color.b};
  if (const auto found = labels_.find(key); found != labels_.end()) {
    found->second.used = true;
    return found->second.text;
  }
  TTF_Text *made = TTF_CreateText(engine_, font, line.c_str(), line.size());
  if (made == nullptr) {
    throw sdlError("TTF_CreateText");
  }
  TTF_SetTextColor(made, color.r, color.g, color.b, SDL_ALPHA_OPAQUE);
  ++work_.layouts;
  for (auto &[size, sized] : fonts_) {
    if (sized.font == font) {
      const uint32_t generation = TTF_GetFontGeneration(font);
      work_.flushes += generation != sized.generation ? 1 : 0;
      sized.generation = generation;
    }
  }
  labels_[key] = {made, true};
  return made;
}

void MenuCanvas::present() const {
  window_.setTapTargets(std::exchange(targets_, {}));
  SDL_RenderPresent(renderer_);
  std::erase_if(labels_, [](auto &entry) {
    auto &[key, made] = entry;
    if (!made.used) {
      TTF_DestroyText(made.text);
      return true;
    }
    made.used = false;
    return false;
  });
  std::erase_if(fonts_, [](auto &entry) {
    auto &[size, made] = entry;
    if (!made.used) {
      TTF_CloseFont(made.font);
      return true;
    }
    made.used = false;
    return false;
  });
}

SDL_Texture *MenuCanvas::art(std::string_view set, std::string_view name, int width,
                             int height) const {
  const std::string key = std::string(set) + "/" + std::string(name);
  if (const auto found = art_.find(key); found != art_.end()) {
    if (found->second.height == height) {
      return found->second.texture;
    }
    SDL_DestroyTexture(found->second.texture);
    art_.erase(found);
  }
  SDL_Surface *surface = loadSetArt(assets_, set, name, width, height);
  SDL_Texture *texture =
      surface != nullptr ? SDL_CreateTextureFromSurface(renderer_, surface) : nullptr;
  SDL_DestroySurface(surface);
  if (texture == nullptr) {
    throw std::runtime_error("menu art is missing or unreadable: " +
                             setArtFile(assets_, set, name).string() + " (" + SDL_GetError() + ")");
  }
  art_[key] = {texture, height};
  return texture;
}

void MenuCanvas::picture(const std::filesystem::path &file, const SDL_FRect &box,
                         float share) const {
  const int height = std::max(static_cast<int>(std::lround(box.h)), 1);
  auto &[texture, made] = pictures_[file];
  if (made != height) {
    SDL_DestroyTexture(texture);
    SDL_Surface *surface = loadPicture(file, 0, height);
    texture = surface != nullptr ? SDL_CreateTextureFromSurface(renderer_, surface) : nullptr;
    made = height;
    SDL_DestroySurface(surface);
  }
  if (texture == nullptr) {
    return;
  }
  const auto wide = static_cast<float>(texture->w);
  const auto high = static_cast<float>(texture->h);
  const SDL_FRect at{std::round(box.x + (box.w - wide) / 2.0F),
                     std::round(box.y + (box.h - high) / 2.0F), wide, high};
  SDL_SetTextureAlphaModFloat(texture, share);
  SDL_RenderTexture(renderer_, texture, nullptr, &at);
  ++work_.draws;
}

float MenuCanvas::prompt(const Prompt &by, const InUse &use, SDL_FPoint at, float tall,
                         bool draw) const {
  const int side = static_cast<int>(tall);
  if (use.device == HostDevice::Touch) {
    return 0.0F;
  }
  if (use.device == HostDevice::Pad) {
    const std::string_view glyph = by.pad ? glyphOf(*by.pad) : std::string_view();
    if (glyph.empty()) {
      return 0.0F;
    }
    if (draw) {
      const SDL_FRect box{at.x, at.y, tall, tall};
      SDL_RenderTexture(renderer_, art(padSet(use.art), glyph, side, side), nullptr, &box);
      ++work_.draws;
    }
    return tall;
  }
  if (!by.key) {
    return 0.0F;
  }
  const std::string name = SDL_GetScancodeName(*by.key);
  TTF_Text *lettered = label(font(tall * kCapLabelShare), name, kCapInk);
  const SDL_FPoint lettering = textSize(lettered);
  const bool word = name.size() > 1;
  const float wide =
      word ? std::max(std::round(tall * kWideCapAspect), lettering.x + tall * kCapWordRoom) : tall;
  if (draw) {
    const SDL_FRect box{at.x, at.y, wide, tall};
    if (word) {
      // The cap's ends as they are drawn, its middle as long as the word.
      const float end = tall / 2.0F;
      SDL_RenderTexture9Grid(
          renderer_,
          art(kKeySet, kWideCap, static_cast<int>(std::round(tall * kWideCapAspect)), side),
          nullptr, end, end, 0.0F, 0.0F, 0.0F, &box);
    } else {
      SDL_RenderTexture(renderer_, art(kKeySet, kKeyCap, side, side), nullptr, &box);
    }
    ++work_.draws;
    this->draw(lettered, at.x + std::round((wide - lettering.x) / 2.0F),
               at.y + std::round((tall - lettering.y) / 2.0F));
  }
  return wide;
}

float MenuCanvas::hintLine(std::span<const Hint> hints, const InUse &use, SDL_FPoint at, float size,
                           bool draw, const Words &words) const {
  const float tall = std::round(size * kHintArtShare);
  float x = at.x;
  for (const Hint &hint : hints) {
    if (use.device == HostDevice::Touch) {
      // What takes several inputs moves the cursor, which a tap does by itself.
      if (hint.by.size() == 1) {
        x += x > at.x ? tall * kTouchHintSpace : 0.0F;
        x += touchHint(hint, {x, at.y}, size, draw, words);
      }
      continue;
    }
    if (&hint != &hints.front()) {
      x += tall * kHintSpace;
    }
    const float start = x;
    for (const Prompt &by : hint.by) {
      if (draw && words.tiled && use.device == HostDevice::Pad && by.pad &&
          glyphOf(*by.pad).starts_with("dpad")) {
        box({x, at.y, tall, tall}, {std::round(tall * kTileRadius), words.ink, words.ink, 0.0F});
      }
      const float took = prompt(by, use, {x, at.y}, tall, draw);
      x += took > 0.0F ? took + tall * kHintGap : 0.0F;
    }
    TTF_Text *line = label(font(size, words.face), hint.words, words.ink);
    const SDL_FPoint lettering = textSize(line);
    if (draw) {
      this->draw(line, x, at.y + std::round((tall - lettering.y) / 2.0F));
      if (!hint.by.empty()) {
        targets_.push_back({{start, at.y, x + lettering.x - start, tall}, hint.by.front()});
      }
    }
    x += lettering.x;
  }
  return x - at.x;
}

float MenuCanvas::touchHint(const Hint &hint, SDL_FPoint at, float size, bool draw,
                            const Words &words) const {
  const float tall = std::round(size * kHintArtShare);
  TTF_Text *line =
      label(font(size, words.face), hint.words, words.tiled ? kTouchHintPaper : kMenuText);
  const SDL_FPoint lettering = textSize(line);
  const float wide = lettering.x + 2.0F * std::round(tall * kTouchHintRoom);
  if (draw) {
    const float high = std::round(tall * kTouchHintTall);
    const SDL_FRect button{at.x, at.y + std::round((tall - high) / 2.0F), wide, high};
    const Rgb ground = words.tiled ? words.ink : kMenuTile;
    box(button, {std::round(high / 3.0F), ground, words.tiled ? words.ink : kMenuDim,
                 words.tiled ? 0.0F : std::max(1.0F, std::round(high / 20.0F))});
    this->draw(line, at.x + (wide - lettering.x) / 2.0F,
               at.y + std::round((tall - lettering.y) / 2.0F));
    const float more = std::max(0.0F, (kTouchLeast * window_.point() - high) / 2.0F);
    targets_.push_back(
        {{button.x, button.y - more, button.w, button.h + 2.0F * more}, hint.by.front()});
  }
  return wide;
}

void MenuCanvas::hints(std::span<const Hint> line, const InUse &use, SDL_FPoint at, float size,
                       float width, bool centred) const {
  float wide = hintLine(line, use, at, size, false, {});
  if (wide > width) {
    size *= width / wide;
    wide = hintLine(line, use, at, size, false, {});
  }
  (void)hintLine(line, use, {centred ? at.x - wide / 2.0F : at.x, at.y}, size, true, {});
}

void MenuCanvas::hintsFromRight(std::span<const Hint> line, const InUse &use, SDL_FPoint right,
                                float size, Rgb ink, const std::string &face) const {
  const Words words{ink, face, true};
  const float wide = hintLine(line, use, right, size, false, words);
  (void)hintLine(line, use, {right.x - wide, right.y}, size, true, words);
}

MenuMeter::MenuMeter(const MenuCanvas &canvas, std::string name)
    : canvas_(canvas), name_(std::move(name)), work_(counter_.read()), canvasWork_(canvas.work()) {
}

MenuMeter::~MenuMeter() {
  if (instructions_.count() == 0) {
    return;
  }
  const char *unit =
      counter_.unit() == lucent::perf::WorkUnit::instructions ? "instructions" : "cpu_ns";
  lucent::info("perf", "{} run-end: {} frames, {}", name_, instructions_.count(), unit);
  lucent::perf::log_line(name_ + " work", instructions_, unit, "frame");
  lucent::perf::log_line(name_ + " layouts", layouts_, "texts", "frame");
  lucent::perf::log_line(name_ + " flushes", flushes_, "flushes", "frame");
  lucent::perf::log_line(name_ + " draws", draws_, "draws", "frame");
}

void MenuMeter::frame() {
  const uint64_t work = counter_.read();
  instructions_.add(work - work_);
  work_ = work;
  const MenuCanvas::Work &now = canvas_.work();
  layouts_.add(now.layouts - canvasWork_.layouts);
  flushes_.add(now.flushes - canvasWork_.flushes);
  draws_.add(now.draws - canvasWork_.draws);
  canvasWork_ = now;
}

SDL_FPoint textSize(TTF_Text *text) {
  int w = 0;
  int h = 0;
  TTF_GetTextSize(text, &w, &h);
  return {static_cast<float>(w), static_cast<float>(h)};
}

} // namespace z3d::app
