// Where the title's and file select's touch screens sit on the top screen (top_touch_screen.cpp).
#pragma once

#include <stdint.h>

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

// Whether the stylus is read across the top screen now.
bool touchesTop();

// What is queued on top queue 1 until it is next drawn shows only inside rect; with two rects
// armed, inside each, the queue drawn once for each.
void clipTopQueue1(const TopRect &rect);

// The Map screen's map, in the frame being drawn, is drawn whole into rect, or nowhere with an empty
// one. The scene goes with it once setTopMapped says there is a map: that is drawn through its camera.
void insetTopMap(const TopRect &rect);
void setTopMapped(bool mapped);
// The models added to the frame's scene so far.
uint32_t sceneModelCount();

} // namespace z3dmods::mm3d
