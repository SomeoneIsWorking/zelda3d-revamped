// The single-screen menus' frame and tabs, as MM3D's mockups draw them (docs/plans/
// single-screen-menu-mockups.md): the atlas's chrome under the header's tabs and the footer's
// prompts, over the game's own pause screens, which keep running underneath. The item screen is
// the Items tab, the gear screen the Gear, Quest and Songs tabs, the map screen the Map tab drawn
// by the game under our header. The game's screens already step to one another on L and R (decomp
// docs/pause.md): Items, Gear, Map and round again; we take the steps between the gear screen's
// tabs, and the ones that would wrap past either end.
#include "pause_menu.hpp"

#include "../common/guest.hpp"
#include "../common/menu_frame.hpp"
#include "../common/view.hpp"
#include "bow_arrows.hpp"
#include "game.hpp"
#include "item_grid.hpp"
#include "item_menu_nodes.hpp"
#include "map_sheet.hpp"
#include "menu_layout.hpp"
#include "options.hpp"
#include "pause_screens.hpp"
#include "play_update.hpp"
#include "prompts.hpp"
#include "room_menu.hpp"
#include "slot_link.hpp"
#include "stylus.hpp"
#include "symbols.hpp"

namespace z3dmods::oot3d {

// The game's updates and draws, from hooks.s.
void itemMenuUpdateGame(void *menus);
void gearMenuUpdateGame();
void mapMenuUpdateGame(void *menus);
void gearMenuDrawGame();
void mapMenuDrawGame();
void saveMenuDrawGame();
void setMenuModelGame(int32_t model);
bool openMenuTextGame(void *manager, uint32_t text, int32_t shown);

namespace {

using PadFn = uint32_t (*)();
using TouchPointFn = void (*)(uint16_t *x, uint16_t *y, uint8_t *down);

// Between the map and the header's rule above it, and a dungeon's and the panel's foot.
inline constexpr float kMapGap = 2.0F;
// options.toml's menu_layout choices, in order.
inline constexpr uint8_t kSingleScreen = 1;
// The screens' state words while they close (decomp docs/pause.md "Their state"; read each tick:
// the item screen's opening 13 13 13 13 1 2 while the top screen dims and closing 14 14 14 14 0,
// run st1; the gear and map screens' closing 10 10 10 10 0, runs mst and gst).
inline constexpr int32_t kItemMenuClosing = 14;
inline constexpr int32_t kGearMapMenuClosing = 10;
// The menus' presence a tick: in and out within the game's four ticks of opening and closing.
inline constexpr float kPresenceStep = 0.25F;
// The slots' paper, of the plate's stone before the room.
inline constexpr Tint kRoomSlotTint = {0.52F, 0.58F, 0.8F};
// The room rises slower, to be seen rising.
inline constexpr float kRoomRiseStep = 0.125F;
// GearMenu.state while the screen is up and takes the pad.
inline constexpr int32_t kGearMenuUp = 2;
inline constexpr int32_t kTabText[kMenuTabCount] = {
    kMenuTextTabItems, kMenuTextTabGear, kMenuTextTabQuest, kMenuTextTabSongs, kMenuTextTabMap};
inline constexpr float kTabTextSize = 13.0F;
// Between a tab's edge and its words, at the least.
inline constexpr float kTabTextMargin = 3.0F;
inline constexpr float kHeaderMiddle = 16.0F;
// The buttons that step between the tabs, either side of them: L's middle and R's past the last.
inline constexpr float kStepLMiddle = 13.0F;
inline constexpr float kStepRGap = 4.0F;
inline constexpr float kStepIcon = 14.0F;
inline constexpr float kTopHeight = 240.0F;
// The footer: the hint at the left, the prompts' glyphs and words from the right.
inline constexpr float kFooterMiddle = 227.0F;
inline constexpr float kFooterTextSize = 12.0F;
inline constexpr float kFooterRight = 386.0F;
inline constexpr float kHintLeft = 14.0F;
inline constexpr float kHintSize = 11.0F;
inline constexpr float kPromptIcon = 13.0F;
inline constexpr float kPromptTop = kFooterMiddle - kPromptIcon / 2.0F;
inline constexpr float kPromptWordsGap = 3.0F;
inline constexpr float kPromptGap = 10.0F;
// The slots' label above the bar, and each slot's item over its circle.
inline constexpr float kSlotsLabelSize = 10.0F;
inline constexpr float kSlotsLabelMiddle = 5.0F;
inline constexpr float kSlotsTop = 12.0F;
inline constexpr float kSlotItemX = 10.0F;
inline constexpr float kSlotItemY = 7.5F;
inline constexpr float kSlotItemSize = 13.0F;
inline constexpr uint32_t kPadDirections = kButtonUp | kButtonDown | kButtonLeft | kButtonRight;
// slot_items.cpp's songs: Minuet first; the item of song n is kItemSongMinuet + n.
inline constexpr int32_t kSongs = 12;
// How long the footer says Saved once the write is done, two seconds of 30 ticks, and Saving at
// least, so a quick write still shows it.
inline constexpr int32_t kSavedTicks = 60;
inline constexpr int32_t kSavingTicks = 15;
// The Save prompt's dark ground while it says Saving or Saved: this far round its glyph and words.
inline constexpr float kSaveGroundX = 3.0F;
inline constexpr float kSaveGroundY = 2.0F;
// The footer's prompts: the frame's Save first, then the tab's.
inline constexpr size_t kFooterPromptsMost = kMenuPromptsMost + 1;

constinit MenuCanvas canvas;
constinit MapSheet mapSheet;

// The gear screen's tab: Gear from Items, Songs from the Map, else the last shown.
struct TabState {
  MenuTab gear = MenuTab::Gear;
};
constinit TabState tabs;

// The pause screen whose update runs the single-screen menus' frame: the first one up.
enum class Host : uint8_t { None, Items, Gear, Map };

Host hostUp() {
  if (guest::read<int32_t>(kItemMenuState) != kMenuScreenClosed) {
    return Host::Items;
  }
  if (guest::read<int32_t>(kGearMenuState) != kMenuScreenClosed) {
    return Host::Gear;
  }
  if (guest::read<int32_t>(kMapMenuState) != kMenuScreenClosed) {
    return Host::Map;
  }
  return Host::None;
}

MenuTab tabOf(Host host) {
  return host == Host::Items ? MenuTab::Items : host == Host::Map ? MenuTab::Map : tabs.gear;
}

// The mouse's clicks and what they ask: buttons for the screen's update this frame, a tab to go to,
// slots to assign and slots to press in play.
struct MenuInput {
  bool held = false;
  PagePoint at{};
  uint32_t give = 0;
  int8_t goTo = -1;
  uint32_t slotClicks = 0;
  uint32_t slotPresses = 0;
};
constinit MenuInput input;

// The menus' Save: asked for (START or a click on its prompt), the write queued, and the ticks
// the footer still says Saved.
struct MenuSave {
  bool asked = false;
  bool writing = false;
  int32_t savingTicks = 0;
  int32_t savedTicks = 0;
};
constinit MenuSave menuSave;

// The footer's prompts and the slots as last drawn, which a click reads.
struct Shown {
  MenuPrompt prompts[kFooterPromptsMost]{};
  float lefts[kFooterPromptsMost] = {};
  float rights[kFooterPromptsMost] = {};
  size_t count = 0;
  // Their glyphs' top and their words' size: the footer's, or the Map tab's Save in the header.
  float top = 0.0F;
  float size = 0.0F;
  float slotsX = 0.0F;
  float slotsY = 0.0F;
  bool slots = false;
};
constinit Shown shown;

// The room of the N64 game's pages (room_menu.hpp).
constinit PauseRoom room;
// options.toml's menu_room choices, in order.
inline constexpr uint8_t kRoomStyle = 1;
// What stands before the room, under it and over it: the prompts' middle, and the slots in one row.
inline constexpr float kRoomFooterMiddle = 230.0F;
inline constexpr float kRoomSlotsTop = 3.0F;

RoomPage pageOf(Host host) {
  return host == Host::Items           ? RoomPage::Items
         : host == Host::Map           ? RoomPage::Map
         : tabs.gear == MenuTab::Quest ? RoomPage::Quest
                                       : RoomPage::Equipment;
}

Host hostOf(RoomPage page) {
  return page == RoomPage::Items ? Host::Items : page == RoomPage::Map ? Host::Map : Host::Gear;
}

// Turns the room by a page. Its pages go round as the game's screens step the other way (Items,
// Map, Gear), and Quest Status and Equipment are both the gear screen's.
void turnRoom(bool right) {
  const RoomPage from = room.page();
  room.turn(right);
  const RoomPage to = room.page();
  if (hostOf(to) == Host::Gear) {
    tabs.gear = to == RoomPage::Quest ? MenuTab::Quest : MenuTab::Gear;
  }
  if (hostOf(from) != hostOf(to)) {
    input.give |= right ? kButtonL : kButtonR;
  } else {
    playMenuSound(kSfxMenuCursor);
  }
  dropRoomSong();
}

uint32_t padPressed() {
  return guest::function<PadFn>(kPadPressed)();
}

uint32_t padRepeated() {
  return guest::function<PadFn>(kPadRepeated)();
}

// The buttons taken from the menus' pad this frame, before the screen's update reads it.
void swallow(uint32_t buttons) {
  constexpr uint32_t kFields[] = {kMenuPadPressed, kMenuPadPressedFirst, kMenuPadRepeated,
                                  kMenuPadRepeatedFirst};
  for (const uint32_t field : kFields) {
    auto *word = reinterpret_cast<volatile uint32_t *>(kMenuPad + field);
    *word &= ~buttons;
  }
}

// Buttons added to the menus' pad this frame, in the word Pad_Pressed reads.
void give(uint32_t buttons) {
  auto *first = reinterpret_cast<volatile uint32_t *>(kMenuPad + kMenuPadPressedFirst);
  auto *second = reinterpret_cast<volatile uint32_t *>(kMenuPad + kMenuPadPressed);
  if (*first != 0) {
    *first |= buttons;
  } else {
    *second |= buttons;
  }
}

MenuSlotPlace slotPlace(float x, float y, uint32_t slot);
uint32_t slotsShown();

float stepRLeft() {
  return kMenuTabLeft + kMenuTabPitch * static_cast<float>(kMenuTabCount - 1) + kMenuTabWidth +
         kStepRGap;
}

// A press of the mouse at (x, y), top-screen pixels: a tab, a prompt, a slot or the tab's parts.
// A click on a prompt: Save asked for, or its button given.
bool clickPrompt(float x, float y) {
  if (y < shown.top || y >= shown.top + kPromptIcon) {
    return false;
  }
  for (size_t i = 0; i < shown.count; ++i) {
    if (x < shown.lefts[i] || x >= shown.rights[i]) {
      continue;
    }
    // Save is ours: the screens are not given its START.
    if (shown.prompts[i].button == kButtonStart) {
      menuSave.asked = true;
    } else {
      input.give |= shown.prompts[i].button;
    }
    return true;
  }
  return false;
}

// A click on the slots as last drawn.
bool clickSlot(float x, float y) {
  for (uint32_t slot = 0; shown.slots && slot < slotsShown(); ++slot) {
    const MenuSlotPlace place = slotPlace(shown.slotsX, shown.slotsY, slot);
    if (x >= place.left && x < place.left + kMenuSlotPitch && y >= place.top &&
        y < place.top + kMenuSlotRowPitch) {
      input.slotClicks |= 1U << slot;
      return true;
    }
  }
  return false;
}

// A click on the room: the plates that turn it, a slot, or a place on the page before the eye.
void clickRoom(float x, float y) {
  if (const int way = roomPointerAt(x, y); way != 0) {
    turnRoom(way > 0);
    return;
  }
  if (clickSlot(x, y)) {
    return;
  }
  const RoomPoint at = PauseRoom::onPage(x, y);
  input.give |= clickRoomPage(room.page(), at.x, at.y);
}

void click(Host host, float x, float y) {
  if (clickPrompt(x, y)) {
    return;
  }
  if (roomMenus()) {
    clickRoom(x, y);
    return;
  }
  if (y >= kMenuTabTop && y < kMenuTabTop + kAtlasTabOn.height && x >= kMenuTabLeft) {
    const auto tab = static_cast<size_t>((x - kMenuTabLeft) / kMenuTabPitch);
    const float left = kMenuTabLeft + kMenuTabPitch * static_cast<float>(tab);
    if (tab < kMenuTabCount && x < left + kAtlasTabOn.width) {
      input.goTo = static_cast<int8_t>(tab);
    }
    return;
  }
  // Below its header the map takes its own clicks.
  if (host == Host::Map || y >= kPromptTop) {
    return;
  }
  if (clickSlot(x, y)) {
    return;
  }
  input.give |= clickTab(tabOf(host), x, y);
}

// One step a frame towards the tab a click asked for, on the screens' own L and R.
void steer(Host host) {
  if (input.goTo < 0) {
    return;
  }
  const auto goal = static_cast<MenuTab>(input.goTo);
  if (goal == tabOf(host)) {
    input.goTo = -1;
    return;
  }
  if (host == Host::Items) {
    input.give |= kButtonR;
  } else if (host == Host::Map) {
    input.give |= kButtonL;
  } else if (goal == MenuTab::Items) {
    tabs.gear = MenuTab::Gear;
    input.give |= kButtonL;
  } else if (goal == MenuTab::Map) {
    tabs.gear = MenuTab::Songs;
    input.give |= kButtonR;
  } else {
    tabs.gear = goal;
    input.goTo = -1;
    playMenuSound(kSfxMenuCursor);
  }
}

// Before the update of the screen up: the mouse read once a frame, and what it asked given.
void frame(Host host) {
  if (hostUp() != host) {
    return;
  }
  uint16_t x = 0;
  uint16_t y = 0;
  uint8_t down = 0;
  guest::function<TouchPointFn>(kTouchPointGet)(&x, &y, &down);
  // A click acts as the stylus lifts, where it went down: the gear screen reads its pad only
  // while the stylus is up (GearMenu_Update, 0x424300), so a press given while down is lost.
  if (down != 0 && !input.held) {
    input.at = pressedAt({guest::read<uint16_t>(kTouchPoint + kTouchPointX),
                          guest::read<uint16_t>(kTouchPoint + kTouchPointY)});
  } else if (down == 0 && input.held && !(roomMenus() && room.turning())) {
    click(host, input.at.x + kWideMargin, input.at.y);
  }
  input.held = down != 0;
  steer(host);
  if (roomMenus()) {
    constexpr uint32_t kAll = ~0U;
    const uint32_t pressed = padPressed();
    swallow(room.turning() ? kAll : kButtonL | kButtonR);
    if (!room.turning() && (pressed & (kButtonL | kButtonR)) != 0) {
      turnRoom((pressed & kButtonR) != 0);
    }
  }
  if (input.give != 0) {
    give(input.give);
    input.give = 0;
  }
}

float screenAlpha(uintptr_t menu, uint32_t quadsField, uint32_t quad) {
  return quadAlpha(guest::read<uintptr_t>(menu + quadsField), quad);
}

constexpr MenuFrameArt<AtlasPiece> kFrameArt = {&kAtlasDark,
                                                {{&kAtlasPanelTl, &kAtlasPanelT, &kAtlasPanelTr},
                                                 {&kAtlasPanelL, &kAtlasPanelC, &kAtlasPanelR},
                                                 {&kAtlasPanelBl, &kAtlasPanelB, &kAtlasPanelBr}},
                                                &kAtlasRule,
                                                kMenuPanelInset,
                                                kMenuPanelCorner,
                                                kMenuRuleLeft,
                                                kMenuRuleRight,
                                                kMenuHeaderRule,
                                                kMenuFooterRule,
                                                kTopWidth,
                                                kTopHeight};

// The frame from the screen's top down to `bottom`: the backdrop, the paper panel nine-sliced (its
// foot drawn where `closed`, else running on past `bottom`), the header's rule and, closed and
// `footer`, the footer's.
void drawFrame(float bottom, bool closed, bool footer = true) {
  drawMenuFrame(canvas, kFrameArt, bottom, closed, footer, {view().marginX(), view().marginY()});
}

// The backdrop from `top` down to `bottom` at both sides, from the view's edges to the panel's,
// over what the map's clouds cover of it.
void drawDarkSides(float top, float bottom) {
  const float width = view().marginX() + kMenuPanelInset;
  canvas.piece(kAtlasDark, -view().marginX(), top, width, bottom - top);
  canvas.piece(kAtlasDark, kTopWidth - kMenuPanelInset, top, width, bottom - top);
}

// And past the canvas's foot, where the view goes on.
void drawDarkFoot() {
  if (view().marginY() > 0.0F) {
    canvas.piece(kAtlasDark, -view().marginX(), kTopHeight, view().width, view().marginY());
  }
}

// The frame's columns left of `left` and right of `right`, drawn again over what was drawn since
// (the Map tab's map, whose clouds reach past its own edges): the backdrop, the panel's slices and
// the header's rule.
void drawFrameSides(float left, float right) {
  const float corner = kMenuPanelInset + kMenuPanelCorner;
  const float panelRight = kTopWidth - kMenuPanelInset;
  const float foot = kTopHeight - kMenuPanelInset;
  const float ys[] = {kMenuPanelInset, kMenuPanelInset + kMenuPanelCorner, foot - kMenuPanelCorner,
                      foot};
  // A side is the panel's edge column and as much of its middle one.
  struct Column {
    size_t slice;
    float left;
    float right;
  };
  const Column columns[] = {{0, kMenuPanelInset, corner},
                            {1, corner, left},
                            {1, right, panelRight - kMenuPanelCorner},
                            {2, panelRight - kMenuPanelCorner, panelRight}};
  drawDarkSides(-view().marginY(), kTopHeight + view().marginY());
  for (const Column &column : columns) {
    for (size_t row = 0; row < 3; ++row) {
      canvas.piece(*kFrameArt.slices[row][column.slice], column.left, ys[row],
                   column.right - column.left, ys[row + 1] - ys[row]);
    }
  }
  const float ruleTop = kMenuHeaderRule - 0.5F;
  canvas.piece(kAtlasRule, kMenuRuleLeft, ruleTop, left - kMenuRuleLeft, 1.0F);
  canvas.piece(kAtlasRule, right, ruleTop, kMenuRuleRight - right, 1.0F);
}

// The frame round the overworld's map, drawn again over the clouds that reach past the part of the
// map shown: the backdrop's top, the panel's edges and the paper up to the map, and the header's
// rule. The panel's lower corners are clear of them.
void drawFrameRoundMap() {
  const float corner = kMenuPanelInset + kMenuPanelCorner;
  const float panelRight = kTopWidth - kMenuPanelInset;
  const float mapTop = kMenuHeaderRule + kMapGap;
  const float xs[] = {kMenuPanelInset, corner, panelRight - kMenuPanelCorner, panelRight};
  canvas.piece(kAtlasDark, -view().marginX(), -view().marginY(), view().width,
               view().marginY() + kMenuPanelInset);
  for (size_t column = 0; column < 3; ++column) {
    canvas.piece(*kFrameArt.slices[0][column], xs[column], kMenuPanelInset,
                 xs[column + 1] - xs[column], kMenuPanelCorner);
    canvas.piece(*kFrameArt.slices[1][column], xs[column], corner, xs[column + 1] - xs[column],
                 mapTop - corner);
  }
  // Beside the map: each edge slice's outer part, as wide as the paper left there.
  const float side = kMenuRuleLeft - kMenuPanelInset;
  const float share = side / kMenuPanelCorner;
  const float height = kTopHeight - corner - mapTop;
  AtlasPiece edge = *kFrameArt.slices[1][0];
  edge.uWidth *= share;
  canvas.piece(edge, kMenuPanelInset, mapTop, side, height);
  edge = *kFrameArt.slices[1][2];
  edge.u += edge.uWidth * (1.0F - share);
  edge.uWidth *= share;
  canvas.piece(edge, kMenuRuleRight, mapTop, side, height);
  drawDarkSides(mapTop, kTopHeight);
  drawDarkFoot();
  canvas.piece(kAtlasRule, kMenuRuleLeft, kMenuHeaderRule - 0.5F, kMenuRuleRight - kMenuRuleLeft,
               1.0F);
}

// The header's tabs, `selected` lit, and the buttons that step between them either side; the
// tabs' words go after, with the canvas's other words.
void drawHeaderPieces(MenuTab selected) {
  for (size_t i = 0; i < kMenuTabCount; ++i) {
    canvas.piece(i == static_cast<size_t>(selected) ? kAtlasTabOn : kAtlasTabOff,
                 kMenuTabLeft + kMenuTabPitch * static_cast<float>(i), kMenuTabTop);
  }
  canvas.icon(kIconMenuL, kStepLMiddle - kStepIcon / 2.0F, kHeaderMiddle - kStepIcon / 2.0F,
              kStepIcon);
  canvas.icon(kIconMenuR, stepRLeft(), kHeaderMiddle - kStepIcon / 2.0F, kStepIcon);
}

// The device's button over the B in BACK's art, whose word starts this far above its plate.
void drawBackGlyph(const Box &back) {
  constexpr float kWordAbove = 2.0F;
  canvas.icon(kIconBack, back.x + kWideMargin + kBackButtonX - kBackButton / 2.0F,
              back.y - kWordAbove + kBackButtonY - kBackButton / 2.0F, kBackButton);
}

bool keyboardInUse() {
  return deviceInUse() == HostDevice::Keyboard;
}

// The size `message` is drawn at to stay in `room`: `size` where it fits.
float sizeIn(float room, int32_t message, float size) {
  const float width = canvas.width(message, size);
  return width > room ? size * room / width : size;
}

void drawHeaderText(MenuTab selected) {
  for (size_t i = 0; i < kMenuTabCount; ++i) {
    const float left = kMenuTabLeft + kMenuTabPitch * static_cast<float>(i);
    canvas.text(kTabText[i], left + kAtlasTabOn.width / 2.0F, kHeaderMiddle, Align::Centre,
                sizeIn(kAtlasTabOn.width - 2.0F * kTabTextMargin, kTabText[i], kTabTextSize),
                i == static_cast<size_t>(selected) ? Ink::Paper : Ink::Dark);
  }
}

} // namespace

bool singleScreenMenus() {
  return options().menuLayout == kSingleScreen;
}

bool roomMenus() {
  return singleScreenMenus() && options().menuRoom == kRoomStyle;
}

namespace {

constinit float presence = 0.0F;

bool screenUp(uintptr_t state) {
  return guest::read<int32_t>(state) != kMenuScreenClosed;
}

// Whether a screen is opening or up: a step between screens opens the next as the last closes.
bool screenComing(uintptr_t state, int32_t closing) {
  const int32_t word = guest::read<int32_t>(state);
  return word != kMenuScreenClosed && word != closing;
}

// Once a tick, from the item screen's update, which runs every tick.
void stepPresence() {
  const bool coming = screenComing(kItemMenuState, kItemMenuClosing) ||
                      screenComing(kGearMenuState, kGearMapMenuClosing) ||
                      screenComing(kMapMenuState, kGearMapMenuClosing);
  if (presence <= 0.0F) {
    room.face(pageOf(hostUp()));
  }
  room.advance();
  presence += coming ? (roomMenus() ? kRoomRiseStep : kPresenceStep) : -kPresenceStep;
  presence = presence < 0.0F ? 0.0F : (presence > 1.0F ? 1.0F : presence);
}

} // namespace

bool menusComposited() {
  return singleScreenMenus() &&
         (screenUp(kItemMenuState) || screenUp(kGearMenuState) || screenUp(kMapMenuState));
}

bool roomUp() {
  return roomMenus() && menusComposited();
}

// TopHud_SetMenuModel, overridden: the item at the cursor, spinning on the top screen, would show
// through the page's opening.
void setMenuModel(int32_t model) {
  constexpr int32_t kNoModel = -1;
  setMenuModelGame(roomUp() ? kNoModel : model);
}

// MessageManager_OpenMenuText, overridden: the room has its plate for a name, and the box would
// stand behind it.
bool openMenuText(void *manager, uint32_t text, int32_t shown) {
  return !roomUp() && openMenuTextGame(manager, text, shown);
}

float menuPresence() {
  return singleScreenMenus() ? presence : 1.0F;
}

void buildPauseMenu() {
  canvas.forget();
  mapSheet.forget();
}

namespace {

bool saveShowing() {
  return menuSave.writing || menuSave.savingTicks > 0 || menuSave.savedTicks > 0;
}

MenuPrompt savePrompt() {
  const bool saving = menuSave.writing || menuSave.savingTicks > 0;
  return {kIconStart,
          saving                    ? kMenuTextSaving
          : menuSave.savedTicks > 0 ? kMenuTextSaved
                                    : kMenuTextSave,
          kButtonStart};
}

// The footer's prompts: Save first, then `count` of `prompts`, laid out from the right as far as
// `left` (their words smaller where they would not fit) and kept for clicks; their words and
// glyphs drawn by drawFooter.
void layFooter(const MenuPrompt *prompts, size_t count, float left, float middle) {
  count = count < kMenuPromptsMost ? count : kMenuPromptsMost;
  shown.prompts[0] = savePrompt();
  for (size_t i = 0; i < count; ++i) {
    shown.prompts[i + 1] = prompts[i];
  }
  shown.count = count + 1;
  shown.top = middle - kPromptIcon / 2.0F;
  float glyphs = 0.0F;
  float words = 0.0F;
  for (size_t i = 0; i < shown.count; ++i) {
    glyphs += kPromptIcon + kPromptWordsGap + (i > 0 ? kPromptGap : 0.0F);
    words += canvas.width(shown.prompts[i].message, kFooterTextSize);
  }
  const float room = kFooterRight - left - glyphs;
  shown.size = words > room ? kFooterTextSize * room / words : kFooterTextSize;
  float right = kFooterRight;
  for (size_t i = shown.count; i-- > 0;) {
    const float width =
        kPromptIcon + kPromptWordsGap + canvas.width(shown.prompts[i].message, shown.size);
    shown.rights[i] = right;
    shown.lefts[i] = right - width;
    right = shown.lefts[i] - kPromptGap;
  }
}

// The Map tab's Save, in the header right of R's glyph (the map reaches down to its own tabs),
// its words as large as fit up to the footer's.
void layHeaderSave() {
  shown.prompts[0] = savePrompt();
  shown.count = 1;
  shown.top = kHeaderMiddle - kPromptIcon / 2.0F;
  const float left = stepRLeft() + kStepIcon + kPromptGap;
  const float room = kFooterRight - left - kPromptIcon - kPromptWordsGap;
  shown.size = sizeIn(room, shown.prompts[0].message, kFooterTextSize);
  shown.lefts[0] = left;
  shown.rights[0] = kFooterRight;
}

void drawFooter(Ink ink) {
  // Saving and Saved stand out: the Save prompt's paper-coloured words on the dark tab's ground
  // (issue 0056).
  const bool lit = saveShowing();
  if (lit) {
    const float words = canvas.width(shown.prompts[0].message, shown.size);
    canvas.piece(kAtlasTabOn, shown.lefts[0] - kSaveGroundX, shown.top - kSaveGroundY,
                 kPromptIcon + kPromptWordsGap + words + 2.0F * kSaveGroundX,
                 kPromptIcon + 2.0F * kSaveGroundY);
  }
  for (size_t i = 0; i < shown.count; ++i) {
    canvas.icon(shown.prompts[i].icon, shown.lefts[i], shown.top, kPromptIcon);
    canvas.text(shown.prompts[i].message, shown.lefts[i] + kPromptIcon + kPromptWordsGap,
                shown.top + kPromptIcon / 2.0F, Align::Left, shown.size,
                i == 0 && lit ? Ink::Paper : ink);
  }
}

} // namespace

MenuCanvas &beginMenu(float alpha, MenuTab selected, int32_t hint, const MenuPrompt *prompts,
                      size_t count) {
  canvas.begin(alpha * presence);
  // The atlas's pieces, then the words: a layout a kind; the glyphs go over them at the end.
  drawFrame(kTopHeight, true);
  drawHeaderPieces(selected);
  shown.slots = false;
  float left = kHintLeft;
  if (hint != 0) {
    left += canvas.width(hint, kHintSize) + kPromptGap;
  }
  layFooter(prompts, count, left, kFooterMiddle);
  drawFooter(Ink::Dark);
  drawHeaderText(selected);
  if (hint != 0) {
    canvas.text(hint, kHintLeft, kFooterMiddle, Align::Left, kHintSize, Ink::Faded);
  }
  return canvas;
}

void endMenu() {
  canvas.end();
}

float drawMenuCount(MenuCanvas &canvas, uint32_t count, uint32_t capacity, float x, float middle,
                    float scale) {
  const AtlasPiece *glyphs[7];
  size_t used = menuNumberGlyphs(count, kAtlasDigits, glyphs);
  size_t slash = SIZE_MAX;
  if (capacity != 0) {
    slash = used;
    glyphs[used++] = &kAtlasSlash;
    used += menuNumberGlyphs(capacity, kAtlasDigits, glyphs + used);
  }
  // A digit apart, the slash with a little room either side.
  constexpr float kSlashRoom = 0.4F;
  for (size_t i = 0; i < used; ++i) {
    x += i == slash ? kMenuClockDigit * scale * kSlashRoom : 0.0F;
    canvas.piece(*glyphs[i], x, middle - glyphs[i]->height * scale / 2.0F, glyphs[i]->width * scale,
                 glyphs[i]->height * scale);
    x += kMenuClockDigit * scale;
    x += i == slash ? kMenuClockDigit * scale * kSlashRoom : 0.0F;
  }
  return x;
}

namespace {

// The slots the menus show: the keyboard's eight (1 to 8), or with the pad all eleven, the chord's
// four behind its badge; touch taps the pad's cells, which then name no button.
uint32_t slotsShown() {
  return keyboardInUse() ? kMenuKeyboardSlots : kSlotCount;
}

// The keyboard's eight in a row, or two; the pad's seven, then the chord's four behind its badge.
MenuSlotPlace slotPlace(float x, float y, uint32_t slot) {
  if (roomMenus()) {
    // In one row, the badge between the pad's seven and the chord's four.
    const bool chorded = !keyboardInUse() && slot >= kMenuSlotsFirstRow;
    return {x + kMenuSlotPitch * static_cast<float>(slot) + (chorded ? kMenuSlotBadge : 0.0F),
            y + kSlotsTop};
  }
  if (keyboardInUse()) {
    return menuKeyboardSlotPlace(x, y + kSlotsTop, slot, kMenuSlotPitch, kMenuSlotRowPitch,
                                 kMenuRuleRight);
  }
  return menuSlotPlace(x, y + kSlotsTop, slot, kMenuSlotPitch, kMenuSlotRowPitch, kMenuSlotBadge);
}

} // namespace

void drawMenuSlots(MenuCanvas &canvas, float x, float y, uint8_t item, int32_t song) {
  shown.slotsX = x;
  shown.slotsY = y;
  shown.slots = true;
  const uint32_t count = slotsShown();
  for (uint32_t slot = 0; slot < count; ++slot) {
    const MenuSlotPlace place = slotPlace(x, y, slot);
    canvas.piece(kAtlasSlotCell, place.left, place.top, kAtlasSlotCell.width, kAtlasSlotCell.height,
                 roomMenus() ? kRoomSlotTint : Tint{});
  }
  // The chord's badge, with the pad: the keyboard has no keys for the chord's slots.
  const bool labelled = deviceInUse() != HostDevice::Touch;
  if (deviceInUse() == HostDevice::Pad) {
    constexpr float kChordTop = 4.0F;
    const MenuSlotPlace first = slotPlace(x, y, kMenuSlotsFirstRow);
    canvas.piece(kAtlasSlotChord, first.left - kMenuSlotBadge, first.top + kChordTop);
  }
  const volatile SlotLink &link = slotLink();
  // The rings first, the items over them, then the label: a layout a kind. Each slot's button
  // hangs below its cell, the device's glyph, over the rest at the frame's end.
  for (uint32_t slot = 0; slot < count; ++slot) {
    const MenuSlotPlace place = slotPlace(x, y, slot);
    if (labelled) {
      canvas.icon(slotIcon(slot),
                  place.left + kAtlasSlotRing.width / 2.0F - kMenuSlotRing -
                      kMenuSlotGlyphSize / 2.0F,
                  place.top + kMenuSlotGlyphY - kMenuSlotGlyphSize / 2.0F, kMenuSlotGlyphSize);
    }
    const uint8_t heldSong = link.songs[slot];
    const bool ringed = heldSong != 0 ? static_cast<int32_t>(heldSong) - 1 == song
                                      : item != kItemNone && link.items[slot] == item;
    if (ringed) {
      canvas.piece(kAtlasSlotRing, place.left - kMenuSlotRing, place.top - kMenuSlotRing);
    }
  }
  for (uint32_t slot = 0; slot < count; ++slot) {
    const uint8_t heldSong = link.songs[slot];
    // A song's slot shows the ocarina that plays it, as MM3D's does: the HUD's icons have no
    // songs.
    const uint8_t held = heldSong != 0 ? inventoryItem(kSlotOcarina) : link.items[slot];
    if (held == kSlotEmpty || held == kItemNone) {
      continue;
    }
    const MenuSlotPlace place = slotPlace(x, y, slot);
    canvas.item(held, place.left + kSlotItemX, place.top + kSlotItemY, kSlotItemSize);
  }
  if (!roomMenus()) {
    canvas.text(kMenuTextButtons, x, y + kSlotsLabelMiddle, Align::Left, kSlotsLabelSize,
                Ink::Faded);
  }
}

int32_t menuSongShown() {
  if (roomMenus()) {
    return hostUp() == Host::Gear && room.page() == RoomPage::Quest ? roomSong() : -1;
  }
  if (!singleScreenMenus() || guest::read<int32_t>(kGearMenuState) == kMenuScreenClosed ||
      tabs.gear != MenuTab::Songs) {
    return -1;
  }
  const int32_t song = songsTabShown();
  return song >= 0 && song < kSongs ? song : -1;
}

// The screens' updates run every frame, each one's steps only while it is up.
void updateItemMenu(void *menus) {
  stepPresence();
  if (singleScreenMenus() && guest::read<int32_t>(kItemMenuState) != kMenuScreenClosed) {
    frame(Host::Items);
    const uint32_t pressed = padPressed();
    // Items is the first tab: L does not wrap round to the Map. X and Y are the game's own item
    // buttons, which a slot's button stands for here (slot_items.cpp).
    if ((pressed & kButtonX) != 0 && itemArrows() != 0) {
      nextBowArrows();
    }
    swallow((roomMenus() ? 0U : kButtonL) | kButtonX | kButtonY);
    if (!roomMenus() && (pressed & kButtonR) != 0) {
      tabs.gear = MenuTab::Gear;
    }
  }
  itemMenuUpdateGame(menus);
}

void updateGearMenu() {
  if (singleScreenMenus()) {
    frame(Host::Gear);
  }
  if (singleScreenMenus() && guest::read<int32_t>(kGearMenuState) == kGearMenuUp) {
    uint32_t extra = 0;
    const uint32_t pressed = padPressed();
    const uint32_t repeated = padRepeated();
    if (!roomMenus() && (pressed & (kButtonL | kButtonR)) != 0) {
      dropMenuSong();
    }
    // B puts a taken song back, as on the Items tab, rather than closing.
    if (menuSongTaken() >= 0 && (pressed & kButtonB) != 0) {
      dropMenuSong(true);
      swallow(kButtonB);
    }
    // R past Songs is the game's step to the Map, L before Gear its step to Items.
    if (roomMenus()) {
      extra = updateRoomPage(room.page(), pressed, repeated);
    } else if ((pressed & kButtonR) != 0 && tabs.gear != MenuTab::Songs) {
      tabs.gear = static_cast<MenuTab>(static_cast<uint8_t>(tabs.gear) + 1);
      swallow(kButtonR);
      playMenuSound(kSfxMenuCursor);
    } else if ((pressed & kButtonL) != 0 && tabs.gear != MenuTab::Gear) {
      tabs.gear = static_cast<MenuTab>(static_cast<uint8_t>(tabs.gear) - 1);
      swallow(kButtonL);
      playMenuSound(kSfxMenuCursor);
    } else {
      extra = updateGearTab(tabs.gear, pressed, repeated);
    }
    // The screen's own cursor stays put, and its name box with it.
    swallow(kPadDirections | kButtonA);
    give(extra);
    guest::write<int32_t>(reinterpret_cast<void *>(kGearMenu), kGearMenuShownCell,
                          guest::read<int32_t>(kGearMenu + kGearMenuCursor));
  }
  gearMenuUpdateGame();
}

void updateMenuSave(void *play) {
  if (menuSave.savingTicks > 0 && --menuSave.savingTicks == 0 && !menuSave.writing) {
    menuSave.savedTicks = kSavedTicks;
  } else if (menuSave.savedTicks > 0) {
    --menuSave.savedTicks;
  }
  if (menuSave.writing && !saveWriting()) {
    menuSave.writing = false;
    menuSave.savedTicks = menuSave.savingTicks > 0 ? 0 : kSavedTicks;
  }
  if (!menusComposited()) {
    menuSave.asked = false;
    dropMenuSong();
    return;
  }
  const auto pressed = guest::read<uint32_t>(play, kPlayInputPressed);
  if ((pressed & kButtonStart) != 0) {
    // START saves here and does nothing of the game's.
    changePlayInput(play, [](uint32_t pad) {
      return pad & ~kButtonStart;
    });
    swallow(kButtonStart);
    menuSave.asked = true;
  }
  if (!menuSave.asked) {
    return;
  }
  menuSave.asked = false;
  if (!menuSave.writing && saveNow(play)) {
    menuSave.writing = true;
    menuSave.savingTicks = kSavingTicks;
    menuSave.savedTicks = 0;
    playMenuSound(kSfxMenuDecide);
  }
}

void updateMapMenu(void *menus) {
  if (singleScreenMenus() && guest::read<int32_t>(kMapMenuState) != kMenuScreenClosed) {
    frame(Host::Map);
    const uint32_t pressed = padPressed();
    // The Map is the last tab: R does not wrap round to Items.
    swallow(roomMenus() ? 0U : kButtonR);
    if (!roomMenus() && (pressed & kButtonL) != 0) {
      tabs.gear = MenuTab::Songs;
    }
  }
  mapMenuUpdateGame(menus);
}

bool menuTakesTouch() {
  if (!singleScreenMenus()) {
    return false;
  }
  const Host host = hostUp();
  if (host == Host::Map && roomMenus()) {
    // The map takes what falls on its page.
    const PagePoint stylus = pressedAt(
        {guest::read<uint16_t>(kTouch + kTouchX), guest::read<uint16_t>(kTouch + kTouchY)});
    const RoomPoint at = PauseRoom::onPage(stylus.x + kWideMargin, stylus.y);
    return room.turning() || at.x < 0.0F || at.x >= kRoomPageWidth || at.y < 0.0F ||
           at.y >= kRoomPageHeight;
  }
  if (host == Host::Map) {
    return static_cast<float>(guest::read<uint16_t>(kTouch + kTouchY)) <
           kMenuTabTop + kAtlasTabOn.height;
  }
  return host != Host::None;
}

uint32_t takeMenuSlotClicks() {
  const uint32_t slots = input.slotClicks;
  input.slotClicks = 0;
  return slots;
}

uint32_t takeMenuSlotPresses() {
  const uint32_t slots = input.slotPresses;
  input.slotPresses = 0;
  return slots;
}

void pressSlotInPlay(uint32_t slot) {
  input.slotPresses |= 1U << slot;
}

namespace {

// The room and what stands before it. The game's map screen is drawn on its page while it is up:
// only then has it anything to draw.
void drawRoom() {
  const float alpha = presence;
  const RoomPage facing = room.page();
  const bool turning = room.turning();
  canvas.begin(alpha);
  for (uint8_t index = 0; index < kRoomPages; ++index) {
    const auto page = static_cast<RoomPage>(index);
    WallMatrix wall;
    if (!room.wall(page, presence, wall)) {
      continue;
    }
    if (page == RoomPage::Map) {
      const bool overworld = overworldMapShown();
      if (!overworld) {
        canvas.standOn(wall);
        drawRoomMapBack(canvas);
        canvas.split();
      }
      const WallMatrix placed = placedOn(wall, roomMapPlacing(overworld));
      const OnWall standing(&placed);
      if (overworld) {
        mapSheet.draw(alpha);
      }
      mapMenuDrawGame();
    }
    canvas.standOn(wall);
    drawRoomPage(canvas, page, page == facing && !turning);
    canvas.split();
  }
  shown.slots = false;
  shown.count = 0;
  if (facing != RoomPage::Map) {
    drawRoomPlate(canvas, turning ? 0 : roomName(facing));
  }
  if (!turning) {
    drawRoomPointers(canvas);
    MenuPrompt prompts[kMenuPromptsMost] = {kMenuClose, kMenuClose, kMenuClose, kMenuClose};
    size_t count = 0;
    if (facing == RoomPage::Items) {
      if (const int32_t action = itemMenuAction(); action != 0) {
        prompts[count++] = {kIconMenuA, action, kButtonA};
      }
      if (const int32_t arrows = itemArrows(); arrows != 0) {
        prompts[count++] = {kIconMenuX, arrows, kButtonX};
      }
    } else if (facing != RoomPage::Map) {
      count += roomPagePrompts(facing, prompts);
    }
    prompts[count++] = kMenuClose;
    layFooter(prompts, count, kHintLeft, kRoomFooterMiddle);
    // The slots over the page, in its middle.
    const uint32_t slots = slotsShown();
    const float width =
        kMenuSlotPitch * static_cast<float>(slots) + (keyboardInUse() ? 0.0F : kMenuSlotBadge);
    drawMenuSlots(canvas, (kTopWidth - width) / 2.0F, kRoomSlotsTop - kSlotsTop, roomItem(facing),
                  menuSongShown());
    drawFooter(Ink::White);
  }
  canvas.end();
}

} // namespace

bool drawItemsTab() {
  if (!singleScreenMenus() || !canvas.ready()) {
    return false;
  }
  if (roomMenus()) {
    drawRoom();
    return true;
  }
  drawItemsTabParts();
  return true;
}

void drawGearMenu() {
  if (guest::read<int32_t>(kGearMenuState) != kMenuScreenClosed) {
    followGearQuads();
  }
  if (!singleScreenMenus()) {
    gearMenuDrawGame();
    if (guest::read<int32_t>(kGearMenuState) != kMenuScreenClosed) {
      drawScreenPrompts(PauseScreen::Gear);
    }
    return;
  }
  if (!canvas.ready()) {
    gearMenuDrawGame();
    return;
  }
  if (guest::read<int32_t>(kGearMenuState) == kMenuScreenClosed) {
    return;
  }
  if (roomMenus()) {
    if (hostUp() == Host::Gear) {
      drawRoom();
    }
    return;
  }
  const float alpha = screenAlpha(kGearMenu, kGearMenuQuads, kGearMenuQuadTabs);
  MenuPrompt prompts[kMenuPromptsMost] = {kMenuSelect, kMenuClose, kMenuClose, kMenuClose};
  size_t count = 1;
  count += gearTabPrompts(tabs.gear, prompts + count);
  const bool taken = menuSongTaken() >= 0;
  if (!taken) {
    prompts[count++] = kMenuClose;
  }
  MenuCanvas &menu = beginMenu(alpha, tabs.gear, taken ? kMenuTextAssignHint : 0, prompts, count);
  drawGearTabParts(menu, tabs.gear);
  endMenu();
}

void drawMapMenu() {
  const bool up = guest::read<int32_t>(kMapMenuState) != kMenuScreenClosed;
  if (up) {
    // The game builds the map's screen once; the menus option can change after.
    placeMapMenu();
    placeMapNameBox();
  }
  if (!up || !singleScreenMenus() || !canvas.ready()) {
    mapMenuDrawGame();
    if (up && !singleScreenMenus()) {
      drawScreenPrompts(PauseScreen::Map);
    }
    return;
  }
  if (roomMenus()) {
    if (hostUp() == Host::Map) {
      drawRoom();
    }
    return;
  }
  // The frame under the game's map, as the other tabs' under their parts, the header over it. The
  // map is scaled into the panel below the header, the overworld's picture drawn as mapSheet across
  // it (issue 0060); its own tabs and BACK are off the screen (pause_screens.cpp initMapMenu): the
  // header's tabs and B do theirs.
  const float alpha = screenAlpha(kMapMenu, kMapMenuQuads, kMapMenuQuadTabs) * presence;
  const bool overworld = overworldMapShown();
  canvas.begin(alpha);
  ScreenScale placing;
  if (mapTabScale(placing)) {
    canvas.undoScale(placing);
  }
  shown.slots = false;
  drawFrame(kTopHeight, true, false);
  canvas.split();
  if (overworld) {
    mapSheet.draw(alpha);
  }
  mapMenuDrawGame();
  if (overworld) {
    drawFrameRoundMap();
  } else {
    const float half = kTouchWidth * placing.across / 2.0F;
    drawFrameSides(kTopWidth / 2.0F - half, kTopWidth / 2.0F + half);
  }
  drawHeaderPieces(MenuTab::Map);
  // Save in the header.
  layHeaderSave();
  drawHeaderText(MenuTab::Map);
  drawFooter(Ink::Dark);
  canvas.end();
}

bool overworldMapShown() {
  using InDungeonFn = int32_t (*)();
  return guest::function<InDungeonFn>(kMapMenuInDungeon)() == 0;
}

bool mapTabScale(ScreenScale &placing) {
  if (roomMenus() || !mapTabUp()) {
    return false;
  }
  constexpr float kTop = kMenuHeaderRule + kMapGap;
  if (overworldMapShown()) {
    // The part shown fills the panel under the header's rule, as wide as the rule, which keeps it
    // clear of the panel's round corners.
    constexpr float kLeft = kMenuRuleLeft - kWideMargin;
    constexpr float kRight = kMenuRuleRight - kWideMargin;
    placing.across = (kRight - kLeft) / (kMapShownRight - kMapShownLeft);
    placing.down = placing.across;
    placing.aboutX = (kLeft - placing.across * kMapShownLeft) / (1.0F - placing.across);
    placing.aboutY = (kTop - placing.down * kMapShownTop) / (1.0F - placing.down);
    return true;
  }
  // A dungeon's 240 rows down to just above the panel's foot, its middle column on the screen's.
  // y' = about + scale * (y - about): row 0 lands on kTop.
  constexpr float kTouchHeight = 240.0F;
  constexpr float kBottom = kTopHeight - kMenuPanelInset - kMapGap;
  placing.across = (kBottom - kTop) / kTouchHeight;
  placing.down = placing.across;
  placing.aboutX = kTouchWidth / 2.0F;
  placing.aboutY = kTop / (1.0F - placing.down);
  return true;
}

bool mapTabUp() {
  return singleScreenMenus() && hostUp() == Host::Map;
}

PagePoint onMapScreen(const PagePoint &touch) {
  if (roomMenus()) {
    const RoomPoint at = PauseRoom::onPage(touch.x + kWideMargin, touch.y);
    const ScreenScale placing = roomMapPlacing(overworldMapShown());
    return {placing.undoX(at.x - kWideMargin), placing.undoY(at.y)};
  }
  ScreenScale placing;
  return mapTabScale(placing) ? PagePoint{placing.undoX(touch.x), placing.undoY(touch.y)} : touch;
}

void drawSaveMenu() {
  const bool up = guest::read<int32_t>(kSaveMenuState) != kMenuScreenClosed;
  if (up) {
    followSaveBack();
  }
  saveMenuDrawGame();
  if (!up || !canvas.ready()) {
    return;
  }
  // BACK, two quads, moved into the corner as the other screens' (pause_screens.cpp
  // initSaveMenu), its place from the layout's tables.
  const auto *at = reinterpret_cast<const float *>(kSaveMenuQuadPositions);
  const auto *size = reinterpret_cast<const float *>(kSaveMenuQuadSizes);
  constexpr uint32_t kFirst = 2 * kSaveMenuQuadBack;
  constexpr uint32_t kLast = 2 * (kSaveMenuQuadBack + 1);
  const Shift shift = backShift();
  const Box back{at[kFirst] + shift.x, at[kFirst + 1] + shift.y,
                 at[kLast] + size[kLast] - at[kFirst], size[kFirst + 1]};
  canvas.begin(screenAlpha(kSaveMenu, kSaveMenuQuads, kSaveMenuQuadBack));
  drawBackGlyph(back);
  canvas.end();
}

// The game's screens' prompts, in the touch screen's pixels widened to the top screen's: the step
// buttons on the tabs they step to, the device's B over BACK's, and A's and the stick's words in
// the room between BACK and the tabs, in the paper's colour over the book. By touch only
// BACK's: a tab and a cell are tapped where they are.
void drawScreenPrompts(PauseScreen screen) {
  if (!canvas.ready()) {
    return;
  }
  // Each screen's alpha, the tabs it steps to with R and L (pause_quads.hpp's order: Gear, Map,
  // Items) and what A does.
  float alpha = 0.0F;
  size_t stepR = 0;
  size_t stepL = 0;
  int32_t action = 0;
  if (screen == PauseScreen::Items) {
    alpha = screenAlpha(kItemMenu, kItemMenuQuads, kItemMenuQuadTabs);
    stepR = 0;
    stepL = 1;
    action = itemMenuAction();
  } else if (screen == PauseScreen::Gear) {
    alpha = screenAlpha(kGearMenu, kGearMenuQuads, kGearMenuQuadTabs);
    stepR = 1;
    stepL = 2;
    action = gearCellEquips(guest::read<int32_t>(kGearMenu + kGearMenuCursor)) ? kMenuTextEquip : 0;
  } else {
    alpha = screenAlpha(kMapMenu, kMapMenuQuads, kMapMenuQuadTabs);
    stepR = 2;
    stepL = 0;
  }
  const PauseTabs drawn = pauseTabs(screen);
  canvas.begin(alpha);
  if (deviceInUse() == HostDevice::Touch) {
    drawBackGlyph(drawn.back);
    canvas.end();
    return;
  }
  // A step's glyph rides the top right corner of its tab, as BACK's B rides its top.
  constexpr float kTabIcon = 14.0F;
  constexpr float kTabIconInset = 4.0F;
  auto onTab = [&](const MenuIcon &icon, const Box &tab) {
    canvas.icon(icon, tab.x + kWideMargin + tab.width - kTabIcon - kTabIconInset,
                tab.y - kTabIcon / 2.0F, kTabIcon);
  };
  onTab(kIconR, drawn.tabs[stepR]);
  onTab(kIconL, drawn.tabs[stepL]);
  drawBackGlyph(drawn.back);
  // The words: A's above the stick's, from BACK's right edge; none over the map, which reaches
  // down to the tabs.
  constexpr float kWordsSize = 10.0F;
  constexpr float kWordsIcon = 12.0F;
  constexpr float kWordsGap = 2.0F;
  constexpr float kBackGap = 6.0F;
  constexpr float kLineMiddles[] = {213.0F, 229.0F};
  const float left = drawn.back.x + kWideMargin + drawn.back.width + kBackGap;
  const MenuPrompt lines[] = {{kIconA, action, kButtonA}, kMenuSelect};
  size_t line = screen == PauseScreen::Map ? 2 : action != 0 ? 0 : 1;
  for (const float middle : kLineMiddles) {
    if (line >= 2) {
      break;
    }
    const float at = middle + view().toFoot();
    canvas.icon(lines[line].icon, left, at - kWordsIcon / 2.0F, kWordsIcon);
    canvas.text(lines[line].message, left + kWordsIcon + kWordsGap, at, Align::Left, kWordsSize,
                Ink::Paper);
    ++line;
  }
  canvas.end();
}

} // namespace z3dmods::oot3d
