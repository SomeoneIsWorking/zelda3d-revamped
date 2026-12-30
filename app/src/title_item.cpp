#include "title_item.hpp"

#include "formats/ctr.hpp"
#include "formats/gar.hpp"
#include "formats/lzs.hpp"
#include "formats/pica_texture.hpp"
#include "formats/zar.hpp"
#include "models/cmb.hpp"
#include "prompt_art.hpp"

#include <SDL3/SDL.h>

#include <algorithm>
#include <cmath>
#include <numbers>
#include <stdexcept>
#include <string>
#include <tuple>
#include <utility>

namespace z3d::app {
namespace {

using Vector = std::array<float, 3>;

// Where a game keeps its item, and the turn that has it face the player.
struct Source {
  std::string_view game;
  std::string_view archive;
  std::string_view model;
  float front;
  // Stored head down, facing along x.
  bool headDown;
  // Its light's colour.
  SDL_FColor light;
};
constexpr std::array<Source, 2> kSources{{
    {"oot3d",
     "actor/zelda_gi_ocarina.zar",
     "Model/zelda_gi_ocarina.cmb",
     0.0F,
     false,
     {0.30F, 0.45F, 1.0F, 1.0F}},
    {"mm3d",
     "actors/zelda2_dmask.gar.lzs",
     "stmask/model/majoramask.cmb",
     -std::numbers::pi_v<float> / 2.0F,
     true,
     {1.0F, 0.42F, 0.12F, 1.0F}},
}};

// The item leans this far toward the player, and the box so far that its top shows.
constexpr float kLean = 0.16F;
constexpr float kBoxLean = 0.42F;
// Still, the box shows two of its sides.
constexpr float kBoxFront = 0.55F;
constexpr int kBoxSide = 512;
// Light from the upper right in front, over a base that reaches everywhere.
constexpr Vector kLight{0.303F, 0.505F, 0.808F};
constexpr float kBase = 0.45F;
constexpr float kLit = 0.62F;
// The highlight: how bright, and how small.
constexpr float kShine = 0.4F;
constexpr float kShineSharpness = 22.0F;
constexpr float kGreyLight = 0.55F;
// Drawn at this many times its size and shown smaller, which smooths its outline.
constexpr int kOversize = 2;

// The light reaches this many times the item's radius, from a picture this many pixels a side.
constexpr float kGlowReach = 1.75F;
constexpr int kGlowSide = 256;

const Source &sourceOf(std::string_view game) {
  const auto *const source = std::ranges::find(kSources, game, &Source::game);
  if (source == kSources.end()) {
    throw std::runtime_error("no item stands for " + std::string(game));
  }
  return *source;
}

std::runtime_error sdlError(const char *what) {
  return std::runtime_error(std::string(what) + ": " + SDL_GetError());
}

float dot(const Vector &a, const Vector &b) {
  return a[0] * b[0] + a[1] * b[1] + a[2] * b[2];
}

// White, fading out from the middle to nothing at the sides.
setup::Image fading() {
  setup::Image image({kGlowSide, kGlowSide}, 4, 255);
  constexpr float kMiddle = static_cast<float>(kGlowSide - 1) / 2.0F;
  for (int y = 0; y < kGlowSide; ++y) {
    for (int x = 0; x < kGlowSide; ++x) {
      const float away =
          std::hypot(static_cast<float>(x) - kMiddle, static_cast<float>(y) - kMiddle) / kMiddle;
      const float left = std::max(0.0F, 1.0F - away);
      image.at(x, y)[3] = static_cast<uint8_t>(std::lround(255.0F * left * left));
    }
  }
  return image;
}

setup::cmb::Model readModel(const Source &source, const std::filesystem::path &dump) {
  const setup::Bytes archive = setup::ctr::Ncch::open(dump).romfs().read(source.archive);
  if (source.archive.ends_with(".zar")) {
    return setup::cmb::Model::parse(setup::zar::read(archive, source.model));
  }
  setup::Files files = setup::gar::files(setup::lzs::unpacked(archive));
  const auto model = files.find(std::string(source.model));
  if (model == files.end()) {
    throw std::runtime_error("no " + std::string(source.model) + " in the game");
  }
  return setup::cmb::Model::parse(std::move(model->second));
}

// A colour of the light at `share` of its strength, as an SVG has it.
std::string shaded(const SDL_FColor &light, float share, float white) {
  const auto part = [&](float from) {
    const float mixed = from * share * (1.0F - white) + white;
    return std::to_string(std::lround(255.0F * std::clamp(mixed, 0.0F, 1.0F)));
  };
  return "rgb(" + part(light.r) + "," + part(light.g) + "," + part(light.b) + ")";
}

// A side of the box: a question mark in a frame.
setup::Image boxSide(const SDL_FColor &light) {
  const std::string frame = shaded(light, 1.0F, 0.35F);
  const std::string mark = shaded(light, 1.0F, 0.85F);
  const std::string art =
      R"(<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 100 100" width="100" height="100">)"
      R"(<rect width="100" height="100" fill=")" +
      frame + R"("/><rect x="7" y="7" width="86" height="86" rx="7" fill=")" +
      shaded(light, 0.62F, 0.0F) +
      R"("/><path d="M35 39 A15.5 15.5 0 1 1 57 53 C51 56 50 58 50 64" fill="none" stroke=")" +
      mark +
      R"(" stroke-width="9.5" stroke-linecap="round"/><circle cx="50" cy="78" r="6" fill=")" +
      mark + R"("/></svg>)";
  SDL_Surface *drawn = drawnSvg(art, kBoxSide, kBoxSide);
  SDL_Surface *rgba =
      drawn != nullptr ? SDL_ConvertSurface(drawn, SDL_PIXELFORMAT_RGBA32) : nullptr;
  SDL_DestroySurface(drawn);
  if (rgba == nullptr) {
    throw sdlError("the box");
  }
  setup::Image image({rgba->w, rgba->h}, 4);
  for (int y = 0; y < rgba->h; ++y) {
    const uint8_t *row = static_cast<const uint8_t *>(rgba->pixels) +
                         static_cast<size_t>(y) * static_cast<size_t>(rgba->pitch);
    std::copy_n(row, static_cast<size_t>(rgba->w) * 4, image.at(0, y));
  }
  SDL_DestroySurface(rgba);
  return image;
}

SDL_Texture *upload(SDL_Renderer *renderer, const setup::Image &image) {
  SDL_Texture *texture =
      SDL_CreateTexture(renderer, SDL_PIXELFORMAT_ABGR8888, SDL_TEXTUREACCESS_STATIC,
                        image.size.width, image.size.height);
  if (texture == nullptr) {
    throw sdlError("SDL_CreateTexture");
  }
  SDL_UpdateTexture(texture, nullptr, image.pixels.data(), image.size.width * 4);
  SDL_SetTextureScaleMode(texture, SDL_SCALEMODE_LINEAR);
  SDL_SetTextureBlendMode(texture, SDL_BLENDMODE_NONE);
  return texture;
}

// The games' items are solid whatever their textures' alpha says.
setup::Image solid(setup::Image image) {
  for (size_t at = 3; at < image.pixels.size(); at += 4) {
    image.pixels[at] = 255;
  }
  return image;
}

setup::Image greyed(setup::Image image) {
  for (size_t at = 0; at < image.pixels.size(); at += 4) {
    const uint32_t luma =
        (image.pixels[at] * 77U + image.pixels[at + 1] * 150U + image.pixels[at + 2] * 29U) >> 8U;
    std::fill_n(image.pixels.begin() + static_cast<std::ptrdiff_t>(at), 3,
                static_cast<uint8_t>(luma));
  }
  return image;
}

} // namespace

TitleItem::TitleItem(SDL_Renderer *renderer, WindowPresence &window, const SDL_FColor &light)
    : renderer_(renderer), light_(light), presence_(window.watch([this](SurfaceChange change) {
        if (change == SurfaceChange::RendererRemade) {
          dropTextures();
          makeTextures();
        }
      })) {
}

TitleItem::TitleItem(SDL_Renderer *renderer, WindowPresence &window, std::string_view game)
    : TitleItem(renderer, window, sourceOf(game).light) {
  front_ = kBoxFront;
  lean_ = kBoxLean;
  images_.push_back(boxSide(light_));
  // Each side by the way it faces and its right and its up, seen from outside.
  constexpr std::array<std::array<Vector, 3>, 6> kSides{{
      {{{0, 0, 1}, {1, 0, 0}, {0, 1, 0}}},
      {{{1, 0, 0}, {0, 0, -1}, {0, 1, 0}}},
      {{{0, 0, -1}, {-1, 0, 0}, {0, 1, 0}}},
      {{{-1, 0, 0}, {0, 0, 1}, {0, 1, 0}}},
      {{{0, 1, 0}, {1, 0, 0}, {0, 0, -1}}},
      {{{0, -1, 0}, {1, 0, 0}, {0, 0, 1}}},
  }};
  constexpr std::array<SDL_FPoint, 4> kCorners{{{-1, -1}, {1, -1}, {1, 1}, {-1, 1}}};
  for (const auto &[out, right, up] : kSides) {
    const auto first = static_cast<uint32_t>(vertices_.size());
    for (const SDL_FPoint &corner : kCorners) {
      Vector at{};
      for (size_t axis = 0; axis < 3; ++axis) {
        at[axis] = out[axis] + right[axis] * corner.x + up[axis] * corner.y;
      }
      vertices_.push_back({at, out, {(corner.x + 1.0F) / 2.0F, (1.0F - corner.y) / 2.0F}});
    }
    triangles_.push_back({{first, first + 1, first + 2}, 0});
    triangles_.push_back({{first, first + 2, first + 3}, 0});
  }
  settle();
  makeTextures();
}

TitleItem::TitleItem(SDL_Renderer *renderer, WindowPresence &window, std::string_view game,
                     const std::filesystem::path &dump)
    : TitleItem(renderer, window, sourceOf(game).light) {
  const Source *const source = &sourceOf(game);
  front_ = source->front;
  lean_ = kLean;
  const setup::cmb::Model model = readModel(*source, dump);
  // A mesh's textures are its material's first; the rest only shade it.
  for (const setup::cmb::Mesh &mesh : model.meshes) {
    const auto index = static_cast<size_t>(model.textureOf(mesh));
    const setup::Texture &texture = model.textures.at(index);
    const auto pixels = model.textureData(texture);
    if (!pixels) {
      throw std::runtime_error("the item's textures are outside its model");
    }
    images_.push_back(
        solid(setup::pica::decode(*pixels, {texture.width, texture.height}, texture.format)));

    const setup::cmb::Shape &shape = model.shapes.at(mesh.shape);
    const setup::cmb::Column positions = model.perVertex(shape, setup::cmb::Slice::Position);
    const setup::cmb::Column normals = model.perVertex(shape, setup::cmb::Slice::Normal);
    const setup::cmb::Column uvs = model.perVertex(shape, setup::cmb::Slice::Tex0);
    const auto first = static_cast<uint32_t>(vertices_.size());
    for (const setup::cmb::Triangle &corners : model.triangles(shape)) {
      triangles_.push_back(
          {{first + corners[0], first + corners[1], first + corners[2]}, images_.size() - 1});
    }
    // Half a turn about x sets an item stored head down upright.
    const double up = source->headDown ? -1.0 : 1.0;
    const auto upright = [up](const setup::Vec3 &from) {
      return Vector{static_cast<float>(from[0]), static_cast<float>(from[1] * up),
                    static_cast<float>(from[2] * up)};
    };
    for (size_t i = 0; i < positions.size(); ++i) {
      const setup::Vec2 uv = uvs.at<2>(i);
      // The games' rows go up, an image's down.
      vertices_.push_back({upright(positions.vec3(i)),
                           upright(normals.vec3(i)),
                           {static_cast<float>(uv[0]), 1.0F - static_cast<float>(uv[1])}});
    }
  }
  if (triangles_.empty()) {
    throw std::runtime_error("the item has no triangles");
  }
  settle();
  makeTextures();
}

void TitleItem::settle() {
  // The box is of the vertices drawn: a shape's column can hold others' too.
  Vector low{INFINITY, INFINITY, INFINITY};
  Vector high{-INFINITY, -INFINITY, -INFINITY};
  for (const Triangle &triangle : triangles_) {
    for (const uint32_t corner : triangle.corners) {
      const Vector &at = vertices_.at(corner).position;
      for (size_t axis = 0; axis < 3; ++axis) {
        low[axis] = std::min(low[axis], at[axis]);
        high[axis] = std::max(high[axis], at[axis]);
      }
    }
  }
  float farthest = 0.0F;
  for (Vertex &vertex : vertices_) {
    for (size_t axis = 0; axis < 3; ++axis) {
      vertex.position[axis] -= (low[axis] + high[axis]) / 2.0F;
    }
    const float length = std::sqrt(dot(vertex.normal, vertex.normal));
    for (float &part : vertex.normal) {
      part /= std::max(length, 1e-6F);
    }
  }
  for (const Triangle &triangle : triangles_) {
    for (const uint32_t corner : triangle.corners) {
      const Vector &at = vertices_[corner].position;
      farthest = std::max(farthest, std::sqrt(dot(at, at)));
    }
  }
  for (Vertex &vertex : vertices_) {
    for (float &part : vertex.position) {
      part /= farthest;
    }
  }
}

TitleItem::~TitleItem() {
  dropTextures();
}

void TitleItem::makeTextures() {
  halo_ = upload(renderer_, fading());
  SDL_SetTextureBlendMode(halo_, SDL_BLENDMODE_ADD);
  SDL_SetTextureColorModFloat(halo_, light_.r, light_.g, light_.b);
  skins_.reserve(images_.size());
  for (const setup::Image &image : images_) {
    Skin &skin = skins_.emplace_back();
    skin.color = upload(renderer_, image);
    skin.grey = upload(renderer_, greyed(image));
  }
}

void TitleItem::dropTextures() {
  for (const Skin &skin : skins_) {
    SDL_DestroyTexture(skin.color);
    SDL_DestroyTexture(skin.grey);
  }
  skins_.clear();
  SDL_DestroyTexture(std::exchange(halo_, nullptr));
  SDL_DestroyTexture(std::exchange(drawn_, nullptr));
}

void TitleItem::glow(SDL_FPoint centre, const Light &light) const {
  if (light.strength <= 0.0F) {
    return;
  }
  SDL_SetTextureAlphaModFloat(halo_, light.strength);
  const float reach = light.radius * kGlowReach;
  const SDL_FRect to{centre.x - reach, centre.y - reach, reach * 2.0F, reach * 2.0F};
  SDL_RenderTexture(renderer_, halo_, nullptr, &to);
}

void TitleItem::render(int side, const Look &look) {
  if (drawn_ != nullptr && drawn_->w != side) {
    SDL_DestroyTexture(drawn_);
    drawn_ = nullptr;
  }
  if (drawn_ == nullptr) {
    drawn_ = SDL_CreateTexture(renderer_, SDL_PIXELFORMAT_ABGR8888, SDL_TEXTUREACCESS_TARGET, side,
                               side);
    if (drawn_ == nullptr) {
      throw sdlError("SDL_CreateTexture");
    }
    SDL_SetTextureScaleMode(drawn_, SDL_SCALEMODE_LINEAR);
    // Opaque where it is drawn and empty elsewhere, so its colours are already multiplied.
    SDL_SetTextureBlendMode(drawn_, SDL_BLENDMODE_BLEND_PREMULTIPLIED);
  } else if (look == drawnLook_) {
    return;
  }
  drawnLook_ = look;

  const float turn = front_ + look.turn;
  const float sinTurn = std::sin(turn);
  const float cosTurn = std::cos(turn);
  const float sinLean = std::sin(lean_);
  const float cosLean = std::cos(lean_);
  const auto turned = [&](const Vector &v) {
    const float x = v[0] * cosTurn + v[2] * sinTurn;
    const float z = v[2] * cosTurn - v[0] * sinTurn;
    return Vector{x, v[1] * cosLean - z * sinLean, v[1] * sinLean + z * cosLean};
  };
  // Half way between the light and the eye, which looks along the z axis.
  const float half = std::sqrt(2.0F + 2.0F * kLight[2]);
  const Vector shiny{kLight[0] / half, kLight[1] / half, (kLight[2] + 1.0F) / half};
  const float middle = static_cast<float>(side) / 2.0F;
  const float light = look.grey ? kGreyLight : 1.0F;
  std::vector<SDL_Vertex> lit(vertices_.size());
  std::vector<SDL_Vertex> shine(vertices_.size());
  std::vector<float> depth(vertices_.size());
  for (size_t i = 0; i < vertices_.size(); ++i) {
    const Vector at = turned(vertices_[i].position);
    const Vector normal = turned(vertices_[i].normal);
    const float shade = (kBase + kLit * std::max(0.0F, dot(normal, kLight))) * light;
    const float glint =
        kShine * std::pow(std::max(0.0F, dot(normal, shiny)), kShineSharpness) * light;
    const SDL_FPoint place{middle + at[0] * middle, middle - at[1] * middle};
    lit[i] = {place, {shade, shade, shade, 1.0F}, vertices_[i].uv};
    shine[i] = {place, {1.0F, 1.0F, 1.0F, glint}, {}};
    depth[i] = at[2];
  }

  // Far to near; a triangle and its highlight are drawn before the next covers them.
  std::vector<std::tuple<float, size_t>> order;
  order.reserve(triangles_.size());
  for (size_t i = 0; i < triangles_.size(); ++i) {
    const auto &[a, b, c] = triangles_[i].corners;
    const SDL_FPoint &p = lit[a].position;
    const SDL_FPoint &q = lit[b].position;
    const SDL_FPoint &r = lit[c].position;
    // Counter-clockwise faces the player; the window's y goes down.
    if ((q.x - p.x) * (r.y - p.y) - (r.x - p.x) * (q.y - p.y) < 0.0F) {
      order.emplace_back(depth[a] + depth[b] + depth[c], i);
    }
  }
  std::ranges::sort(order);

  SDL_Texture *const before = SDL_GetRenderTarget(renderer_);
  SDL_SetRenderTarget(renderer_, drawn_);
  SDL_SetRenderDrawColor(renderer_, 0, 0, 0, 0);
  SDL_RenderClear(renderer_);
  SDL_SetRenderTextureAddressMode(renderer_, SDL_TEXTURE_ADDRESS_WRAP, SDL_TEXTURE_ADDRESS_WRAP);
  SDL_SetRenderDrawBlendMode(renderer_, SDL_BLENDMODE_ADD);
  for (const auto &[z, index] : order) {
    const Triangle &triangle = triangles_[index];
    std::array<SDL_Vertex, 3> face{};
    std::array<SDL_Vertex, 3> glint{};
    for (size_t i = 0; i < 3; ++i) {
      face[i] = lit[triangle.corners[i]];
      glint[i] = shine[triangle.corners[i]];
    }
    const Skin &skin = skins_[triangle.skin];
    SDL_RenderGeometry(renderer_, look.grey ? skin.grey : skin.color, face.data(), 3, nullptr, 0);
    if (std::ranges::any_of(glint, [](const SDL_Vertex &v) {
          return v.color.a > 0.004F;
        })) {
      SDL_RenderGeometry(renderer_, nullptr, glint.data(), 3, nullptr, 0);
    }
  }
  SDL_SetRenderDrawBlendMode(renderer_, SDL_BLENDMODE_BLEND);
  SDL_SetRenderTextureAddressMode(renderer_, SDL_TEXTURE_ADDRESS_AUTO, SDL_TEXTURE_ADDRESS_AUTO);
  SDL_SetRenderTarget(renderer_, before);
}

void TitleItem::draw(SDL_FPoint centre, float radius, const Look &look, float alpha) {
  const int size = static_cast<int>(std::lround(radius * 2.0F));
  if (size < 4 || alpha <= 0.0F) {
    return;
  }
  render(size * kOversize, look);
  // Its colours hold its alpha.
  SDL_SetTextureColorModFloat(drawn_, alpha, alpha, alpha);
  SDL_SetTextureAlphaModFloat(drawn_, alpha);
  const SDL_FRect to{std::round(centre.x - radius), std::round(centre.y - radius),
                     static_cast<float>(size), static_cast<float>(size)};
  SDL_RenderTexture(renderer_, drawn_, nullptr, &to);
}

} // namespace z3d::app
