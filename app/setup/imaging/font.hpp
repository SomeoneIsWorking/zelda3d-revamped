// Text drawn from an outline font.
#pragma once

#include "imaging/draw.hpp"

#include <filesystem>
#include <memory>
#include <optional>
#include <string_view>

namespace z3d::setup {

// What of the text a place names: its left end at the ascender's top, its left end on the baseline,
// or its middle both ways.
enum class Anchor { AscenderLeft, BaselineLeft, Middle };

class Font {
public:
  // `size` in pixels an em; `weight` sets a variable font's first axis.
  Font(const std::filesystem::path &file, double size, std::optional<int> weight = std::nullopt);
  ~Font();
  Font(Font &&) noexcept;
  Font &operator=(Font &&) noexcept;

  // Where UTF-8 `text`'s ink lies about its anchor, with an outline of `stroke` pixels.
  [[nodiscard]] Edges inkOf(std::string_view text, Anchor anchor = Anchor::AscenderLeft,
                            double stroke = 0) const;
  // How far the pen moves.
  [[nodiscard]] double lengthOf(std::string_view text) const;

  void draw(Image &image, Point at, std::string_view text, Colour colour,
            Anchor anchor = Anchor::AscenderLeft) const;
  // The same over an outline of `stroke` pixels.
  void drawOutlined(Image &image, Point at, std::string_view text, Colour colour, int stroke,
                    Colour outline) const;

private:
  struct Face;
  std::unique_ptr<Face> face_;
};

} // namespace z3d::setup
