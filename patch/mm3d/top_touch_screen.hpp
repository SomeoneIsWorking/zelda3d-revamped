// Where the title's and file select's touch screens sit on the top screen (top_touch_screen.cpp).
#pragma once

namespace z3dmods::mm3d {

// The touch screen's width and the top screen's, in pixels.
inline constexpr float kTouchWidth = 320.0F;
inline constexpr float kTopWidth = 400.0F;
inline constexpr float kTopHeight = 240.0F;
// The touch screen's left edge on the top screen: in its middle.
inline constexpr float kTouchLeft = (kTopWidth - kTouchWidth) / 2.0F;

// A rect of the top screen, in its pixels.
struct TopRect {
  float left;
  float top;
  float right;
  float bottom;
};

// What is queued on top queue 1 until it is next drawn shows only inside rect; with two rects
// armed, inside each, the queue drawn once for each.
void clipTopQueue1(const TopRect &rect);

} // namespace z3dmods::mm3d
