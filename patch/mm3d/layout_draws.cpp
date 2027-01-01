// The screens' draws overridden at their entries, and LayoutDrawManager_Draw: each draw is the
// game's, run with the layouts its screen holds named, and a layout it queues that is one of them
// goes to ours (layout_draws.hpp) instead of straight to the game's queue. Ours run outside the
// scope, so their own queueing is the game's.
#include "layout_draws.hpp"

#include "../common/guest.hpp"
#include "choice_menu.hpp"
#include "pause_menu.hpp"
#include "slot_link.hpp"
#include "symbols.hpp"
#include "top_touch_screen.hpp"

#include <stddef.h>
#include <stdint.h>

namespace z3dmods::mm3d {

using LayoutDrawFn = void (*)(void *manager, void *layout, int32_t queue, int32_t order);
using DrawFn = void (*)(void *, void *, void *, void *);

// The game's draws, from hooks.s.
void drawMessageWindowGame(void *, void *, void *, void *);
void drawMapScreenGame(void *, void *, void *, void *);
void drawItemScreenGame(void *, void *, void *, void *);
void drawMaskScreenGame(void *, void *, void *, void *);
void drawItemCursorsGame(void *, void *, void *, void *);
void drawItemScreenBaseGame(void *, void *, void *, void *);
void drawGearScreenGame(void *, void *, void *, void *);
void drawPresentItemGame(void *, void *, void *, void *);
void drawPresentMaskGame(void *, void *, void *, void *);
void drawPresentPhotoGame(void *, void *, void *, void *);
void drawLapTimeGame(void *, void *, void *, void *);
void drawOcarinaScreenGame(void *, void *, void *, void *);
void drawTitleScreenGame(void *, void *, void *, void *);
void drawFileSelectScreenGame(void *, void *, void *, void *);

namespace {

// A layout pointer the screen holds at `field`, or `count` of them in a row, and its drawer.
struct Site {
  uint32_t field;
  uint32_t count;
  LayoutDrawFn draw;
};

// The draw running: the object holding its layouts and their sites.
struct Scope {
  uintptr_t holder;
  const Site *sites;
  size_t count;
};

constinit Scope scope = {};

constexpr Site kMessageSites[] = {{kMessageMgrWindow, 1, drawMessageWindow}};
constexpr Site kMapSites[] = {{kMapScreenPage, 1, drawMapPage},
                              {kMapScreenInfo, 1, drawMapInfo},
                              {kMapScreenTitleBar, 1, drawTitleBar}};
constexpr Site kItemSites[] = {{kItemScreenPage, 1, drawItemsPage},
                               {kItemScreenCells, kItemScreenItemCells, drawItemCell}};
constexpr Site kMaskSites[] = {{kItemScreenPage, 1, drawMasksPage},
                               {kItemScreenCells, kItemScreenMaskCells, drawItemCell}};
constexpr Site kCursorSites[] = {{kItemScreenCursors, 2, drawItemCursor}};
constexpr Site kBaseSites[] = {{kItemScreenTitleBar, 1, drawTitleBar},
                               {kItemScreenTopDim, 1, drawItemBackdrop},
                               {kItemScreenUnk68, 1, drawItemBase},
                               {kItemScreenUnk70, 1, drawItemBase},
                               {kItemScreenButtonIcons, 4, skipItemButtonIcon},
                               {kItemScreenHeld, 2, drawItemBase}};
constexpr Site kGearSites[] = {{kGearScreenTitleBar, 1, drawTitleBar},
                               {kGearScreenPage, 1, drawGearPage},
                               {kGearScreenCursor, 1, drawGearCursor}};
constexpr Site kPresentItemSites[] = {{kPresentPage, 1, drawPresentItem},
                                      {kPresentBackground, 1, skipLayout},
                                      {kPresentCursors, 2, skipLayout},
                                      {kPresentItemCells, kPresentItemCellCount, skipLayout}};
constexpr Site kPresentMaskSites[] = {{kPresentPage, 1, drawPresentMask},
                                      {kPresentBackground, 1, skipLayout},
                                      {kPresentCursors, 2, skipLayout},
                                      {kPresentMaskCells, kPresentMaskCellCount, skipLayout}};
constexpr Site kPresentPhotoSites[] = {{kPresentPage, 1, drawPresentPhoto},
                                       {kPresentBackground, 1, skipLayout},
                                       {kPresentCursors, 2, skipLayout},
                                       {kPresentPhotoBackdrop, 1, drawPresentPhoto}};
constexpr Site kLapTimeSites[] = {{kLapTimePage, 1, drawLapTime},
                                  {kLapTimeBackground, 1, skipLayout}};
// The app draws the ocarina's screen (app/src/ocarina_screen.hpp).
constexpr Site kOcarinaSites[] = {{kOcarinaScreenPlayLayout, 1, skipLayout},
                                  {kOcarinaScreenListLayout, 1, skipLayout},
                                  {kOcarinaScreenCursor, 1, skipLayout}};
constexpr Site kTitleSites[] = {{kTitlePressStart, 1, drawTitlePressStart}};
constexpr Site kFileSites[] = {{kFileSelectDetails, 1, drawFileDetails},
                               {kFileSelectTitleBar, 1, skipLayout},
                               {kFileSelectFiles, 1, drawFileList},
                               {kFileSelectDialogs, 1, drawFileDialogs}};

// The game's draw with `holder`'s sites named, the outer draw's put back after.
template <size_t N>
void within(uintptr_t holder, const Site (&sites)[N], DrawFn game, void *a, void *b, void *c,
            void *d) {
  const Scope outer = scope;
  scope = {holder, sites, N};
  game(a, b, c, d);
  scope = outer;
}

uintptr_t holder(void *screen) {
  return reinterpret_cast<uintptr_t>(screen);
}

} // namespace

// File select's title bar too, which the list replaces.
void skipLayout(void * /*manager*/, void * /*layout*/, int32_t /*queue*/, int32_t /*order*/) {
}

// LayoutDrawManager_Draw overridden: a layout of the running draw's sites goes to its drawer.
void drawLayout(void *manager, void *layout, int32_t queue, int32_t order) {
  const Scope running = scope;
  const auto target = reinterpret_cast<uintptr_t>(layout);
  for (size_t s = 0; s < running.count; ++s) {
    const Site &site = running.sites[s];
    for (uint32_t i = 0; i < site.count; ++i) {
      if (guest::read<uintptr_t>(running.holder + site.field + i * sizeof(uint32_t)) == target) {
        scope = {};
        site.draw(manager, layout, queue, order);
        scope = running;
        return;
      }
    }
  }
  drawLayoutGame(manager, layout, queue, order);
}

// The draws overridden; each passes its arguments on unchanged.
void drawMessageMgrWindow(void *a, void *b, void *c, void *d) {
  const auto manager = reinterpret_cast<uintptr_t>(guest::function<void *(*)()>(kMessageMgrGet)());
  within(manager, kMessageSites, drawMessageWindowGame, a, b, c, d);
}

void drawMapScreen(void *a, void *b, void *c, void *d) {
  const uint32_t first = sceneModelCount();
  within(holder(a), kMapSites, drawMapScreenGame, a, b, c, d);
  if (roomUp() && sceneModelCount() != first) {
    surroundMap();
  }
}

void drawItemScreen(void *a, void *b, void *c, void *d) {
  within(holder(a), kItemSites, drawItemScreenGame, a, b, c, d);
}

void drawMaskScreen(void *a, void *b, void *c, void *d) {
  within(holder(a), kMaskSites, drawMaskScreenGame, a, b, c, d);
}

void drawItemCursors(void *a, void *b, void *c, void *d) {
  within(holder(a), kCursorSites, drawItemCursorsGame, a, b, c, d);
}

void drawItemScreenBase(void *a, void *b, void *c, void *d) {
  within(holder(a), kBaseSites, drawItemScreenBaseGame, a, b, c, d);
}

void drawGearScreen(void *a, void *b, void *c, void *d) {
  within(holder(a), kGearSites, drawGearScreenGame, a, b, c, d);
}

void drawPresentItemScreen(void *a, void *b, void *c, void *d) {
  within(holder(a), kPresentItemSites, drawPresentItemGame, a, b, c, d);
}

void drawPresentMaskScreen(void *a, void *b, void *c, void *d) {
  within(holder(a), kPresentMaskSites, drawPresentMaskGame, a, b, c, d);
}

void drawPresentPhotoScreen(void *a, void *b, void *c, void *d) {
  within(holder(a), kPresentPhotoSites, drawPresentPhotoGame, a, b, c, d);
}

void drawLapTimeScreen(void *a, void *b, void *c, void *d) {
  within(holder(a), kLapTimeSites, drawLapTimeGame, a, b, c, d);
}

void drawOcarinaScreen(void *a, void *b, void *c, void *d) {
  within(holder(a), kOcarinaSites, drawOcarinaScreenGame, a, b, c, d);
}

void drawTitleScreen(void *a, void *b, void *c, void *d) {
  within(holder(a), kTitleSites, drawTitleScreenGame, a, b, c, d);
}

// File select, or its background alone while the app's keyboard asks for a file's name over it
// (asked_name.cpp).
void drawFileSelectScreen(void *a, void *b, void *c, void *d) {
  if (slotLink().name_asked != 0) {
    drawLayoutGame(guest::function<void *(*)()>(kLayoutDrawManagerGet)(),
                   guest::read<void *>(a, kFileSelectBackground), kDrawQueueTopBack, 1);
    return;
  }
  within(holder(a), kFileSites, drawFileSelectScreenGame, a, b, c, d);
}

} // namespace z3dmods::mm3d
