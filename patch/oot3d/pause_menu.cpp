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
  for (size_t i = 0; i < count; ++i) {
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

void drawMenuSlots(MenuCanvas &canvas, float x, float y, uint8_t item, int32_t song) {
  canvas.piece(kAtlasSlotBar, x, y + kSlotsTop);
  const volatile SlotLink &link = slotLink();
  // The rings first, the items over them, then the label: a layout a kind.
  for (uint32_t slot = 0; slot < kSlotCount; ++slot) {
    const uint8_t heldSong = link.songs[slot];
    const bool ringed = heldSong != 0 ? static_cast<int32_t>(heldSong) - 1 == song
                                      : item != kItemNone && link.items[slot] == item;
    if (ringed) {
      const MenuSlotPlace place =
          menuSlotPlace(x, y + kSlotsTop, slot, kMenuSlotPitch, kMenuSlotRowPitch, kMenuSlotBadge);
      canvas.piece(kAtlasSlotRings[slot], place.left - kMenuSlotRing, place.top - kMenuSlotRing);
    }
  }
  for (uint32_t slot = 0; slot < kSlotCount; ++slot) {
    const uint8_t heldSong = link.songs[slot];
    const uint8_t held =
        heldSong != 0 ? static_cast<uint8_t>(kItemSongMinuet + heldSong - 1) : link.items[slot];
    if (held == kSlotEmpty || held == kItemNone) {
      continue;
    }
    const MenuSlotPlace place =
        menuSlotPlace(x, y + kSlotsTop, slot, kMenuSlotPitch, kMenuSlotRowPitch, kMenuSlotBadge);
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
  if (singleScreenMenus() && guest::read<int32_t>(kGearMenuState) == kGearMenuUp) {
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
      updateGearTab(tabs.gear, pressed, repeated);
    }
    // The screen's own cursor stays put, and its name box with it.
    swallow(kPadDirections | kButtonA);
    guest::write<int32_t>(reinterpret_cast<void *>(kGearMenu), kGearMenuShownCell,
                          guest::read<int32_t>(kGearMenu + kGearMenuCursor));
  }
  gearMenuUpdateGame();
}

void updateMapMenu(void *menus) {
  if (singleScreenMenus() && guest::read<int32_t>(kMapMenuState) != kMenuScreenClosed) {
    const uint32_t pressed = padPressed();
    // The Map is the last tab: R does not wrap round to Items.
    swallow(kButtonR);
    if ((pressed & kButtonL) != 0) {
      tabs.gear = MenuTab::Songs;
    }
  }
  mapMenuUpdateGame(menus);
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
  canvas.piece(kAtlasHeader, 0.0F, 0.0F);
  drawHeaderPieces(MenuTab::Map);
  drawHeaderText(MenuTab::Map);
  canvas.end();
}

} // namespace z3dmods::oot3d
