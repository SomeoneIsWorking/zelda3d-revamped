// The single-screen menus' frame, as the mockups draw it: the atlas's chrome under the header's
// tabs, the day and clock top right and the footer's prompts; and the slots every assigning tab
// shows.
#include "pause_menu.hpp"

#include "../common/guest.hpp"
#include "../common/menu_frame.hpp"
#include "choice_menu.hpp"
#include "gear_menu.hpp"
#include "item_menu.hpp"
#include "map_screen.hpp"
#include "menu_pointer.hpp"
#include "menu_text.hpp"
#include "options.hpp"
#include "slot_link.hpp"
#include "song_menu.hpp"
#include "symbols.hpp"
#include "top_touch_screen.hpp"
#include "ui_screens.hpp"

namespace z3dmods::mm3d {

// The game's UiScreenContext_StepChange, from hooks.s.
void stepScreensGame(void *context);

namespace {

// options.toml's menu_layout choices, in order.
inline constexpr uint8_t kSingleScreen = 1;
inline constexpr int32_t kTabText[kMenuTabCount] = {kMenuTextTabItems, kMenuTextTabMasks,
                                                    kMenuTextTabGear,  kMenuTextTabSongs,
                                                    kMenuTextTabMap,   kMenuTextTabNotebook};
inline constexpr int32_t kDayText[] = {kMenuTextDayOne, kMenuTextDayTwo, kMenuTextDayThree};
inline constexpr float kTabTextSize = 9.0F;
inline constexpr float kTitleTextSize = 11.0F;
inline constexpr float kHeaderMiddle = 16.0F;
// The clock's right edge, and the day's right edge left of the clock.
inline constexpr float kClockRight = 390.0F;
inline constexpr float kDayGap = 6.0F;
// The footer: the hint at the left, the prompts' buttons and words from the right.
inline constexpr float kFooterMiddle = 227.0F;
inline constexpr float kFooterTextSize = 10.0F;
inline constexpr float kHintLeft = 14.0F;
inline constexpr float kHintSize = 9.0F;
inline constexpr float kPromptTop = 222.0F;
inline constexpr float kPromptWordsGap = 3.0F;
inline constexpr float kPromptGap = 10.0F;
inline constexpr float kPromptIconSize = 13.0F;
// A button's icon sits this share of its size below its line's middle.
inline constexpr float kIconDrop = 0.13F;
// The buttons that step through the tabs, either side of them.
inline constexpr float kStepIconSize = 12.0F;
inline constexpr float kStepLeft = 7.0F;
inline constexpr float kStepRightGap = 1.0F;
inline constexpr float kRuleTop = 34.0F;
inline constexpr float kRuleHeight = 180.0F;
// The slots' label above the bar, and each slot's item over its circle.
inline constexpr float kSlotsLabelSize = 8.0F;
inline constexpr float kSlotsLabelMiddle = 5.0F;
inline constexpr float kSlotsTop = 12.0F;
inline constexpr float kSlotItemX = 10.0F;
inline constexpr float kSlotItemY = 8.0F;
inline constexpr float kSlotItemSize = 13.0F;
// The clock: SaveData.time's turn of the day from midnight, as hours and minutes.
inline constexpr uint32_t kDayTicks = 0x10000;
inline constexpr uint32_t kDayMinutes = 24 * 60;

constinit MenuCanvas canvas;

// The frame's texts, each kept with its own layout.
struct FrameTexts {
  MenuText tabs[kMenuTabCount];
  MenuText title;
  MenuText day;
  MenuText stepLeft;
  MenuText stepRight;
  MenuText hint;
  MenuText promptIcons[kMenuPromptsMost];
  MenuText prompts[kMenuPromptsMost];
  MenuText slots;
};
constinit FrameTexts texts;

// The footer's prompts as last drawn, which a click presses.
struct ShownPrompts {
  uint32_t buttons[kMenuPromptsMost]{};
  float lefts[kMenuPromptsMost]{};
  float rights[kMenuPromptsMost]{};
  size_t count = 0;
};
constinit ShownPrompts shown;
// The lone prompt's ground, as wide as its words last came out.
constinit float loneWidth = 0.0F;

// Where the slots were last drawn: their label's top left, while the frame drawn shows them.
struct ShownSlots {
  float x = 0.0F;
  float y = 0.0F;
  bool drawn = false;
};
constinit ShownSlots shownSlots;

HostDevice deviceInUse() {
  return static_cast<HostDevice>(slotLink().device);
}

bool keyboardInUse() {
  return deviceInUse() == HostDevice::Keyboard;
}

// The slots shown: the keyboard's eight, its keys 1 to 8, or with the pad all eleven.
uint32_t slotsShown() {
  return keyboardInUse() ? kMenuKeyboardSlots : kSlotCount;
}

// A slot's cell, from the slots' label at (x, y).
MenuSlotPlace slotPlace(float x, float y, uint32_t slot) {
  if (keyboardInUse()) {
    return menuKeyboardSlotPlace(x, y + kSlotsTop, slot, kMenuSlotPitch, kMenuSlotRowPitch,
                                 kMenuRuleRight);
  }
  return menuSlotPlace(x, y + kSlotsTop, slot, kMenuSlotPitch, kMenuSlotRowPitch, kMenuSlotBadge);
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

// A button's icon with its middle on `middle`.
void drawButton(MenuText &text, int32_t icon, float x, float middle, Align align, float size) {
  canvas.text(text, icon, x, middle - size * kIconDrop, align, size, Ink::Dark);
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

// The tabs L and R step through, in the header's order, with the screen each is drawn over: Gear
// and Songs share the Gear screen (gear_menu.hpp).
struct TabHost {
  MenuTab tab;
  uint32_t screen;
};
inline constexpr TabHost kTabHosts[] = {
    {MenuTab::Items, kUiScreenItems}, {MenuTab::Masks, kUiScreenMasks},
    {MenuTab::Gear, kUiScreenGear},   {MenuTab::Songs, kUiScreenGear},
    {MenuTab::Map, kUiScreenMap},     {MenuTab::Notebook, kUiScreenSchedule}};
inline constexpr int32_t kTabHostCount = sizeof(kTabHosts) / sizeof(kTabHosts[0]);

bool soaringMapUp() {
  return screens::active() == screens::at(kUiScreenMap) && soaring();
}

int32_t tabTakingShoulders() {
  if (soaringMapUp()) {
    return -1;
  }
  for (int32_t i = 0; i < kTabHostCount; ++i) {
    if (screens::active() == screens::at(kTabHosts[i].screen) &&
        (kTabHosts[i].screen != kUiScreenGear ||
         (kTabHosts[i].tab == MenuTab::Songs) == songMenuUp())) {
      return i;
    }
  }
  return -1;
}

bool tabOpens(int32_t tab) {
  return tab >= 0 && tab < kTabHostCount &&
         (kTabHosts[tab].tab != MenuTab::Notebook || notebookOwned());
}

bool itemScreen(const uint8_t *screen) {
  return screen == screens::at(kUiScreenItems) || screen == screens::at(kUiScreenMasks);
}

// Items and Masks wait for play's still background, which the game starts only on the way in from
// another screen: from one to the other without it the change would never end.
void prepareItemScreen(uint8_t *play) {
  uint8_t *background = play + kPlayPauseBackground;
  if (!guest::function<bool (*)(void *)>(kPauseBackgroundIsReady)(background)) {
    guest::function<void (*)(void *, uint32_t)>(kPauseBackgroundStart)(background, 0);
  }
}

void openTab(uint8_t *play, int32_t tab) {
  showSongs(kTabHosts[tab].tab == MenuTab::Songs);
  const uint8_t *next = screens::at(kTabHosts[tab].screen);
  if (itemScreen(next) && itemScreen(screens::active())) {
    prepareItemScreen(play);
  }
  if (screens::active() != screens::at(kTabHosts[tab].screen)) {
    screens::change(kTabHosts[tab].screen);
  }
}

int32_t tabOf(MenuTab tab) {
  int32_t index = 0;
  while (index < kTabHostCount - 1 && kTabHosts[index].tab != tab) {
    ++index;
  }
  return index;
}

// The header's tab under the point, or -1.
int32_t tabAt(const MenuPoint &at) {
  if (at.y < kMenuTabTop || at.y >= kMenuTabTop + kAtlasTabOn.height || at.x < kMenuTabLeft) {
    return -1;
  }
  const auto tab = static_cast<int32_t>((at.x - kMenuTabLeft) / kMenuTabPitch);
  const float left = kMenuTabLeft + kMenuTabPitch * static_cast<float>(tab);
  return tab < kTabHostCount && at.x < left + kAtlasTabOn.width ? tab : -1;
}

// The button of the footer's prompt under the point, half the gap round it.
uint32_t promptAt(const MenuPoint &at) {
  if (at.y < kPromptTop) {
    return 0;
  }
  for (size_t i = 0; i < shown.count; ++i) {
    if (at.x >= shown.lefts[i] - kPromptGap / 2.0F && at.x < shown.rights[i] + kPromptGap / 2.0F) {
      return shown.buttons[i];
    }
  }
  return 0;
}

// The Map screen is the game's map between our header and footer: the map takes the touches there.
bool mapTakes(const MenuPoint &at) {
  return at.y >= kMenuTabTop + kAtlasTabOn.height && (shown.count == 0 || at.y < kMenuFooterRule);
}

// A click on a footer's prompt presses its button.
void clickPrompts(uint8_t *play) {
  MenuPoint at{};
  if (!menuPress(at)) {
    return;
  }
  if (const uint32_t button = promptAt(at); button != 0) {
    takeMenuPress();
    guest::write(play, kPlayInputPressed, guest::read<uint32_t>(play, kPlayInputPressed) | button);
  }
}

// A click on the header's tabs or the footer's prompts; whether it changed the tab.
bool clickFrame(uint8_t *play, int32_t tab) {
  MenuPoint at{};
  if (!menuPress(at)) {
    return false;
  }
  if (const int32_t clicked = tabAt(at); clicked >= 0) {
    takeMenuPress();
    if (clicked == tab || !tabOpens(clicked)) {
      return false;
    }
    openTab(play, clicked);
    return true;
  }
  clickPrompts(play);
  return false;
}

} // namespace

bool readMenuTouch(void *status) {
  if (choiceUp()) {
    return readMenuPointer(status, nullptr);
  }
  if (singleScreenMenus() && soaringMapUp()) {
    return readMenuPointer(status, mapTakes);
  }
  if (!singleScreenMenus() && itemScreen(screens::active())) {
    return readMenuPointer(status, itemScreenTakes);
  }
  const int32_t tab = singleScreenMenus() ? tabTakingShoulders() : -1;
  if (tab < 0) {
    takeMenuPress();
    return false;
  }
  return readMenuPointer(status, kTabHosts[tab].tab == MenuTab::Map ? mapTakes : nullptr);
}

void updateMenuTabs() {
  uint8_t *play = screens::gameState();
  if (play == nullptr || screens::changing()) {
    return;
  }
  if (choiceUp()) {
    clickPrompts(play);
    clickChoice();
    return;
  }
  if (singleScreenMenus() && soaringMapUp()) {
    clickPrompts(play);
    return;
  }
  const int32_t tab = singleScreenMenus() ? tabTakingShoulders() : -1;
  if (tab >= 0 && clickFrame(play, tab)) {
    return;
  }
  if (tab >= 0) {
    // The pad's Menu closes the tabs, as it opened them.
    const uint32_t start = guest::read<uint32_t>(play, kPlayInputPressed);
    if ((start & kButtonStart) != 0) {
      guest::write(play, kPlayInputPressed, (start & ~kButtonStart) | kButtonB);
    }
  }
  if (tab >= 0 && kTabHosts[tab].tab == MenuTab::Map) {
    // A scales the local map for the touch screen; here that map has one size (minimap.cpp).
    guest::write(play, kPlayInputPressed,
                 guest::read<uint32_t>(play, kPlayInputPressed) & ~kButtonA);
  }
  if (tab >= 0 && kTabHosts[tab].tab == MenuTab::Items) {
    updateItemMenu(play, MenuTab::Items, kItemsUiScreen);
  } else if (tab >= 0 && kTabHosts[tab].tab == MenuTab::Masks) {
    updateItemMenu(play, MenuTab::Masks, kMasksUiScreen);
  } else {
    dropItem();
  }
  if (tab >= 0 && kTabHosts[tab].tab == MenuTab::Gear) {
    updateGearMenu(play);
  }
  updateSongMenu(play);
  if (tab < 0) {
    return;
  }
  // A press is one tab: buttonsPressed2 repeats while the button is held.
  const uint32_t pressed = guest::read<uint32_t>(play, kPlayInputPressed);
  if ((pressed & kButtonSelect) != 0 && kTabHosts[tab].tab == MenuTab::Notebook) {
    dropItem();
    openTab(play, tabOf(MenuTab::Map));
    return;
  }
  const int32_t step = (pressed & kButtonR) != 0 ? 1 : (pressed & kButtonL) != 0 ? -1 : 0;
  // Taken here, so the screen's own L and R (Items and Masks swap) do not run.
  guest::write(play, kPlayInputPressed,
               guest::read<uint32_t>(play, kPlayInputPressed) & ~(kButtonL | kButtonR));
  guest::write(play, kPlayInputPressed2,
               guest::read<uint32_t>(play, kPlayInputPressed2) & ~(kButtonL | kButtonR));
  if (step == 0) {
    return;
  }
  const int32_t next = tab + step;
  if (!tabOpens(next)) {
    return;
  }
  dropItem();
  openTab(play, next);
}

namespace screens {
constinit const uint8_t *heldChange = nullptr;
} // namespace screens

namespace {

using ScreenFn = void (*)(const uint8_t *screen, void *context);

void callScreen(const uint8_t *screen, uint32_t slot, void *context) {
  const auto *vtable = guest::read<const void *>(screen, 0);
  guest::read<ScreenFn>(vtable, slot * sizeof(uint32_t))(screen, context);
}

} // namespace

// UiScreenContext_StepChange, overridden (hooks.s). Game_Loop calls it alone, then changes the
// screen if the next one is ready and updates the active one. The menus' step belongs between
// those two, so the change is made here as the loop makes it, and one asked for in the step waits
// for the next: the loop would make it at once, with the screen not loaded.
void stepScreens(void *context) {
  if (screens::heldChange != nullptr) {
    if (guest::read<const uint8_t *>(context, kUiNextScreen) == nullptr) {
      guest::write(context, kUiNextScreen, screens::heldChange);
    }
    screens::heldChange = nullptr;
  }
  stepScreensGame(context);
  if (guest::read<uint8_t>(context, kUiReady) == 0 || guest::read<uint8_t>(context, kUiOpen) == 0) {
    return;
  }
  if (const auto *next = guest::read<const uint8_t *>(context, kUiNextScreen); next != nullptr) {
    if (const auto *left = guest::read<const uint8_t *>(context, kUiActiveScreen);
        left != nullptr) {
      callScreen(left, kUiScreenCloseSlot, context);
    }
    guest::write(context, kUiActiveScreen, next);
    callScreen(next, kUiScreenOpenSlot, context);
    guest::write<const uint8_t *>(context, kUiNextScreen, nullptr);
  }
  updateMenuTabs();
  screens::heldChange = guest::read<const uint8_t *>(context, kUiNextScreen);
  guest::write<const uint8_t *>(context, kUiNextScreen, nullptr);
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

namespace {

// The glyphs a clock digit apart, a gap of `gap` digits before glyph `gapBefore` and after it.
float drawGlyphs(MenuCanvas &canvas, const AtlasPiece *const *glyphs, size_t count, float x,
                 float middle, float scale, size_t gapBefore = SIZE_MAX, float gap = 0.0F) {
  for (size_t i = 0; i < count; ++i) {
    x += i == gapBefore ? kMenuClockDigit * scale * gap : 0.0F;
    canvas.piece(*glyphs[i], x, middle - kAtlasColon.height * scale / 2.0F,
                 glyphs[i]->width * scale, glyphs[i]->height * scale);
    x += kMenuClockDigit * scale;
    x += i == gapBefore ? kMenuClockDigit * scale * gap : 0.0F;
  }
  return x;
}

} // namespace

float drawMenuTime(MenuCanvas &canvas, uint32_t minutes, float x, float middle, float scale) {
  const AtlasPiece *glyphs[5];
  return drawGlyphs(canvas, glyphs, timeGlyphs(minutes, glyphs), x, middle, scale);
}

float drawMenuCount(MenuCanvas &canvas, uint32_t count, uint32_t capacity, float x, float middle,
                    float scale) {
  const AtlasPiece *glyphs[7];
  size_t used = menuNumberGlyphs(count, kAtlasDigits, glyphs);
  if (capacity == 0) {
    return drawGlyphs(canvas, glyphs, used, x, middle, scale);
  }
  const size_t slash = used;
  glyphs[used++] = &kAtlasSlash;
  used += menuNumberGlyphs(capacity, kAtlasDigits, glyphs + used);
  return drawGlyphs(canvas, glyphs, used, x, middle, scale, slash, 0.4F);
}

bool singleScreenMenus() {
  return options().menuLayout == kSingleScreen;
}

namespace {

void drawHeader(MenuTab selected) {
  for (size_t i = 0; i < kMenuTabCount; ++i) {
    const float left = kMenuTabLeft + kMenuTabPitch * static_cast<float>(i);
    const bool lit = i == static_cast<size_t>(selected);
    canvas.piece(lit ? kAtlasTabOn : kAtlasTabOff, left, kMenuTabTop);
    canvas.text(texts.tabs[i], kTabText[i], left + kAtlasTabOn.width / 2.0F, kHeaderMiddle,
                Align::Centre, kTabTextSize, lit ? Ink::Paper : Ink::Dark);
  }
  // A finger taps the tabs themselves.
  if (deviceInUse() != HostDevice::Touch) {
    drawButton(texts.stepLeft, kMenuTextButtonL, kStepLeft, kHeaderMiddle, Align::Left,
               kStepIconSize);
    drawButton(texts.stepRight, kMenuTextButtonR,
               kMenuTabLeft + kMenuTabPitch * static_cast<float>(kMenuTabCount) + kStepRightGap,
               kHeaderMiddle, Align::Left, kStepIconSize);
  }
  drawClock();
}

void drawTitle(int32_t title) {
  canvas.text(texts.title, title, kHintLeft, kHeaderMiddle, Align::Left, kTitleTextSize, Ink::Dark);
  drawClock();
}

} // namespace

namespace {

// The frame below its header, over a picture the game draws as wide as the screen: the backdrop
// and the panel's gold line down both sides, and the footer's paper inside the panel's foot.
void drawPictureSurround() {
  // The panel's own line (tools/z3dmods/menu_atlas.py PANEL_BORDER).
  constexpr float kBorder = 2.0F;
  constexpr float kRight = kTopWidth - kMenuPanelInset;
  constexpr float kFoot = kTopHeight - kMenuPanelInset;
  constexpr float kCornerTop = kFoot - kMenuPanelCorner;
  canvas.piece(kAtlasDark, 0.0F, kMenuHeaderRule, kMenuPanelInset, kTopHeight - kMenuHeaderRule);
  canvas.piece(kAtlasDark, kRight, kMenuHeaderRule, kMenuPanelInset, kTopHeight - kMenuHeaderRule);
  canvas.piece(kAtlasDark, 0.0F, kMenuFooterRule, kTopWidth, kTopHeight - kMenuFooterRule);
  canvas.piece(kAtlasRule, kMenuPanelInset, kMenuHeaderRule, kBorder,
               kMenuFooterRule - kMenuHeaderRule);
  canvas.piece(kAtlasRule, kRight - kBorder, kMenuHeaderRule, kBorder,
               kMenuFooterRule - kMenuHeaderRule);
  const float xs[] = {kMenuPanelInset, kMenuPanelInset + kMenuPanelCorner,
                      kRight - kMenuPanelCorner, kRight};
  const float ys[] = {kMenuFooterRule, kCornerTop, kFoot};
  for (size_t row = 0; row < 2; ++row) {
    for (size_t column = 0; column < 3; ++column) {
      canvas.piece(*kFrameArt.slices[row + 1][column], xs[column], ys[row],
                   xs[column + 1] - xs[column], ys[row + 1] - ys[row]);
    }
  }
  canvas.piece(kAtlasRule, kMenuPanelInset, kMenuFooterRule - 0.5F, kRight - kMenuPanelInset, 1.0F);
}

// The prompts, the last one's words ending at the clock's right edge.
void drawFooter(const MenuPrompt *prompts, size_t count) {
  shown.count = count < kMenuPromptsMost ? count : kMenuPromptsMost;
  shownSlots.drawn = false;
  float right = kClockRight;
  for (size_t i = shown.count; i-- > 0;) {
    const float width = canvas.text(texts.prompts[i], prompts[i].message, right, kFooterMiddle,
                                    Align::Right, kFooterTextSize, Ink::Dark);
    const float left = right - width - kPromptWordsGap - kPromptIconSize;
    drawButton(texts.promptIcons[i], prompts[i].icon, left, kFooterMiddle, Align::Left,
               kPromptIconSize);
    shown.buttons[i] = prompts[i].button;
    shown.lefts[i] = left;
    shown.rights[i] = right;
    right = left - kPromptGap;
  }
}

} // namespace

void drawMapFrame(void *manager, void *page, uint32_t after, int32_t title,
                  const MenuPrompt *prompts, size_t count, bool paper) {
  canvas.begin(manager, after);
  if (paper) {
    // Last in the queue before the floors' (minimap.cpp), so over Termina and under them.
    canvas.into(kDrawQueueTop1, kLayoutDrawOrders - 2);
    canvas.piece(*kFrameArt.slices[1][1], kMenuPanelInset, kMenuHeaderRule,
                 kTopWidth - 2.0F * kMenuPanelInset, kMenuFooterRule - kMenuHeaderRule);
    canvas.into(kDrawQueueTop3, after);
  }
  if (count > 0) {
    drawPictureSurround();
  }
  drawFooter(prompts, count);
  canvas.layout(page);
  drawMenuFrame(canvas, kFrameArt, kMenuHeaderRule + 0.5F, false, false);
  if (title != 0) {
    drawTitle(title);
  } else {
    drawHeader(MenuTab::Map);
  }
}

MenuCanvas &beginMenu(void *manager, MenuTab selected, int32_t hint, const MenuPrompt *prompts,
                      size_t count) {
  canvas.begin(manager);
  drawMenuFrame(canvas, kFrameArt, kTopHeight, true, true);
  drawHeader(selected);
  if (hint != 0) {
    canvas.text(texts.hint, hint, kHintLeft, kFooterMiddle, Align::Left, kHintSize,
                hint == kMenuTextTakenHint ? Ink::Dark : Ink::Faded);
  }
  drawFooter(prompts, count);
  return canvas;
}

MenuCanvas &beginAssignMenu(void *manager, MenuTab selected, bool taken, bool takeable,
                            const MenuPrompt *more) {
  MenuPrompt prompts[kMenuPromptsMost];
  size_t count = 0;
  int32_t hint = 0;
  if (taken) {
    hint = kMenuTextTakenHint;
    prompts[count++] = {kMenuTextButtonA, kMenuTextCancel, kButtonA};
  } else {
    if (keyboardInUse()) {
      hint = kMenuTextKeysHint;
    } else if (takeable) {
      prompts[count++] = {kMenuTextButtonA, kMenuTextTake, kButtonA};
    }
    if (more != nullptr) {
      prompts[count++] = *more;
    }
    prompts[count++] = kMenuClose;
  }
  return beginMenu(manager, selected, hint, prompts, count);
}

MenuCanvas &beginChoice(void *manager, int32_t title, const MenuPrompt *prompts, size_t count) {
  canvas.begin(manager);
  drawMenuFrame(canvas, kFrameArt, kTopHeight, true, true);
  drawTitle(title);
  drawFooter(prompts, count);
  return canvas;
}

float drawLonePrompt(void *manager, uint32_t after, const MenuPrompt &prompt, float x,
                     float middle) {
  constexpr float kPad = 4.0F;
  canvas.begin(manager, after);
  const float words = x + kPad + kPromptIconSize + kPromptWordsGap;
  canvas.piece(kAtlasTabOn, x, middle - kAtlasTabOn.height / 2.0F, loneWidth, kAtlasTabOn.height);
  drawButton(texts.promptIcons[0], prompt.icon, x + kPad, middle, Align::Left, kPromptIconSize);
  const float width = canvas.text(texts.prompts[0], prompt.message, words, middle, Align::Left,
                                  kFooterTextSize, Ink::Paper);
  loneWidth = words + width + kPad - x;
  return x + loneWidth;
}

void drawPictureFrame(void *manager, const MenuPrompt *prompts, size_t count) {
  canvas.begin(manager);
  drawMenuFrame(canvas, kFrameArt, kMenuHeaderRule + 0.5F, false, false);
  drawHeader(MenuTab::Gear);
  drawPictureSurround();
  drawFooter(prompts, count);
}

void drawMenuCell(MenuCanvas &canvas, float left, float top, float size, bool filled,
                  bool selected) {
  canvas.piece(filled ? kAtlasCell : kAtlasCellEmpty, left, top, size, size);
  if (selected) {
    canvas.piece(kAtlasCursor, left - kMenuCursorGrow, top - kMenuCursorGrow,
                 size + 2.0F * kMenuCursorGrow, size + 2.0F * kMenuCursorGrow);
  }
}

void drawMenuRule(MenuCanvas &canvas, float x) {
  canvas.piece(kAtlasRule, x, kRuleTop, 1.0F, kRuleHeight);
}

void drawMenuSlots(MenuCanvas &canvas, float x, float y, uint8_t item, uint8_t song) {
  canvas.text(texts.slots, kMenuTextButtons, x, y + kSlotsLabelMiddle, Align::Left, kSlotsLabelSize,
              Ink::Faded);
  shownSlots = {x, y, true};
  if (!keyboardInUse()) {
    canvas.piece(kAtlasSlotBar, x, y + kSlotsTop);
  }
  for (uint32_t slot = 0; slot < slotsShown(); ++slot) {
    const MenuSlotPlace place = slotPlace(x, y, slot);
    const float left = place.left;
    const float slotTop = place.top;
    if (keyboardInUse()) {
      canvas.piece(kAtlasSlotKeys[slot], left, slotTop);
    }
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
      canvas.piece(keyboardInUse() ? kAtlasSlotRingSquare : kAtlasSlotRings[slot],
                   left - kMenuSlotRing, slotTop - kMenuSlotRing);
    }
  }
}

uint32_t clickedMenuSlots() {
  MenuPoint at{};
  if (!shownSlots.drawn || !menuPress(at)) {
    return 0;
  }
  for (uint32_t slot = 0; slot < slotsShown(); ++slot) {
    const MenuSlotPlace place = slotPlace(shownSlots.x, shownSlots.y, slot);
    if (at.x >= place.left && at.x < place.left + kMenuSlotPitch && at.y >= place.top &&
        at.y < place.top + kMenuSlotRowPitch) {
      takeMenuPress();
      return 1U << slot;
    }
  }
  return 0;
}

} // namespace z3dmods::mm3d
