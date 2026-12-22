#include "imaging/text_font.hpp"

#include "imaging/channels.hpp"
#include "imaging/resize.hpp"

#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <string_view>

namespace z3d::setup {
namespace {

// The letters the fit is measured on.
constexpr char32_t kCapital = U'H';
constexpr std::u32string_view kRunningText =
    U"The quick brown fox jumps over the lazy dog. You got it! Press again to draw, and release "
    U"to shoot. What's that? I can't believe you're here, 100 Rupees or not...";
// Room beside the advance box for ink that hangs over it, in the game's pixels.
constexpr double kOverhang = 3;
constexpr double kTrialSize = 1000;

int whole(double value) {
  return static_cast<int>(std::nearbyint(value));
}

const DrawnGlyph &glyphOf(const DrawnGlyphs &cells, char32_t character) {
  const auto found = cells.find(character);
  if (found == cells.end()) {
    throw std::runtime_error("the game's font lacks a letter the fit is measured on");
  }
  return found->second;
}

// The first inked row and the one after the last.
Box capitalInk(const DrawnGlyphs &cells) {
  const auto ink = inkBox(mapped(glyphOf(cells, kCapital).cell, [](int value) {
    return value >= 128 ? 255 : 0;
  }));
  if (!ink) {
    throw std::runtime_error("the fit's capital has no ink");
  }
  return *ink;
}

// Pixels an em at which the outline font's capital is as tall as the game's.
double fittedSize(const std::filesystem::path &outline, std::optional<int> weight, Box ink) {
  const Edges trial = Font(outline, kTrialSize, weight).inkOf({&kCapital, 1}, Anchor::BaselineLeft);
  return kTrialSize * (ink.bottom - ink.top) / -trial.top;
}

} // namespace

FittedFont::FittedFont(const std::filesystem::path &outline, std::optional<int> weight,
                       const DrawnGlyphs &cells, int scale)
    : cell_(glyphOf(cells, kCapital).cell.size), scale_(scale), baseline_(capitalInk(cells).bottom),
      font_(outline, fittedSize(outline, weight, capitalInk(cells)) * scale, weight) {
  double natural = 0;
  int advances = 0;
  for (const char32_t &character : kRunningText) {
    natural += font_.lengthOf({&character, 1});
    advances += glyphOf(cells, character).advance;
  }
  tracking_ = (advances - natural / scale) / static_cast<double>(kRunningText.size());
}

std::optional<FittedFont::Glyph> FittedFont::draw(char32_t character) const {
  if (!font_.has(character)) {
    return std::nullopt;
  }
  const std::u32string_view text(&character, 1);
  const double boxed = font_.lengthOf(text) / scale_ + tracking_;
  const int advance = std::max(1, whole(boxed));
  const int left = std::max(0, (cell_.width - advance) / 2);
  // The advance box with room on both sides, drawn at its own width and then stretched.
  const int height = cell_.height * scale_;
  Image strip({whole((boxed + 2 * kOverhang) * scale_), height}, 1);
  font_.draw(strip, {(kOverhang + tracking_ / 2) * scale_, static_cast<double>(baseline_ * scale_)},
             text, {255}, Anchor::BaselineLeft);
  strip = resize(strip, {whole((advance + 2 * kOverhang * advance / boxed) * scale_), height},
                 Filter::Lanczos);
  Glyph glyph;
  glyph.large = Image({cell_.width * scale_, height}, 1);
  paste(glyph.large, strip, {whole((left - kOverhang * advance / boxed) * scale_), 0});
  glyph.drawn = {left, advance, mapped(reduce(glyph.large, scale_), [](int value) {
                   return (value + 8) / 17 * 17;
                 })};
  return glyph;
}

} // namespace z3d::setup
