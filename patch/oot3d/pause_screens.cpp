// The pause screens our way (pause_quads.hpp). Each screen's builder is overridden: the game's
// own runs (hooks.s, the builder's first instruction and a branch back into it), then its quads
// are placed ours: BACK cornered, the tabs' bar off the screen, the tabs along the bottom moved
// right of BACK, and on the item screen the panel and the button column off the screen for ours.
// Touch_InRect is ours too, so that while one of them is open BACK and the tabs answer where we
// draw them; the rest of it is the game's: the stylus's point inside the rect, edges in, once its
// flag for the phase is up.
#include "pause_screens.hpp"

#include "../common/guest.hpp"
#include "inventory_screen.hpp"
#include "menu_quads.hpp"
#include "ocarina_touch.hpp"
#include "pause_menu.hpp"
#include "pause_quads.hpp"
#include "slot_column.hpp"
#include "symbols.hpp"

namespace z3dmods::oot3d {

// The game's builders, from hooks.s.
void itemMenuGame();
void gearMenuGame();
void mapMenuGame();
void saveMenuGame();

namespace {

using SetUvsFn = void (*)(void *batch, const float *corner, const float *size, int32_t count,
                          int32_t first);
using DrawFn = void (*)(void *object);

// Touch_InRect's phases, each with its flag in gTouch; a phase past them asks no flag.
inline constexpr uint32_t kPhaseFlags[] = {kTouchPhase0, kTouchPhase1, kTouchPhase2, kTouchPhase3};
// The item screen's panel's two quads and the button column's stone and its buttons' frames.
inline constexpr uint32_t kPanelQuads = 2;
inline constexpr uint32_t kColumnQuads = 13;
// BACK's two quads and BACK lit's three; the overworld map cuts lit's last into three strips.
inline constexpr uint32_t kBackQuads = 2;
inline constexpr uint32_t kBackLitQuads = 3;
inline constexpr uint32_t kMapBackLitQuads = 5;
// The Map tab's face, the item screen's middle tab.
inline constexpr uint32_t kMapTab = 1;
// A model's draw in its vtable.
inline constexpr uint32_t kModelDrawSlot = 3;
// gItemMenuDrawFlags' words; the first is not read.
inline constexpr uint32_t kItemMenuDrawFlagCount = 4;

constinit PauseQuads itemQuads;
constinit PauseQuads gearQuads;
constinit PauseQuads mapQuads;
constinit PauseQuads otherMapQuads;
// Whether the built map's quads are placed, and whether its tabs and BACK went off the screen.
constinit bool mapPlaced = false;
constinit bool mapHidden = false;

bool pauseScreenOpen() {
  return guest::read<int32_t>(kItemMenuState) != kMenuScreenClosed ||
         guest::read<int32_t>(kGearMenuState) != kMenuScreenClosed ||
         guest::read<int32_t>(kMapMenuState) != kMenuScreenClosed;
}

// Where an open pause screen draws what `asked` hit-tests, or `asked` itself. Both map layouts
// and every screen's BACK are at the same places.
Rect drawnRect(const Rect &asked) {
  if (!pauseScreenOpen()) {
    return asked;
  }
  Box drawn{};
  if (asked.x == kPauseBackTouchX && asked.width == kPauseBackTouchWidth &&
      asked.height == kPauseBackTouchHeight) {
    drawn = itemQuads.back();
  } else if (!itemQuads.tab(asked, drawn) && !gearQuads.tab(asked, drawn) &&
             !mapQuads.tab(asked, drawn)) {
    return asked;
  }
  // The part on the touch screen; the app touches its edge for a press beside it.
  const float left = drawn.x > 0.0F ? drawn.x : 0.0F;
  const float right = drawn.x + drawn.width > 0.0F ? drawn.x + drawn.width : 0.0F;
  return {static_cast<int32_t>(left), static_cast<int32_t>(drawn.y),
          static_cast<int32_t>(right - left), static_cast<int32_t>(drawn.height)};
}

float tableValue(uintptr_t table, uint32_t quad, uint32_t axis) {
  return guest::read<float>(table + (quad * 2 + axis) * sizeof(float));
}

// The Map tab's cell a texel lower and shorter: its top row took in the Gear tab's art just above
// it in the sheet, a thin line over the tab that the tabs' bar hid.
void trimMapTabCell(uintptr_t batch) {
  const uint32_t quad = kItemMenuQuadTabs + kMapTab;
  const float corner[] = {tableValue(kItemMenuQuadUvs, quad, 0),
                          tableValue(kItemMenuQuadUvs, quad, 1) + 1.0F};
  const float size[] = {tableValue(kItemMenuQuadUvSizes, quad, 0),
                        tableValue(kItemMenuQuadUvSizes, quad, 1) - 1.0F};
  guest::function<SetUvsFn>(kQuadBatchSetUvs)(reinterpret_cast<void *>(batch), corner, size, 1,
                                              static_cast<int32_t>(quad));
}

template <typename T> T itemMenuField(uint32_t offset) {
  return guest::read<T>(kItemMenu + offset);
}

void draw(uint32_t function, uint32_t field) {
  guest::function<DrawFn>(function)(itemMenuField<void *>(field));
}

void drawModel(uintptr_t model) {
  guest::function<DrawFn>(
      guest::read<uintptr_t>(guest::read<uintptr_t>(model) + kModelDrawSlot * sizeof(uint32_t)))(
      reinterpret_cast<void *>(model));
}

} // namespace

void drawItemMenu() {
  if (guest::read<int32_t>(kItemMenuState) == kMenuScreenClosed || drawItemsTab()) {
    return;
  }
  drawInventoryScreen();
  drawModel(itemMenuField<uintptr_t>(kItemMenuDrawn));
  if (itemMenuField<int32_t>(kItemMenuCloseTimer) != 0) {
    return;
  }
  const auto delay = itemMenuField<int32_t>(kItemMenuItemsDelay);
  if (delay == 0) {
    draw(kHudItemButtonsDraw, kItemMenuItems);
  } else if (delay > 0) {
    guest::write<int32_t>(reinterpret_cast<void *>(kItemMenu), kItemMenuItemsDelay, delay - 1);
  }
  draw(kMenuPartDraw, kItemMenuCursor);
  draw(kMenuPartDraw, kItemMenuTargetCursor);
  draw(kMenuPartDraw, kItemMenuButtonLetters);
  draw(kItemMenuDrawUnk4C, kItemMenuUnk4C);
  drawSlotColumn();
  draw(kHudItemButtonsDraw, kItemMenuUnk40);
  draw(kHudItemButtonsDraw, kItemMenuHeld);
  draw(kHudItemButtonsDraw, kItemMenuUnk48);
  for (uint32_t flag = 1; flag < kItemMenuDrawFlagCount; ++flag) {
    if (guest::read<int32_t>(kItemMenuDrawFlags + flag * sizeof(int32_t)) == 1) {
      draw(kMenuPartDraw, kItemMenuUnk2C);
      break;
    }
  }
  if (itemMenuField<int32_t>(kItemMenuStateStep) >= 2) {
    draw(kMenuPartDraw, kItemMenuUnk28);
  }
  drawScreenPrompts(PauseScreen::Items);
}

PauseTabs pauseTabs(PauseScreen screen) {
  const PauseQuads &quads = screen == PauseScreen::Items  ? itemQuads
                            : screen == PauseScreen::Gear ? gearQuads
                                                          : mapQuads;
  PauseTabs drawn;
  for (uint32_t index = 0; index < PauseQuads::kTabs; ++index) {
    drawn.tabs[index] = quads.face(index);
  }
  drawn.back = quads.back();
  return drawn;
}

void initItemMenu() {
  itemMenuGame();
  const auto batch = guest::read<uintptr_t>(kItemMenu + kItemMenuQuads);
  const QuadTables tables{kItemMenuQuadPositions, kItemMenuQuadSizes};
  trimMapTabCell(batch);
  itemQuads.build(batch, {tables, kItemMenuQuadTabs, kItemMenuQuadTabFrames, kItemMenuQuadTabBar,
                          kItemMenuQuadBack, kItemMenuQuadBackLit, kBackLitQuads});
  shiftQuads(batch, tables, {kItemMenuQuadPanel, kPanelQuads}, kOffScreen);
  shiftQuads(batch, tables, {kItemMenuQuadColumn, kColumnQuads}, kOffScreen);
  buildInventoryScreen();
  buildSlotColumn();
  buildPauseMenu();
}

void initGearMenu() {
  gearMenuGame();
  gearQuads.build(guest::read<uintptr_t>(kGearMenu + kGearMenuQuads),
                  {{kGearMenuQuadPositions, kGearMenuQuadSizes},
                   kGearMenuQuadTabs,
                   kGearMenuQuadTabFrames,
                   kGearMenuQuadTabBar,
                   kGearMenuQuadBack,
                   kGearMenuQuadBackLit,
                   kBackLitQuads});
}

void placeMapMenu() {
  // The single-screen menus' Map tab has the header's tabs and B for the map's own.
  const bool hidden = singleScreenMenus();
  if (mapPlaced && hidden == mapHidden) {
    return;
  }
  mapPlaced = true;
  mapHidden = hidden;
  mapQuads.build(guest::read<uintptr_t>(kMapMenu + kMapMenuQuads),
                 {{kMapMenuQuadPositions, kMapMenuQuadSizes},
                  kMapMenuQuadTabs,
                  kMapMenuQuadTabFrames,
                  kMapMenuQuadTabBar,
                  kMapMenuQuadBack,
                  kMapMenuQuadBackLit,
                  kMapBackLitQuads},
                 hidden);
  otherMapQuads.build(guest::read<uintptr_t>(kMapMenu + kMapMenuOtherQuads),
                      {{kMapMenuOtherQuadPositions, kMapMenuOtherQuadSizes},
                       kMapMenuOtherQuadTabs,
                       kMapMenuOtherQuadTabFrames,
                       kMapMenuOtherQuadTabBar,
                       kMapMenuOtherQuadBack,
                       kMapMenuOtherQuadBackLit,
                       kBackLitQuads},
                      hidden);
}

void initMapMenu() {
  mapMenuGame();
  mapPlaced = false;
  placeMapMenu();
}

void initSaveMenu() {
  saveMenuGame();
  const auto batch = guest::read<uintptr_t>(kSaveMenu + kSaveMenuQuads);
  const QuadTables tables{kSaveMenuQuadPositions, kSaveMenuQuadSizes};
  shiftQuads(batch, tables, {kSaveMenuQuadBack, kBackQuads}, kCorneredBack);
  shiftQuads(batch, tables, {kSaveMenuQuadBackLit, kBackLitQuads}, kCorneredBack);
}

// NOLINTNEXTLINE(bugprone-easily-swappable-parameters): Touch_InRect's own arguments.
int touchInRect(int x, int y, int width, int height, int phase) {
  if (menuTakesTouch()) {
    return 0;
  }
  if (phase >= 0 && phase < static_cast<int>(sizeof(kPhaseFlags) / sizeof(kPhaseFlags[0])) &&
      guest::read<uint16_t>(kTouch + kPhaseFlags[phase]) == 0) {
    return 0;
  }
  const Rect rect = drawnRect({x, y, width, height});
  const auto left = static_cast<uint32_t>(rect.x);
  const auto top = static_cast<uint32_t>(rect.y);
  auto [touchX, touchY] = ocarinaPagePoint(
      {guest::read<uint16_t>(kTouch + kTouchX), guest::read<uint16_t>(kTouch + kTouchY)});
  // The Map tab draws the map smaller: a touch on it is where it would be at the game's size.
  if (float scale = 1.0F, aboutX = 0.0F, aboutY = 0.0F; mapTabScale(scale, aboutX, aboutY)) {
    const float atX = aboutX + (static_cast<float>(touchX) - aboutX) / scale;
    const float atY = aboutY + (static_cast<float>(touchY) - aboutY) / scale;
    touchX = atX > 0.0F ? static_cast<uint32_t>(atX) : 0;
    touchY = atY > 0.0F ? static_cast<uint32_t>(atY) : 0;
  }
  return static_cast<int>(touchX >= left && left + static_cast<uint32_t>(rect.width) >= touchX &&
                          touchY >= top && top + static_cast<uint32_t>(rect.height) >= touchY);
}

} // namespace z3dmods::oot3d
