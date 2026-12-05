// The single-screen menus' frame, as the mockups draw it: the atlas's chrome under the header's
// tabs, the day and clock top right and the footer's prompts; and the slots every assigning tab
// shows.
#include "pause_menu.hpp"

#include "../common/guest.hpp"
#include "menu_text.hpp"
#include "options.hpp"
#include "slot_link.hpp"
#include "song_menu.hpp"
#include "symbols.hpp"
#include "ui_screens.hpp"

namespace z3dmods::mm3d {
namespace {

// options.toml's menu_layout choices, in order.
inline constexpr uint8_t kSingleScreen = 1;
inline constexpr int32_t kTabText[kMenuTabCount] = {
    kMenuTextTabItems, kMenuTextTabMasks, kMenuTextTabSongs, kMenuTextTabMap, kMenuTextTabNotebook};
inline constexpr int32_t kDayText[] = {kMenuTextDayOne, kMenuTextDayTwo, kMenuTextDayThree};
inline constexpr float kTabTextSize = 10.0F;
inline constexpr float kHeaderMiddle = 16.0F;
// The clock's right edge, and the day's right edge left of the clock.
inline constexpr float kClockRight = 390.0F;
inline constexpr float kDayGap = 6.0F;
// The footer: the hint at the left, the prompts' pills and words from the right.
inline constexpr float kFooterMiddle = 229.0F;
inline constexpr float kFooterTextSize = 10.0F;
inline constexpr float kHintLeft = 14.0F;
inline constexpr float kHintSize = 9.0F;
inline constexpr float kPillTop = 223.0F;
inline constexpr float kPillGap = 3.0F;
// The slots' label above the bar, and each slot's item over its circle.
inline constexpr float kSlotsLabelSize = 8.0F;
inline constexpr float kSlotsLabelMiddle = 5.0F;
inline constexpr float kSlotsTop = 12.0F;
inline constexpr float kSlotItemX = 10.0F;
inline constexpr float kSlotItemY = 8.0F;
inline constexpr float kSlotItemSize = 13.0F;
inline constexpr uint32_t kFirstRowSlots = 7;
// The clock: SaveData.time's turn of the day from midnight, as hours and minutes.
inline constexpr uint32_t kDayTicks = 0x10000;
inline constexpr uint32_t kDayMinutes = 24 * 60;

constinit MenuCanvas canvas;

// The frame's texts, each kept with its own layout.
struct FrameTexts {
  MenuText tabs[kMenuTabCount];
  MenuText day;
  MenuText hint;
  MenuText prompts[kMenuPromptsMost];
  MenuText slots;
};
constinit FrameTexts texts;

void drawPrompt(MenuText &text, const MenuPrompt &prompt) {
  canvas.piece(*prompt.pill, prompt.left, kPillTop);
  canvas.text(text, prompt.message, prompt.left + prompt.pill->width + kPillGap, kFooterMiddle,
              Align::Left, kFooterTextSize, Ink::Dark);
}

// "6:10" right-aligned at kClockRight in the atlas's digits.
void drawClock() {
  const uint8_t *save = reinterpret_cast<uint8_t *>(kCommonData) + kCommonSave;
  const uint32_t minutes = guest::read<uint16_t>(save, kSaveTime) * kDayMinutes / kDayTicks;
  drawMenuTime(canvas, minutes, kClockRight - menuTimeWidth(minutes, 1.0F), kHeaderMiddle, 1.0F);
  const auto day = guest::read<int32_t>(save, kSaveDay);
  if (day >= 1 && day <= 3) {
    canvas.text(texts.day, kDayText[day - 1], kClockRight - kMenuClockDigit * 5.0F - kDayGap,
                kHeaderMiddle, Align::Right, kTabTextSize, Ink::Dark);
  }
}

// The tabs L and R step through, in the header's order, with the screen each is drawn over: Songs
// the Gear screen, which no tab shows and which stays up without the ocarina out.
struct TabHost {
  MenuTab tab;
  uint32_t screen;
};
inline constexpr TabHost kTabHosts[] = {{MenuTab::Items, kUiScreenItems},
                                        {MenuTab::Masks, kUiScreenMasks},
                                        {MenuTab::Songs, kUiScreenGear},
                                        {MenuTab::Map, kUiScreenMap},
                                        {MenuTab::Notebook, kUiScreenSchedule}};
inline constexpr int32_t kTabHostCount = sizeof(kTabHosts) / sizeof(kTabHosts[0]);

int32_t tabTakingShoulders() {
  for (int32_t i = 0; i < kTabHostCount; ++i) {
    if (screens::active() == screens::at(kTabHosts[i].screen)) {
      return i;
    }
  }
  return -1;
}

} // namespace

void updateMenuTabs() {
  uint8_t *play = screens::gameState();
  if (play == nullptr || screens::changing()) {
    return;
  }
  updateSongMenu(play);
  if (!singleScreenMenus()) {
    return;
  }
  const int32_t tab = tabTakingShoulders();
  if (tab < 0) {
    return;
  }
  const uint32_t pressed = guest::read<uint32_t>(play, kPlayInputPressed) |
                           guest::read<uint32_t>(play, kPlayInputPressed2);
  const int32_t step = (pressed & kButtonR) != 0 ? 1 : (pressed & kButtonL) != 0 ? -1 : 0;
  if (step == 0) {
    return;
  }
  // Taken here, so the screen's own L and R (Items and Masks swap) do not run.
  guest::write(play, kPlayInputPressed,
               guest::read<uint32_t>(play, kPlayInputPressed) & ~(kButtonL | kButtonR));
  guest::write(play, kPlayInputPressed2,
               guest::read<uint32_t>(play, kPlayInputPressed2) & ~(kButtonL | kButtonR));
  const int32_t next = tab + step;
  if (next < 0 || next >= kTabHostCount ||
      (kTabHosts[next].tab == MenuTab::Notebook && !notebookOwned())) {
    return;
  }
  screens::change(kTabHosts[next].screen);
}

namespace {

// The time's glyphs: its hours, a colon and its minutes.
size_t timeGlyphs(uint32_t minutes, const AtlasPiece **glyphs) {
  const uint32_t hours = minutes / 60 % 24;
  size_t count = 0;
  if (hours >= 10) {
    glyphs[count++] = &kAtlasDigits[hours / 10];
  }
  glyphs[count++] = &kAtlasDigits[hours % 10];
  glyphs[count++] = &kAtlasColon;
  glyphs[count++] = &kAtlasDigits[(minutes % 60) / 10];
  glyphs[count++] = &kAtlasDigits[minutes % 10];
  return count;
}

} // namespace

float menuTimeWidth(uint32_t minutes, float scale) {
  const AtlasPiece *glyphs[5];
  return kMenuClockDigit * scale * static_cast<float>(timeGlyphs(minutes, glyphs));
}

float drawMenuTime(MenuCanvas &canvas, uint32_t minutes, float x, float middle, float scale) {
  const AtlasPiece *glyphs[5];
  const size_t count = timeGlyphs(minutes, glyphs);
  for (size_t i = 0; i < count; ++i) {
    canvas.piece(*glyphs[i], x, middle - kAtlasColon.height * scale / 2.0F,
                 glyphs[i]->width * scale, glyphs[i]->height * scale);
    x += kMenuClockDigit * scale;
  }
  return x;
}

bool singleScreenMenus() {
  return options().menuLayout == kSingleScreen;
}

namespace {

void drawHeader(MenuTab selected) {
  for (size_t i = 0; i < kMenuTabCount; ++i) {
    const float left = kMenuTabLeft + kMenuTabPitch * static_cast<float>(i);
    const bool lit = i == static_cast<size_t>(selected);
    if (lit) {
      canvas.piece(kAtlasTabOn, left, kMenuTabTop);
    }
    canvas.text(texts.tabs[i], kTabText[i], left + kAtlasTabOn.width / 2.0F, kHeaderMiddle,
                Align::Centre, kTabTextSize, lit ? Ink::Paper : Ink::Dark);
  }
  drawClock();
}

} // namespace

void drawMenuHeader(void *manager, MenuTab selected, uint32_t after) {
  canvas.begin(manager, after);
  canvas.piece(kAtlasHeader, 0.0F, 0.0F);
  drawHeader(selected);
}

MenuCanvas &beginMenu(void *manager, MenuTab selected, bool slotsHint, const MenuPrompt *prompts,
                      size_t count) {
  canvas.begin(manager);
  canvas.piece(kAtlasChrome, 0.0F, 0.0F);
  drawHeader(selected);
  if (slotsHint) {
    canvas.text(texts.hint, kMenuTextKeysHint, kHintLeft, kFooterMiddle, Align::Left, kHintSize,
                Ink::Faded);
  }
  for (size_t i = 0; i < count && i < kMenuPromptsMost; ++i) {
    drawPrompt(texts.prompts[i], prompts[i]);
  }
  return canvas;
}

void drawMenuSlots(MenuCanvas &canvas, float x, float y, uint8_t item, uint8_t song) {
  canvas.text(texts.slots, kMenuTextButtons, x, y + kSlotsLabelMiddle, Align::Left, kSlotsLabelSize,
              Ink::Faded);
  const float top = y + kSlotsTop;
  canvas.piece(kAtlasSlotBar, x, top);
  for (uint32_t slot = 0; slot < kSlotCount; ++slot) {
    const uint32_t row = slot < kFirstRowSlots ? 0 : 1;
    const uint32_t column = row == 0 ? slot : slot - kFirstRowSlots;
    const float left =
        x + (row == 0 ? 0.0F : kMenuSlotBadge) + kMenuSlotPitch * static_cast<float>(column);
    const float slotTop = top + kMenuSlotRowPitch * static_cast<float>(row);
    const uint8_t heldSong = slotLink().songs[slot];
    // A song's slot shows the ocarina it is played on.
    const uint8_t held =
        heldSong != 0 ? guest::function<uint8_t (*)(uint32_t)>(kInventoryGetSlotItem)(kSlotOcarina)
                      : slotLink().items[slot];
    if (held == kSlotEmpty || held == kItemIconNone) {
      continue;
    }
    canvas.item(held, left + kSlotItemX, slotTop + kSlotItemY, kSlotItemSize, false);
    if (heldSong != 0 ? heldSong == song : held == item) {
      canvas.piece(kAtlasSlotRings[slot], left - kMenuSlotRing, slotTop - kMenuSlotRing);
    }
  }
}

} // namespace z3dmods::mm3d
