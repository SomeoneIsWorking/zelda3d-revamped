// A layout's widgets placed as the game's own setters place them (decomp UiWidget, docs/ui.md).
#pragma once

#include "../common/guest.hpp"
#include "symbols.hpp"

#include <stdint.h>

namespace z3dmods::mm3d::ui {

using FindWidgetFn = uint8_t *(*)(void *layout, const char *name);

// A translate or scale field set with its flag in flags, and in activeFlags whether it holds its
// default, so the game relays the widget. Whether it changed.
inline bool set(uint8_t *widget, uint32_t offset, float value, uint32_t flag, float fallback) {
  if (guest::read<float>(widget, offset) == value) {
    return false;
  }
  guest::write(widget, offset, value);
  guest::write(widget, kUiWidgetFlags, guest::read<uint32_t>(widget, kUiWidgetFlags) | flag);
  const auto active = guest::read<uint32_t>(widget, kUiWidgetActiveFlags) & ~flag;
  guest::write(widget, kUiWidgetActiveFlags, value == fallback ? active | flag : active);
  return true;
}

inline bool moveX(uint8_t *widget, float x) {
  return set(widget, kUiWidgetTranslate, x, kUiWidgetTranslateX, 0.0F);
}

inline bool moveY(uint8_t *widget, float y) {
  return set(widget, kUiWidgetTranslate + sizeof(float), y, kUiWidgetTranslateY, 0.0F);
}

inline bool scaleX(uint8_t *widget, float x) {
  return set(widget, kUiWidgetScale, x, kUiWidgetScaleX, 1.0F);
}

inline bool scale(uint8_t *widget, float x, float y) {
  const bool movedX = scaleX(widget, x);
  const bool movedY = set(widget, kUiWidgetScale + sizeof(float), y, kUiWidgetScaleY, 1.0F);
  return movedX || movedY;
}

inline bool place(uint8_t *widget, float x, float y, float scaleX, float scaleY) {
  const bool movedX = moveX(widget, x);
  const bool movedY = moveY(widget, y);
  const bool scaled = scale(widget, scaleX, scaleY);
  return movedX || movedY || scaled;
}

inline bool place(uint8_t *widget, float x, float y, float scale) {
  return place(widget, x, y, scale, scale);
}

// Hidden until the game shows it again; it stays hidden once its flags are written (decomp
// docs/hud.md).
inline void hide(uint8_t *widget) {
  if (guest::read<uint32_t>(widget, kUiWidgetFlags) == kUiWidgetFlagsHidden) {
    return;
  }
  guest::write<uint32_t>(widget, kUiWidgetFlags, kUiWidgetFlagsHidden);
  guest::write<uint32_t>(widget, kUiWidgetActiveFlags, kUiWidgetActiveFlagsHidden);
}

// Shown or hidden as the game's own setter does it; the setter takes the widget's place block.
inline void setVisible(uint8_t *widget, bool visible) {
  guest::function<void (*)(uint8_t *, uint32_t)>(kUiWidgetSetVisible)(widget + kUiWidgetTranslate,
                                                                       visible ? 1U : 0U);
}

inline uint8_t *root(void *layout) {
  return static_cast<uint8_t *>(layout) + kUiLayoutRoot;
}

// The layout's matrices worked out again from its widgets' places, as its screen's update does;
// `step` advances its animations.
// The game passes the step in s0.
typedef void (*CalcFn)(void *layout, float step) __attribute__((pcs("aapcs-vfp")));
inline void calc(void *layout, float step) {
  guest::function<CalcFn>(kUiLayoutCalc)(layout, step);
}

inline uint8_t *find(void *layout, const char *name) {
  return guest::function<FindWidgetFn>(kUiLayoutFindWidget)(layout, name);
}

// The widget's child at index, if it has one.
inline uint8_t *child(const uint8_t *widget, uint32_t index) {
  if (widget == nullptr || index >= guest::read<uint32_t>(widget, kUiWidgetChildCount)) {
    return nullptr;
  }
  return guest::read<uint8_t *>(guest::read<uintptr_t>(widget, kUiWidgetChildren) +
                                index * sizeof(uint32_t));
}

// Where the widget was last drawn, across the screen.
inline float drawnX(const uint8_t *widget) {
  return guest::read<float>(widget, kUiWidgetWorld + 3 * sizeof(float));
}

} // namespace z3dmods::mm3d::ui
