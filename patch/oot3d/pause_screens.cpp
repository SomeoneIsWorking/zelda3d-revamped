// The pause screens our way (pause_quads.hpp). Each screen's builder is overridden: the game's
// own runs (hooks.s, the builder's first instruction and a branch back into it), then its quads
// are placed ours: BACK in the view's corner, the tabs' bar off the screen, the tabs along the
// bottom moved right of BACK, and on the item screen the panel and the button column off the screen
// for ours. Touch_InRect is ours too, so that while one of them is open BACK and the tabs answer
// where we draw them; the rest of it is the game's: the stylus's point inside the rect, edges in,
// once its flag for the phase is up.
#include "pause_screens.hpp"

#include "../common/guest.hpp"
#include "hud_buttons.hpp"
#include "inventory_screen.hpp"
#include "menu_quads.hpp"
#include "ocarina_pages.hpp"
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
// The overworld map screen's quads: the map's picture, and the area name's box, an end, a one
// texel middle stretched between them and the end mirrored.
inline constexpr uint32_t kMapPicture = 0;
inline constexpr float kClearPoint[2] = {412.0F, 8.0F};
inline constexpr uint32_t kNameBoxLeft = 12;
inline constexpr uint32_t kNameBoxRight = 14;
// All of the box, with the name and the marks in it, 128 by 40 with its lower right corner at
// (316, 192); on the single-screen Map tab smaller and higher, inside the part of the map shown and
// under Kokiri Forest's frame.
inline constexpr QuadRange kNameBox{12, 6};
inline constexpr QuadPlacing kNameBoxPlaced{316.0F, 192.0F, 0.8F, -18.0F};
inline constexpr QuadPlacing kNameBoxGame{316.0F, 192.0F, 1.0F, 0.0F};
// The box's end in menu_map_parts01.ctxb, half a texel short of its joined side: drawn at more than
// the 3DS's size, its last column took in the next texel, a light line at each join (issue 0060).
inline constexpr float kNameBoxEnd[2] = {344.0F, 168.0F};
inline constexpr float kNameBoxEndSize[2] = {7.5F, 40.0F};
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
constinit CorneredBack saveBack;
// Whether the built map's quads are placed, and whether its tabs and BACK went off the screen.
constinit bool mapPlaced = false;
constinit bool mapHidden = false;

bool pauseScreenOpen() {
  return guest::read<int32_t>(kItemMenuState) != kMenuScreenClosed ||
         guest::read<int32_t>(kGearMenuState) != kMenuScreenClosed ||
         guest::read<int32_t>(kMapMenuState) != kMenuScreenClosed;
}

// Whether an open pause screen draws what `asked` hit-tests in a place of ours, and then where, in
// `drawn`. Both map layouts and every screen's BACK are at the same places.
bool drawnElsewhere(const Rect &asked, Box &drawn) {
  if (!pauseScreenOpen()) {
    return false;
  }
  if (asked.x == kPauseBackTouchX && asked.width == kPauseBackTouchWidth &&
      asked.height == kPauseBackTouchHeight) {
    drawn = itemQuads.back();
    return true;
  }
  return itemQuads.tab(asked, drawn) || gearQuads.tab(asked, drawn) || mapQuads.tab(asked, drawn);
}

bool on(const Box &box, const PagePoint &at) {
  return at.x >= box.x && at.x <= box.x + box.width && at.y >= box.y && at.y <= box.y + box.height;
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
  itemQuads.follow(guest::read<uintptr_t>(kItemMenu + kItemMenuQuads));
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
  shiftQuads(batch, tables, {kItemMenuQuadPanel, kPanelQuads}, {kOffScreen, 0.0F});
  shiftQuads(batch, tables, {kItemMenuQuadColumn, kColumnQuads}, {kOffScreen, 0.0F});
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

void followGearQuads() {
  gearQuads.follow(guest::read<uintptr_t>(kGearMenu + kGearMenuQuads));
}

void followSaveBack() {
  saveBack.follow(guest::read<uintptr_t>(kSaveMenu + kSaveMenuQuads));
}

void placeMapMenu() {
  // The single-screen menus' Map tab has the header's tabs and B for the map's own.
  const bool hidden = singleScreenMenus();
  if (mapPlaced && hidden == mapHidden) {
    mapQuads.follow(guest::read<uintptr_t>(kMapMenu + kMapMenuQuads));
    otherMapQuads.follow(guest::read<uintptr_t>(kMapMenu + kMapMenuOtherQuads));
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
  // The single-screen menus draw the map's picture themselves (map_sheet.hpp), so the game's shows
  // a clear point of the sheet.
  constexpr float kNothing[] = {0.0F, 0.0F};
  constexpr float kWholeMap[] = {320.0F, 240.0F};
  guest::function<SetUvsFn>(kQuadBatchSetUvs)(guest::read<void *>(kMapMenu + kMapMenuQuads),
                                              hidden ? kClearPoint : kNothing,
                                              hidden ? kNothing : kWholeMap, 1, kMapPicture);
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

// The game puts these quads' places across back as the map opens, so they are set as it is drawn.
void placeMapNameBox() {
  placeQuads(guest::read<uintptr_t>(kMapMenu + kMapMenuQuads),
             {kMapMenuQuadPositions, kMapMenuQuadSizes}, kNameBox,
             singleScreenMenus() ? kNameBoxPlaced : kNameBoxGame);
}

void initMapMenu() {
  mapMenuGame();
  void *batch = guest::read<void *>(kMapMenu + kMapMenuQuads);
  const float mirrored[] = {kNameBoxEnd[0] + kNameBoxEndSize[0], kNameBoxEnd[1]};
  const float mirroredSize[] = {-kNameBoxEndSize[0], kNameBoxEndSize[1]};
  const auto setUvs = guest::function<SetUvsFn>(kQuadBatchSetUvs);
  setUvs(batch, kNameBoxEnd, kNameBoxEndSize, 1, kNameBoxLeft);
  setUvs(batch, mirrored, mirroredSize, 1, kNameBoxRight);
  mapPlaced = false;
  placeMapMenu();
}

void initSaveMenu() {
  saveMenuGame();
  const auto batch = guest::read<uintptr_t>(kSaveMenu + kSaveMenuQuads);
  const QuadTables tables{kSaveMenuQuadPositions, kSaveMenuQuadSizes};
  saveBack.build(batch, tables,
                 {{kSaveMenuQuadBack, kBackQuads}, {kSaveMenuQuadBackLit, kBackLitQuads}});
}

// NOLINTNEXTLINE(bugprone-easily-swappable-parameters): Touch_InRect's own arguments.
int touchInRect(int x, int y, int width, int height, int phase) {
  if (menuTakesTouch()) {
    return 0;
  }
  // A page of the ocarina turns when the stylus is lifted from its button, the only place asked
  // about then: a turn asked for by the pad has it lifted.
  if (ocarinaPageTurns()) {
    return 1;
  }
  if (hudButtonAnswers({x, y, width, height}, phase)) {
    return 1;
  }
  if (phase >= 0 && phase < static_cast<int>(sizeof(kPhaseFlags) / sizeof(kPhaseFlags[0])) &&
      guest::read<uint16_t>(kTouch + kPhaseFlags[phase]) == 0) {
    return 0;
  }
  const StylusPoint stylus{guest::read<uint16_t>(kTouch + kTouchX),
                           guest::read<uint16_t>(kTouch + kTouchY)};
  if (Box drawn{}; drawnElsewhere({x, y, width, height}, drawn)) {
    return static_cast<int>(on(drawn, pressedAt(stylus)));
  }
  const auto left = static_cast<uint32_t>(x);
  const auto top = static_cast<uint32_t>(y);
  auto [touchX, touchY] = ocarinaPagePoint(stylus);
  // The Map tab scales the map: a touch on it is where it would be at the game's size.
  if (ScreenScale placing; mapTabScale(placing)) {
    const float atX = placing.undoX(static_cast<float>(touchX));
    const float atY = placing.undoY(static_cast<float>(touchY));
    touchX = atX > 0.0F ? static_cast<uint32_t>(atX) : 0;
    touchY = atY > 0.0F ? static_cast<uint32_t>(atY) : 0;
  }
  return static_cast<int>(touchX >= left && left + static_cast<uint32_t>(width) >= touchX &&
                          touchY >= top && top + static_cast<uint32_t>(height) >= touchY);
}

} // namespace z3dmods::oot3d
