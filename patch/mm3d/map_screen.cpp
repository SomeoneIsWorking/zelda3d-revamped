// The Map screen on the top screen (decomp docs/ui.md "Map screen"): its draw queues the touch
// page over the top screen's map at the page's own place, for the stylus spreads across the top
// screen (top_touch_screen.cpp readTouch) and the game hit-tests where it draws.
// The games' own menus keep the game's parts: the loupe is drawn under the pointer, A's button is
// moved from beside the place name into the bottom right corner, X's prompt left of it and the
// panning arrows, which a drag follows wherever it starts, around the middle of the map.
// The single-screen menus put their header and footer over it instead. The loupe, the arrows and
// A's button, which scale the touch screen's local map, are left out: here that map has one size
// (minimap.cpp).
#include "../common/guest.hpp"
#include "map_screen.hpp"
#include "menu_text.hpp"
#include "pause_menu.hpp"
#include "layout_draws.hpp"
#include "symbols.hpp"
#include "top_touch_screen.hpp"
#include "ui_widget.hpp"

#include <stddef.h>
#include <stdint.h>

namespace z3dmods::mm3d {
namespace {

using LayoutDrawFn = void (*)(void *manager, void *layout, int32_t queue, int32_t order);

// A's buttons end at the touch screen's right edge; X's prompt starts at its left edge.
inline constexpr float kButtonsShift = kTopWidth - kTouchWidth;
inline constexpr float kPromptX = 300.0F;
// X's prompt, "Zoom Out" the longer, ends clear of the buttons.
inline constexpr float kPromptShift = -42.0F;

void queue(void *manager, void *layout, int32_t queue, int32_t order) {
  guest::function<LayoutDrawFn>(kLayoutDrawManagerDraw)(manager, layout, queue, order);
}

// Off the screen to the right, for a part the single-screen menus say in their footer: the page's
// animations may show a hidden widget again and move these up and down, but not across.
inline constexpr float kAway = 500.0F;
// The place name's plate, 64 to 260 by 203 to 235 on the page, inside the footer's left end and
// over its rule, clear of the panel's edge. An
// animation writes its group's y, so its parts are moved down, in the group's scale.
inline constexpr float kPlateScale = 0.58F;
inline constexpr float kPlateX = -28.0F;
inline constexpr float kPlateShift = 165.0F;
// The dungeon items' box between the title scroll and the footer, inside the panel's edge. An
// animation slides its group in from the side, so its parts are moved, in the group's scale.
inline constexpr float kItemsShift = 9.0F;
inline constexpr float kItemsScale = 0.75F;
inline constexpr float kItemsY = 59.0F;
// The floors' slider, 262 to 318 on the page, at the right edge. An animation slides its group
// across, so its parts are moved.
inline constexpr float kSliderShift = 74.0F;

// The Song of Soaring's row in the Songs tab's list.
inline constexpr int32_t kSoaringRow = 3;

// Whether X switches the map between Termina's whole and the region's.
bool zooms() {
  const auto *shown = guest::read<uint8_t *>(kMapUiScreen + kMapScreenInfo);
  return shown != nullptr && guest::read<uint8_t>(shown, kMapInfoZoomShown) != 0;
}

bool regionShown() {
  const auto *shown = guest::read<uint8_t *>(kMapUiScreen + kMapScreenInfo);
  return shown != nullptr && guest::read<uint8_t>(shown, kMapInfoRegion) != 0;
}

void hideChildren(const uint8_t *group) {
  for (uint32_t i = 0; uint8_t *part = ui::child(group, i); ++i) {
    ui::setVisible(part, false);
  }
}

// A group's children, moved from the places the layout gives them.
class Parts {
public:
  void find(const uint8_t *group) {
    for (uint32_t i = 0; i < kMost; ++i) {
      parts_[i] = ui::child(group, i);
      if (parts_[i] != nullptr) {
        x_[i] = guest::read<float>(parts_[i], kUiWidgetTranslate);
        y_[i] = guest::read<float>(parts_[i], kUiWidgetTranslate + sizeof(float));
      }
    }
  }

  // One way only: the other is the game's, which steps the slider's button up and down.
  void across(float x) {
    for (uint32_t i = 0; i < kMost && parts_[i] != nullptr; ++i) {
      ui::moveX(parts_[i], x_[i] + x);
    }
  }

  void down(float y) {
    for (uint32_t i = 0; i < kMost && parts_[i] != nullptr; ++i) {
      ui::moveY(parts_[i], y_[i] + y);
    }
  }

private:
  static constexpr uint32_t kMost = 16;
  uint8_t *parts_[kMost] = {};
  float x_[kMost] = {};
  float y_[kMost] = {};
};

// The touch page's widgets, found once for each layout.
class Page {
public:
  void place(void *layout) {
    if (layout != layout_) {
      layout_ = layout;
      expand_ = ui::find(layout, "btn_expansion_g");
      reduce_ = ui::find(layout, "btn_reduction_g");
      decide_ = ui::find(layout, "btn_decide_g");
      return_ = ui::find(layout, "btn_return_l");
      loupe_ = ui::find(layout, "cursor_loupe_g");
      arrows_ = ui::find(layout, "icon_touch_direct");
      placeName_ = ui::find(layout, "btn_place_name_g");
      dungeonItems_ = ui::find(layout, "item_set_base_g");
      placeNameParts_.find(placeName_);
      dungeonItemsParts_.find(dungeonItems_);
      slider_.find(ui::find(layout, "slide_gauge_g"));
      soarText_ = ui::find(layout, "e_wing_message_g");
      soarBox_ = ui::find(layout, "message_window00");
      zones_[0] = ui::find(layout, "bb_map_area_left");
      zones_[1] = ui::find(layout, "bb_map_area_right");
    }
    // The loupe's side zones shade the touch screen's edges, which are inside the top screen.
    for (uint8_t *zone : zones_) {
      ui::setVisible(zone, false);
    }
    if (singleScreenMenus()) {
      placeOurs();
    } else {
      placeGame();
    }
  }

private:
  void placeGame() {
    uint8_t *const buttons[] = {expand_, reduce_, decide_};
    for (uint8_t *button : buttons) {
      ui::moveX(button, kButtonsShift);
    }
    ui::moveX(arrows_, kTouchLeft);
  }

  void placeOurs() {
    uint8_t *const left[] = {expand_, reduce_, decide_, return_, arrows_};
    for (uint8_t *part : left) {
      ui::moveX(part, kAway);
    }
    // The game places the loupe, and an animation shows the groups of soaring's instructions,
    // which would cover the map it chooses on; their children stay hidden.
    hideChildren(loupe_);
    if (soaring()) {
      hideChildren(soarText_);
      hideChildren(soarBox_);
    }
    ui::moveX(placeName_, kPlateX);
    ui::scale(placeName_, kPlateScale, kPlateScale);
    placeNameParts_.down(kPlateShift);
    ui::place(dungeonItems_, 0.0F, kItemsY, kItemsScale);
    const bool termina = mapView() == MapView::Termina;
    dungeonItemsParts_.across(termina ? kAway / kItemsScale : kItemsShift);
    slider_.across(termina ? kAway : kSliderShift);
  }

  void *layout_ = nullptr;
  uint8_t *expand_ = nullptr;
  uint8_t *reduce_ = nullptr;
  uint8_t *decide_ = nullptr;
  uint8_t *return_ = nullptr;
  uint8_t *loupe_ = nullptr;
  uint8_t *arrows_ = nullptr;
  uint8_t *placeName_ = nullptr;
  uint8_t *dungeonItems_ = nullptr;
  Parts placeNameParts_;
  Parts dungeonItemsParts_;
  Parts slider_;
  uint8_t *soarText_ = nullptr;
  uint8_t *soarBox_ = nullptr;
  uint8_t *zones_[2] = {};
};

// The top screen's prompts: X's two and the Song of Soaring's "Select".
class Info {
public:
  void place(void *layout) {
    if (layout != layout_) {
      layout_ = layout;
      prompts_[0] = ui::find(layout, "disp_text_detail");
      prompts_[1] = ui::find(layout, "disp_text_whole");
      prompts_[2] = ui::find(layout, "disp_warp_select");
    }
    for (uint8_t *prompt : prompts_) {
      ui::moveX(prompt, singleScreenMenus() ? kAway : kPromptX + kPromptShift);
    }
  }

private:
  void *layout_ = nullptr;
  uint8_t *prompts_[3] = {};
};

struct SoarTap {
  bool held = false;
  bool tapped = false;
};
constinit SoarTap soarTap;
constinit Page page;
constinit Info info;

} // namespace

size_t mapPagePrompts(MenuPrompt *prompts) {
  if (!zooms()) {
    return 0;
  }
  prompts[0] = {kMenuTextButtonX, regionShown() ? kMenuTextZoomOut : kMenuTextZoomIn, kButtonX};
  return 1;
}

namespace {

// The footer's prompts; their count.
size_t footerPrompts(MenuPrompt *prompts) {
  size_t count = 0;
  if (soaring()) {
    // Its question's window reaches the screen's bottom and shows its own choices.
    if (guest::read<uint8_t>(kMapUiScreen + kMapScreenSoarAsked) != 0) {
      return 0;
    }
    prompts[count++] = {kMenuTextButtonA, kMenuTextChoose, kButtonA};
  } else {
    count += mapPagePrompts(prompts);
  }
  prompts[count++] = kMenuClose;
  return count;
}

} // namespace

bool soaring() {
  return guest::read<uint8_t>(kMapUiScreen + kMapScreenSoaring) != 0;
}

bool soarChoosing() {
  return soaring() && guest::read<uint8_t>(kMapUiScreen + kMapScreenSoarAsked) == 0;
}

void pressSoaring() {
  soarTap.tapped = true;
}

bool takeSoarPress() {
  const bool tapped = soarTap.tapped;
  soarTap.tapped = false;
  return tapped;
}

// A touch's column on the top screen's map, from hooks.s: where the stylus is read across the top
// screen already it is not stretched once more, which chose a statue further right.
extern "C" float soarColumn(float column) {
  return touchesTop() ? column : column * kTopWidth / kTouchWidth;
}

// As MapScreen_UpdateSoaring has a touch choose the statue nearest to it, from hooks.s: `chosen`
// is that one, `far` the square of the way to it. Returns the one chosen before.
extern "C" uint32_t soarTouched(const uint8_t *screen, uint32_t chosen, uint32_t touched,
                                float far) {
  // A fingertip, on the top screen.
  constexpr float kNear = 32.0F;
  const uint32_t before = guest::read<uint8_t>(screen, kMapScreenSoarChosen);
  if (touched != 0 && !soarTap.held && chosen == before && far < kNear * kNear) {
    soarTap.tapped = true;
  }
  soarTap.held = touched != 0;
  return before;
}

bool mapHasFloors() {
  const auto *layout = guest::read<uint8_t *>(kMapUiScreen + kMapScreenPage);
  return layout != nullptr && guest::read<int32_t>(layout, kMapPageFloorCount) > 1;
}

MapView mapView() {
  if (!singleScreenMenus() || soaring() || !mapHasFloors()) {
    return MapView::Both;
  }
  // Without the region's map X does nothing, and the floors are all there is to see.
  return zooms() && !regionShown() ? MapView::Termina : MapView::Floors;
}

// MapScreen_Draw's queueing of its touch page (layout_draws.cpp).
void drawMapPage(void *manager, void *layout, int32_t /*queue*/, int32_t order) {
  page.place(layout);
  if (!singleScreenMenus()) {
    queue(manager, layout, kDrawQueueTop3, order);
    return;
  }
  if (roomUp()) {
    drawRoomMenu(manager, layout);
    return;
  }
  MenuPrompt prompts[kMenuPromptsMost];
  const size_t count = footerPrompts(prompts);
  drawMapFrame(manager, layout, static_cast<uint32_t>(order),
               soaring() ? kMenuTextSongName + kSoaringRow : 0, prompts, count,
               mapView() == MapView::Floors);
}

// MapScreen_Draw's queueing of the top screen's place name and X's prompt: not over the floors,
// which have the page to themselves.
void drawMapInfo(void *manager, void *layout, int32_t drawQueue, int32_t order) {
  if (mapView() == MapView::Floors) {
    return;
  }
  info.place(layout);
  if (roomUp()) {
    standOnMapPage(layout);
  }
  queue(manager, layout, drawQueue, order);
}

} // namespace z3dmods::mm3d
