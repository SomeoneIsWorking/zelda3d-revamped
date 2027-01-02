// The button prompts and words drawn into a menu texture's cells (hud.hpp), each as large as fits
// its cell and centred: port-assets' pad glyphs, caps of the app's keys, and lettering in
// port-assets' key font.
#pragma once

#include "base/kit.hpp"
#include "imaging/app_keys.hpp"
#include "imaging/font.hpp"

#include <cstdint>
#include <map>
#include <mutex>
#include <string>
#include <string_view>

namespace z3d::setup {

// What the player holds, as a prompt shows it: an Xbox pad or a PlayStation one, the keyboard, or
// the screen.
enum class PromptDevice : uint8_t { Pad, Keyboard, Touch, PlayStation };

// The first key a prompt cell names.
[[nodiscard]] const std::string &firstKey(const json::Value &cell);

struct StickArrows;

// Any thread may draw.
class Prompts {
public:
  explicit Prompts(const Kit &kit) : kit_(kit) {
  }

  // `text` over an outline of `stroke` pixels in black.
  [[nodiscard]] Image lettering(Size size, std::u32string_view text, Colour colour,
                                int stroke) const;
  // `text` a letter to each equal part of the width, all of one size and on one line.
  [[nodiscard]] Image row(Size size, std::u32string_view text, Colour colour, int stroke) const;
  // A drawing of one of the kit's glyph sets; `dimmed` for a button that cannot be used now.
  [[nodiscard]] Image glyph(Size size, std::string_view set, std::string_view name,
                            bool dimmed = false) const;
  // What a prompt cell of the edit table (sets/hud/) shows on a device: the pad's buttons, the
  // app's keys where it names any, or what a finger presses. The ocarina's notes are
  // coloured on touch, where no button plays them.
  [[nodiscard]] Image shown(PromptDevice device, Size size, const json::Value &cell,
                            const AppKeys &keys) const;
  // The set's stick with `arrows` at its edges, as large as the other buttons beside it in a text.
  [[nodiscard]] Image stick(Size size, std::string_view set, const StickArrows &arrows) const;
  // What it shows on a pad whose glyphs are `set`: its `glyph`, four of them as
  // the face buttons sit (top, left, right, bottom), or its `chord`, the held button over the
  // pressed one. Nothing for a cell of touch's alone.
  [[nodiscard]] Image pad(Size size, const json::Value &cell, std::string_view set) const;
  // The cap of the keys the cell's `key` names, or the mouse button's; the drawing its `cap` names
  // where that is no key; for a cell with a `dash`, that half of the dash between a range's two
  // caps.
  [[nodiscard]] Image key(Size size, const json::Value &cell, const AppKeys &keys) const;
  // The silhouette of what a finger presses for it, by the first key the cell names: a slot's ring,
  // the button of a verb, or a tap on what the prompt stands beside; the drawing its `touch` names
  // where only touch covers a letter of the game's own art.
  [[nodiscard]] Image touch(Size size, const json::Value &cell) const;

private:
  const Image &drawing(std::string_view set, std::string_view name) const;

  const Kit &kit_;
  mutable std::mutex mutex_;
  mutable std::map<std::string, Image> drawings_;
};

} // namespace z3d::setup
