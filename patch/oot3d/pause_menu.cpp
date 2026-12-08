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
#include "item_grid.hpp"
#include "item_menu_nodes.hpp"
#include "menu_layout.hpp"
#include "options.hpp"
#include "slot_link.hpp"
#include "symbols.hpp"

namespace z3dmods::oot3d {

// The game's updates and draws, from hooks.s.
void itemMenuUpdateGame(void *menus);
void gearMenuUpdateGame();
void mapMenuUpdateGame(void *menus);
void gearMenuDrawGame();
void mapMenuDrawGame();

namespace {

using PadFn = uint32_t (*)();
using TouchPointFn = void (*)(uint16_t *x, uint16_t *y, uint8_t *down);

// options.toml's menu_layout choices, in order.
inline constexpr uint8_t kSingleScreen = 1;
// GearMenu.state while the screen is up and takes the pad.
inline constexpr int32_t kGearMenuUp = 2;
inline constexpr int32_t kTabText[kMenuTabCount] = {
    kMenuTextTabItems, kMenuTextTabGear, kMenuTextTabQuest, kMenuTextTabSongs, kMenuTextTabMap};
inline constexpr float kTabTextSize = 13.0F;
inline constexpr float kHeaderMiddle = 16.0F;
// The footer: the hint at the left, the prompts' pills and words from the right.
inline constexpr float kFooterMiddle = 229.0F;
inline constexpr float kFooterTextSize = 12.0F;
inline constexpr float kHintLeft = 14.0F;
inline constexpr float kHintSize = 11.0F;
inline constexpr float kPillTop = 223.0F;
inline constexpr float kPillGap = 3.0F;
// The slots' label above the bar, and each slot's item over its circle.
inline constexpr float kSlotsLabelSize = 10.0F;
inline constexpr float kSlotsLabelMiddle = 5.0F;
inline constexpr float kSlotsTop = 12.0F;
inline constexpr float kSlotItemX = 10.0F;
inline constexpr float kSlotItemY = 8.0F;
inline constexpr float kSlotItemSize = 13.0F;
inline constexpr uint32_t kPadDirections = kButtonUp | kButtonDown | kButtonLeft | kButtonRight;
// slot_items.cpp's songs: Minuet first; the item of song n is kItemSongMinuet + n.
inline constexpr int32_t kSongs = 12;

constinit MenuCanvas canvas;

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
  uint16_t x = 0;
  uint16_t y = 0;
  uint32_t give = 0;
  int8_t goTo = -1;
  uint32_t slotClicks = 0;
  uint32_t slotPresses = 0;
};
constinit MenuInput input;

// The footer's prompts and the slots as last drawn, which a click reads.
struct Shown {
  MenuPrompt prompts[kMenuPromptsMost]{};
  size_t count = 0;
  float slotsX = 0.0F;
  float slotsY = 0.0F;
  bool slots = false;
};
constinit Shown shown;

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

// A press of the mouse at (x, y), top-screen pixels: a tab, a prompt, a slot or the tab's parts.
void click(Host host, float x, float y) {
  if (y >= kMenuTabTop && y < kMenuTabTop + kAtlasTabOn.height && x >= kMenuTabLeft) {
    const auto tab = static_cast<size_t>((x - kMenuTabLeft) / kMenuTabPitch);
    const float left = kMenuTabLeft + kMenuTabPitch * static_cast<float>(tab);
    if (tab < kMenuTabCount && x < left + kAtlasTabOn.width) {
      input.goTo = static_cast<int8_t>(tab);
    }
    return;
  }
  if (host == Host::Map) {
    return;
  }
  if (y >= kPillTop) {
    for (size_t i = 0; i < shown.count; ++i) {
      const float right = i + 1 < shown.count ? shown.prompts[i + 1].left : kTopWidth;
      if (x >= shown.prompts[i].left && x < right) {
        input.give |= shown.prompts[i].button;
      }
    }
    return;
  }
  if (shown.slots) {
    for (uint32_t slot = 0; slot < kSlotCount; ++slot) {
      const MenuSlotPlace place = slotPlace(shown.slotsX, shown.slotsY, slot);
      if (x >= place.left && x < place.left + kMenuSlotPitch && y >= place.top &&
          y < place.top + kMenuSlotRowPitch) {
        input.slotClicks |= 1U << slot;
        return;
      }
    }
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
    input.x = x;
    input.y = y;
  } else if (down == 0 && input.held) {
    click(host, static_cast<float>(input.x) + kWideMargin, static_cast<float>(input.y));
  }
  input.held = down != 0;
  steer(host);
  if (input.give != 0) {
    give(input.give);
    input.give = 0;
  }
}

float screenAlpha(uintptr_t menu, uint32_t quadsField, uint32_t quad) {
  return quadAlpha(guest::read<uintptr_t>(menu + quadsField), quad);
}

// The header's lit tab; its words go after, with the canvas's other words.
void drawHeaderPieces(MenuTab selected) {
  canvas.piece(kAtlasTabOn, kMenuTabLeft + kMenuTabPitch * static_cast<float>(selected),
               kMenuTabTop);
}

void drawHeaderText(MenuTab selected) {
  for (size_t i = 0; i < kMenuTabCount; ++i) {
    const float left = kMenuTabLeft + kMenuTabPitch * static_cast<float>(i);
    canvas.text(kTabText[i], left + kAtlasTabOn.width / 2.0F, kHeaderMiddle, Align::Centre,
                kTabTextSize, i == static_cast<size_t>(selected) ? Ink::Paper : Ink::Dark);
  }
}

} // namespace

bool singleScreenMenus() {
  return options().menuLayout == kSingleScreen;
}

void buildPauseMenu() {
  canvas.forget();
}

MenuCanvas &beginMenu(float alpha, MenuTab selected, bool slotsHint, const MenuPrompt *prompts,
                      size_t count) {
  canvas.begin(alpha);
  // The atlas's pieces, then the words: a layout a kind.
  canvas.piece(kAtlasChrome, 0.0F, 0.0F);
  drawHeaderPieces(selected);
  count = count < kMenuPromptsMost ? count : kMenuPromptsMost;
  shown.count = count;
  shown.slots = false;
  for (size_t i = 0; i < count; ++i) {
    shown.prompts[i] = prompts[i];
    canvas.piece(*prompts[i].pill, prompts[i].left, kPillTop);
  }
  drawHeaderText(selected);
  if (slotsHint) {
    canvas.text(kMenuTextKeysHint, kHintLeft, kFooterMiddle, Align::Left, kHintSize, Ink::Faded);
  }
  for (size_t i = 0; i < count; ++i) {
    canvas.text(prompts[i].message, prompts[i].left + prompts[i].pill->width + kPillGap,
                kFooterMiddle, Align::Left, kFooterTextSize, Ink::Dark);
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

MenuSlotPlace slotPlace(float x, float y, uint32_t slot) {
  return menuSlotPlace(x, y + kSlotsTop, slot, kMenuSlotPitch, kMenuSlotRowPitch, kMenuSlotBadge);
}

} // namespace

void drawMenuSlots(MenuCanvas &canvas, float x, float y, uint8_t item, int32_t song) {
  shown.slotsX = x;
  shown.slotsY = y;
  shown.slots = true;
  canvas.piece(kAtlasSlotBar, x, y + kSlotsTop);
  const volatile SlotLink &link = slotLink();
  // The rings first, the items over them, then the label: a layout a kind.
  for (uint32_t slot = 0; slot < kSlotCount; ++slot) {
    const uint8_t heldSong = link.songs[slot];
    const bool ringed = heldSong != 0 ? static_cast<int32_t>(heldSong) - 1 == song
                                      : item != kItemNone && link.items[slot] == item;
    if (ringed) {
      const MenuSlotPlace place = slotPlace(x, y, slot);
      canvas.piece(kAtlasSlotRings[slot], place.left - kMenuSlotRing, place.top - kMenuSlotRing);
    }
  }
  for (uint32_t slot = 0; slot < kSlotCount; ++slot) {
    const uint8_t heldSong = link.songs[slot];
    // A song's slot shows the ocarina that plays it, as MM3D's does: the HUD's icons have no
    // songs.
    const uint8_t held = heldSong != 0 ? inventoryItem(kSlotOcarina) : link.items[slot];
    if (held == kSlotEmpty || held == kItemNone) {
      continue;
    }
    const MenuSlotPlace place = slotPlace(x, y, slot);
    canvas.item(held, place.left + kSlotItemX, place.top + kSlotItemY, kSlotItemSize, false);
  }
  canvas.text(kMenuTextButtons, x, y + kSlotsLabelMiddle, Align::Left, kSlotsLabelSize, Ink::Faded);
}

int32_t menuSongShown() {
  if (!singleScreenMenus() || guest::read<int32_t>(kGearMenuState) == kMenuScreenClosed ||
      tabs.gear != MenuTab::Songs) {
    return -1;
  }
  const int32_t song = songsTabShown();
  return song >= 0 && song < kSongs ? song : -1;
}

// The screens' updates run every frame, each one's steps only while it is up.
void updateItemMenu(void *menus) {
  if (singleScreenMenus() && guest::read<int32_t>(kItemMenuState) != kMenuScreenClosed) {
    frame(Host::Items);
    const uint32_t pressed = padPressed();
    // Items is the first tab: L does not wrap round to the Map.
    swallow(kButtonL);
    if ((pressed & kButtonR) != 0) {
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
    // R past Songs is the game's step to the Map, L before Gear its step to Items.
    if ((pressed & kButtonR) != 0 && tabs.gear != MenuTab::Songs) {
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

void updateMapMenu(void *menus) {
  if (singleScreenMenus() && guest::read<int32_t>(kMapMenuState) != kMenuScreenClosed) {
    frame(Host::Map);
    const uint32_t pressed = padPressed();
    // The Map is the last tab: R does not wrap round to Items.
    swallow(kButtonR);
    if ((pressed & kButtonL) != 0) {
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

bool drawItemsTab() {
  if (!singleScreenMenus() || !canvas.ready()) {
    return false;
  }
  drawItemsTabParts();
  return true;
}

void drawGearMenu() {
  if (!singleScreenMenus() || !canvas.ready()) {
    gearMenuDrawGame();
    return;
  }
  if (guest::read<int32_t>(kGearMenuState) == kMenuScreenClosed) {
    return;
  }
  const float alpha = screenAlpha(kGearMenu, kGearMenuQuads, kGearMenuQuadTabs);
  MenuPrompt prompts[2] = {kMenuClose, kMenuClose};
  size_t count = 0;
  if (gearTabPrompt(tabs.gear, prompts[count])) {
    ++count;
  }
  prompts[count++] = kMenuClose;
  MenuCanvas &menu = beginMenu(alpha, tabs.gear, tabs.gear == MenuTab::Songs, prompts, count);
  drawGearTabParts(menu, tabs.gear);
  endMenu();
}

void drawMapMenu() {
  mapMenuDrawGame();
  if (!singleScreenMenus() || !canvas.ready() ||
      guest::read<int32_t>(kMapMenuState) == kMenuScreenClosed) {
    return;
  }
  canvas.begin(screenAlpha(kMapMenu, kMapMenuQuads, kMapMenuQuadTabs));
  shown.count = 0;
  shown.slots = false;
  canvas.piece(kAtlasHeader, 0.0F, 0.0F);
  drawHeaderPieces(MenuTab::Map);
  drawHeaderText(MenuTab::Map);
  canvas.end();
}

} // namespace z3dmods::oot3d
