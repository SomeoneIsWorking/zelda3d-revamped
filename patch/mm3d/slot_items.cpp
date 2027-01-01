// Item slots: the player's eleven slots, each an inventory slot, a song or the song list, kept in
// equipment bytes the game leaves alone. The app says which slots are held (slot_link.hpp); a held
// slot's item is put on one of the game's four item buttons and that button pressed for the player;
// the ocarina and a song's slot press the game's ocarina button, and a song is then played on it
// (song_sequence.hpp); the song list's slot opens the Songs tab (song_menu.hpp). The buttons get
// the game's own items back while the Items or Masks screen is up and before a save.
#include "../common/guest.hpp"
#include "../common/heard_songs.hpp"
#include "../common/slots.hpp"
#include "../common/song_sequence.hpp"
#include "choice_menu.hpp"
#include "game.hpp"
#include "item_menu.hpp"
#include "ocarina_songs.hpp"
#include "pad_commands.hpp"
#include "pause_menu.hpp"
#include "song_menu.hpp"
#include "play_update.hpp"
#include "symbols.hpp"
#include "ui_screens.hpp"

#include <stdint.h>

namespace z3dmods::mm3d {
namespace {

// A slot's value, seven bits: an inventory slot, a song list entry from kFirstSong on (the list
// itself after the songs), or nothing.
using Slots = SlotTable<7>;
constexpr uint8_t kNoValue = Slots::kNone;
constexpr uint8_t kFirstSong = 0x40;
constexpr uint8_t kSongList = kFirstSong + songs::kSongList;

// One of the game's item buttons the slots use: its place in the equipment's first row, and what
// presses it: a pad button, or one of the touch screen's.
struct Lane {
  uint8_t button;
  uint32_t pad;
  uint8_t touch;
};
// The touch screen's two first: the pad cannot press them, so the game's own X and Y keep theirs
// longest.
constexpr Lane kLanes[] = {
    {kEquipButtonI, 0, kTouchButtonI},
    {kEquipButtonII, 0, kTouchButtonII},
    {kEquipButtonX, kButtonX, 0},
    {kEquipButtonY, kButtonY, 0},
};
constexpr uint32_t kLaneCount = sizeof(kLanes) / sizeof(kLanes[0]);
constexpr uint32_t kRowButtons = 5;

// The slots by number, as the app's pad table presses them (app/src/pad_input.cpp).
constexpr uint32_t kSlotY = 0;
constexpr uint32_t kSlotB = 1;
constexpr uint32_t kSlotRB = 2;
constexpr uint32_t kSlotUp = 3;
constexpr uint32_t kSlotDown = 5;

// What the patch keeps in the save: a marker, then the slots. Its bytes are the item-slot bytes
// of the equipment's rows 1 to 3 from Y to II, which the game never reads (decomp docs/items.md).
struct Store {
  uint8_t marker;
  uint8_t table[Slots::bytesFor(kSlotCount)];
};
constexpr uint32_t kStoreRows = 3;
constexpr uint32_t kStoreColumns = kRowButtons - 1;
static_assert(sizeof(Store) <= kStoreRows * kStoreColumns);
constexpr uint8_t kStoreMarker = 0x5A;

constexpr uint32_t kNoteButtons[kSongNotes] = {kButtonL, kButtonR, kButtonY, kButtonX, kButtonA};
// The Song of Time ends the three days without a question, so its slot plays only once held this
// many updates, half a second.
constexpr uint8_t kHoldUpdates = 15;
constexpr uint32_t kItemGridColumns = 5;
constexpr uint32_t kMaskGridColumns = 6;

// Whether `screen` is one the player pauses into, which B closes.
bool pauseScreenUp(const uint8_t *screen) {
  constexpr uint32_t kPauseScreens[] = {kUiScreenItems, kUiScreenMasks,    kUiScreenGear,
                                        kUiScreenMap,   kUiScreenSchedule, kUiScreenOcarina};
  for (const uint32_t index : kPauseScreens) {
    if (screen == screens::at(index)) {
      return true;
    }
  }
  return songMenuUp();
}

class SlotItems {
public:
  void update(void *play) {
    volatile SlotLink &link = slotLink();
    const uint16_t held = link.held;
    const auto pressed =
        static_cast<uint16_t>((held & static_cast<uint16_t>(~held_)) | clickedMenuSlots());
    held_ = held;
    link.beat = static_cast<uint8_t>(link.beat + 1);
    // Written once an update: the app may read the block while the game is inside it.
    PadMode mode = PadMode::ByName;
    for (uint32_t slot = 0; slot < kSlotCount; ++slot) {
      if (((held >> slot) & 1U) == 0) {
        charge_[slot] = 0;
      }
    }
    auto *common = reinterpret_cast<uint8_t *>(kCommonData);
    if (guest::read<int32_t>(common, kGameMode) != kGameModeNormal) {
      // The title screen: the next file loads with its own items on the buttons.
      lanes_ = {};
      applied_ = 0;
      waiting_ = 0;
      link.slots_drawn = 0;
      link.screen_up = 0;
      link.text_up = 0;
      link.learned_songs = 0;
      link.ocarina = static_cast<uint8_t>(OcarinaState::Away);
      link.mode = static_cast<uint8_t>(mode);
      return;
    }
    uint8_t *save = common + kCommonSave;
    Store store = load(save);
    if (store.marker != kStoreMarker) {
      seed(store, save);
    }
    Slots table(store.table);
    const uint8_t *screen = screens::active();
    bool editing = false;
    // The single-screen tabs and the song list draw the slots (pause_menu.cpp drawMenuSlots).
    bool drawn = false;
    const bool items = screen == screens::at(kUiScreenItems);
    if (items || screen == screens::at(kUiScreenMasks)) {
      editing = true;
      drawn = singleScreenMenus();
      mode = drawn ? tabMode(itemTaken(), held) : PadMode::Assign;
      const uint8_t value =
          items ? cellUnderCursor(screen, save, kSaveItemGrid, kItemGridColumns, 0)
                : cellUnderCursor(screen, save, kSaveMaskGrid, kMaskGridColumns, kMaskSlotsFirst);
      if (pressed != 0) {
        table.assign(0, kSlotCount, pressed, value);
        assigned_ = true;
        dropItem();
      }
    } else if (screen == screens::at(kUiScreenOcarina)) {
      putSong(save, table);
    } else if (songMenuUp()) {
      drawn = true;
      mode = tabMode(songTaken(), held);
      if (pressed != 0) {
        const int32_t entry = songMenuEntry();
        table.assign(0, kSlotCount, pressed,
                     entry < 0 ? kNoValue
                     : entry == static_cast<int32_t>(songs::kOcarina)
                         ? static_cast<uint8_t>(kSlotOcarina)
                         : static_cast<uint8_t>(kFirstSong + entry));
        assigned_ = true;
        dropSong();
      }
    } else if (choiceUp() || screen == screens::at(kUiScreenGear) ||
               screen == screens::at(kUiScreenMap) || screen == screens::at(kUiScreenSchedule)) {
      mode = PadMode::Menu;
    } else if (screen == screens::at(kUiScreenMain)) {
      mode = PadMode::Play;
    }
    drop(save, table);
    if (editing) {
      // The screens that assign the game's own buttons show and change the game's own items.
      unapply(save);
    } else {
      apply(save, table);
      if (mode == PadMode::Play && inPlainPlay(play)) {
        use(play, save, table, held, pressed);
        playRequested(save);
      }
    }
    playNotes(screen, save, guest::read<uint32_t>(play, kPlayInputHeld));
    keep(save, store);
    publish(save, table);
    link.slots_drawn = drawn ? 1 : 0;
    link.screen_up = pauseScreenUp(screen) ? 1 : 0;
    // A person's choice of an item has the screen, over the text that asks for it.
    link.text_up = textUp(play) && !choiceUp() ? 1 : 0;
    link.ocarina = static_cast<uint8_t>(ocarinaState(screen));
    link.mode = static_cast<uint8_t>(mode);
  }

  // A tab reads the pad by name but for the slot's button that assigns what is taken, until that
  // button is let go: B would close the tab.
  PadMode tabMode(bool taken, uint16_t held) {
    assigned_ = assigned_ && held != 0;
    return taken || assigned_ ? PadMode::Assign : PadMode::Menu;
  }

  // Plays a learned song list entry once play is back (the Songs tab's Play).
  void request(uint32_t entry) {
    requested_ = entry;
  }

  // Other arrows on every button and lane slot that has `from`. Both are inventory slots, and for
  // the bow and its arrows also the items in them.
  void changeArrows(uint8_t from, uint8_t to) {
    uint8_t *save = reinterpret_cast<uint8_t *>(kCommonData) + kCommonSave;
    Store store = load(save);
    Slots table(store.table);
    for (uint32_t lane = 0; lane < kLaneCount; ++lane) {
      const uint8_t slot = lanes_.slot(lane);
      if (slot != kSlotEmpty && table.get(slot) == from) {
        table.set(slot, to);
      }
      const uint8_t button = kLanes[lane].button;
      if (buttonSlots(save)[button] == from) {
        buttonSlots(save)[button] = to;
        buttonItems(save)[button] = itemIn(save, to);
      }
    }
    keep(save, store);
  }

  // A saved file has the game's own items on the buttons, so it reads the same without the patch.
  void beforeSave() {
    unapply(reinterpret_cast<uint8_t *>(kCommonData) + kCommonSave);
  }

private:
  static volatile uint8_t *storeByte(uint8_t *save, uint32_t index) {
    return reinterpret_cast<volatile uint8_t *>(save + kSaveEquipment + kEquipButtonSlots +
                                                (1 + index / kStoreColumns) * kRowButtons + 1 +
                                                index % kStoreColumns);
  }

  static Store load(uint8_t *save) {
    Store store{};
    auto *bytes = reinterpret_cast<uint8_t *>(&store);
    for (uint32_t index = 0; index < sizeof(Store); ++index) {
      bytes[index] = *storeByte(save, index);
    }
    return store;
  }

  static void keep(uint8_t *save, const Store &store) {
    const auto *bytes = reinterpret_cast<const uint8_t *>(&store);
    for (uint32_t index = 0; index < sizeof(Store); ++index) {
      *storeByte(save, index) = bytes[index];
    }
  }

  static volatile uint8_t *buttonItems(uint8_t *save) {
    return reinterpret_cast<volatile uint8_t *>(save + kSaveEquipment + kEquipButtonItems);
  }

  static volatile uint8_t *buttonSlots(uint8_t *save) {
    return reinterpret_cast<volatile uint8_t *>(save + kSaveEquipment + kEquipButtonSlots);
  }

  static uint8_t itemIn(const uint8_t *save, uint8_t inventorySlot) {
    return inventorySlot < kInventorySlots ? guest::read<uint8_t>(save, kSaveItems + inventorySlot)
                                           : static_cast<uint8_t>(kItemNone);
  }

  // A file new to the slots: the items on the game's four buttons, and the ocarina on Down.
  static void seed(Store &store, uint8_t *save) {
    Slots table(store.table);
    for (uint32_t slot = 0; slot < kSlotCount; ++slot) {
      table.set(slot, kNoValue);
    }
    constexpr uint8_t kFrom[][2] = {{kSlotY, kEquipButtonY},
                                    {kSlotB, kEquipButtonX},
                                    {kSlotRB, kEquipButtonI},
                                    {kSlotUp, kEquipButtonII}};
    bool ocarina = false;
    for (const auto &[slot, button] : kFrom) {
      const uint8_t inventorySlot = buttonSlots(save)[button];
      if (inventorySlot < kInventorySlots) {
        table.set(slot, inventorySlot);
        ocarina = ocarina || inventorySlot == kSlotOcarina;
      }
    }
    if (!ocarina) {
      table.set(kSlotDown, kSlotOcarina);
    }
    store.marker = kStoreMarker;
  }

  // The Items or Masks screen: the slot value of the cell under the cursor; none on an empty
  // cell and on the item buttons' column.
  static uint8_t cellUnderCursor(const uint8_t *screen, const uint8_t *save, uint32_t grid,
                                 uint32_t columns, uint32_t firstSlot) {
    const int32_t column = guest::read<int8_t>(screen, kItemScreenCursorColumn);
    const int32_t row = guest::read<int8_t>(screen, kItemScreenCursorRow);
    if (column < 0 || static_cast<uint32_t>(column) >= columns || row < 0) {
      return kNoValue;
    }
    const uint32_t inventorySlot =
        firstSlot + guest::read<uint8_t>(save, grid + static_cast<uint32_t>(row) * columns +
                                                   static_cast<uint32_t>(column));
    return inventorySlot < kInventorySlots &&
                   itemIn(save, static_cast<uint8_t>(inventorySlot)) != kItemNone
               ? static_cast<uint8_t>(inventorySlot)
               : kNoValue;
  }

  // The song the app's list puts on a slot, by its row of the song table.
  static void putSong(const uint8_t *save, Slots &table) {
    volatile SlotLink &link = slotLink();
    const uint32_t row = link.song_put[0];
    const uint32_t slot = link.song_put[1];
    link.song_put[0] = 0;
    for (uint32_t entry = 0; row != 0 && slot < kSlotCount && entry < kOcarinaListSongCount;
         ++entry) {
      if (songs::learnedRow(save, entry) == row - 1) {
        table.assign(0, kSlotCount, 1U << slot, static_cast<uint8_t>(kFirstSong + entry));
        return;
      }
    }
  }

  static bool isSong(uint8_t value) {
    return value >= kFirstSong && value < kSongList;
  }

  // Whether a slot value presses the game's ocarina button instead of an item button.
  static bool onOcarina(uint8_t value) {
    return value == kSlotOcarina || isSong(value);
  }

  // Whether a slot value goes on one of the game's item buttons.
  static bool onLane(uint8_t value) {
    return value < kFirstSong;
  }

  // The item a slot value uses now: a bottle's contents change, and an item can be gone.
  static uint8_t itemOf(const uint8_t *save, uint8_t value) {
    if (value == kNoValue) {
      return kItemNone;
    }
    return itemIn(save, value < kFirstSong ? value : static_cast<uint8_t>(kSlotOcarina));
  }

  // The lanes whose slot was assigned away or used up go back to the game.
  void drop(uint8_t *save, const Slots &table) {
    for (uint32_t lane = 0; lane < kLaneCount; ++lane) {
      const uint8_t slot = lanes_.slot(lane);
      if (slot != kSlotEmpty && (!onLane(table.get(slot)) || onOcarina(table.get(slot)) ||
                                 itemOf(save, table.get(slot)) == kItemNone)) {
        unapply(save, lane);
        lanes_.drop(lane);
      }
    }
  }

  // Each lane's slot item on its button; the game's own item there is remembered first.
  void apply(uint8_t *save, const Slots &table) {
    for (uint32_t lane = 0; lane < kLaneCount; ++lane) {
      const uint8_t slot = lanes_.slot(lane);
      if (slot == kSlotEmpty) {
        continue;
      }
      const uint8_t button = kLanes[lane].button;
      if (((applied_ >> lane) & 1U) == 0) {
        ownItems_[lane] = buttonItems(save)[button];
        ownSlots_[lane] = buttonSlots(save)[button];
        applied_ |= 1U << lane;
      }
      buttonItems(save)[button] = itemOf(save, table.get(slot));
      buttonSlots(save)[button] = table.get(slot);
    }
  }

  void unapply(uint8_t *save, uint32_t lane) {
    if ((applied_ >> lane) & 1U) {
      buttonItems(save)[kLanes[lane].button] = ownItems_[lane];
      buttonSlots(save)[kLanes[lane].button] = ownSlots_[lane];
      applied_ &= ~(1U << lane);
    }
  }

  void unapply(uint8_t *save) {
    for (uint32_t lane = 0; lane < kLaneCount; ++lane) {
      unapply(save, lane);
    }
  }

  // Whether the game has the button off for the item that was on it when it last looked.
  static bool buttonOff(uint8_t button) {
    return guest::read<uint8_t>(kCommonData + kCommonButtonStatus + button) == kButtonDisabled;
  }

  // Each held slot's item on a lane and the lane's button pressed for the player; the ocarina
  // and a song press the ocarina's button.
  void use(void *play, uint8_t *save, const Slots &table, uint16_t held, uint16_t pressed) {
    uint32_t busy = 0;
    for (uint32_t lane = 0; lane < kLaneCount; ++lane) {
      if (lanes_.slot(lane) != kSlotEmpty && ((held >> lanes_.slot(lane)) & 1U)) {
        busy |= 1U << lane;
      }
    }
    uint32_t padPressed = 0;
    uint8_t touchPressed = padTouchButtons(true);
    uint8_t touchHeld = padTouchButtons(false);
    const auto press = [&](uint32_t lane) {
      padPressed |= kLanes[lane].pad;
      touchPressed |= kLanes[lane].touch;
    };
    for (uint32_t lane = 0; lane < kLaneCount; ++lane) {
      if (((waiting_ >> lane) & 1U) != 0 && lanes_.slot(lane) != kSlotEmpty) {
        busy |= 1U << lane;
        press(lane);
      }
    }
    waiting_ = 0;
    for (uint32_t slot = 0; slot < kSlotCount; ++slot) {
      const uint8_t value = table.get(slot);
      if (itemOf(save, value) == kItemNone) {
        continue;
      }
      if (value == kSongList) {
        if ((pressed >> slot) & 1U) {
          openSongList();
        }
        continue;
      }
      if (onOcarina(value)) {
        bool starts = (pressed >> slot) & 1U;
        bool down = (held >> slot) & 1U;
        if (isSong(value) && songs::learnedRow(save, value - kFirstSong) == songs::kSongOfTime) {
          starts = down && charge_[slot] + 1 == kHoldUpdates;
          if (down && charge_[slot] < kHoldUpdates) {
            ++charge_[slot];
          }
          down = charge_[slot] == kHoldUpdates;
        }
        if (down) {
          touchHeld |= kTouchButtonOcarina;
        }
        if (starts) {
          touchPressed |= kTouchButtonOcarina;
          if (isSong(value)) {
            song_.play(songs::buttons(songs::learnedRow(save, value - kFirstSong)));
          }
        }
        continue;
      }
      if (((pressed >> slot) & 1U) == 0) {
        continue;
      }
      const uint32_t lane = lanes_.take(static_cast<uint8_t>(slot), busy);
      if (lane != kLaneCount) {
        busy |= 1U << lane;
        // The button is still off for the item it had: the game looks at the new one as this update
        // ends, and takes the press in the next.
        const uint8_t button = kLanes[lane].button;
        if (buttonItems(save)[button] != itemOf(save, value) && buttonOff(button)) {
          waiting_ |= 1U << lane;
        } else {
          press(lane);
        }
      }
    }
    apply(save, table);
    uint32_t padHeld = padPressed;
    for (uint32_t lane = 0; lane < kLaneCount; ++lane) {
      if (lanes_.slot(lane) != kSlotEmpty && ((held >> lanes_.slot(lane)) & 1U)) {
        padHeld |= kLanes[lane].pad;
        touchHeld |= kLanes[lane].touch;
      }
    }
    guest::write<uint32_t>(play, kPlayInputHeld,
                           guest::read<uint32_t>(play, kPlayInputHeld) | padHeld);
    guest::write<uint32_t>(play, kPlayInputPressed,
                           guest::read<uint32_t>(play, kPlayInputPressed) | padPressed);
    auto *touch = reinterpret_cast<volatile uint8_t *>(kTouchButtonsHeld);
    *touch = *touch | touchHeld | touchPressed;
    touch = reinterpret_cast<volatile uint8_t *>(kTouchButtonsPressed);
    *touch = *touch | touchPressed;
  }

  // The requested song: the ocarina's button pressed and the song played on it, as a slot's; or the
  // ocarina alone.
  void playRequested(const uint8_t *save) {
    const uint32_t row = songs::learnedRow(save, requested_);
    const bool alone = requested_ == songs::kOcarina;
    requested_ = songs::kNoRow;
    if (row != songs::kNoRow) {
      song_.play(songs::buttons(row));
    } else if (!alone) {
      return;
    }
    auto *touch = reinterpret_cast<volatile uint8_t *>(kTouchButtonsHeld);
    *touch = *touch | kTouchButtonOcarina;
    touch = reinterpret_cast<volatile uint8_t *>(kTouchButtonsPressed);
    *touch = *touch | kTouchButtonOcarina;
  }

  // A song under way: its notes go into the next pad update while the ocarina takes them.
  void playNotes(const uint8_t *screen, const uint8_t *save, uint32_t held) {
    const bool ready = ocarinaState(screen) == OcarinaState::Free;
    // The Song of Time ends the three days without a question.
    playHeardSong(song_, ready,
                  {.table = kOcarinaSongButtons,
                   .rowSize = kOcarinaSongButtonsSize,
                   .learned = ready ? songs::learnedRows(save) : 0,
                   .grave = 1U << songs::kSongOfTime});
    if (const uint32_t notes = song_.next(ready, kNoteButtons); notes != 0) {
      auto *injected = reinterpret_cast<volatile uint32_t *>(kPadInjected);
      *injected = *injected | notes;
      held |= notes;
    }
    uint32_t sounding = 0;
    for (uint32_t note = 0; note < kSongNotes; ++note) {
      sounding |= (held & kNoteButtons[note]) != 0 ? 1U << note : 0;
    }
    slotLink().ocarina_notes = static_cast<uint8_t>(sounding);
  }

  // Who plays the ocarina that is out, and whether as they like.
  static OcarinaState ocarinaState(const uint8_t *screen) {
    const auto *message = guest::read<const uint8_t *>(kMessageObject);
    if (screen != screens::at(kUiScreenOcarina) || message == nullptr ||
        guest::read<uint8_t>(screen, kOcarinaScreenPlayPage) == 0 ||
        guest::read<uint8_t>(screen, kOcarinaScreenTurning) != 0) {
      return OcarinaState::Away;
    }
    const uint32_t mode = guest::read<uint32_t>(message, kMessageOcarinaMode);
    if (mode == kMessageOcarinaModeFreePlay) {
      return OcarinaState::Free;
    }
    // A song the game knew plays itself, or a teacher plays.
    const bool heard = (mode > kMessageOcarinaModeFreePlay && mode <= kOcarinaModePlayedBack) ||
                       mode == kOcarinaModeTeacher || mode == kOcarinaModeTeacherPlays;
    return heard ? OcarinaState::Heard : OcarinaState::Asked;
  }

  // What each slot holds and which button it is on, for the app's HUD.
  void publish(const uint8_t *save, const Slots &table) const {
    volatile SlotLink &link = slotLink();
    for (uint32_t slot = 0; slot < kSlotCount; ++slot) {
      const uint8_t value = table.get(slot);
      const bool song = value >= kFirstSong && value != kNoValue;
      link.items[slot] = song ? kSlotEmpty : itemOf(save, value);
      link.songs[slot] = song ? static_cast<uint8_t>(value - kFirstSong + 1) : 0;
      link.lanes[slot] = 0;
      link.charge[slot] = static_cast<uint8_t>(charge_[slot] * kSlotCharged / kHoldUpdates);
    }
    for (uint32_t lane = 0; lane < kLaneCount; ++lane) {
      if (lanes_.slot(lane) != kSlotEmpty) {
        link.lanes[lanes_.slot(lane)] = kLanes[lane].button;
      }
    }
  }

  SlotLanes<kLaneCount> lanes_;
  // The lanes whose button is pressed in the next update, a bit a lane.
  uint32_t waiting_ = 0;
  // The game's own item and slot of each lane's button, while a bit of applied_ says the slot's is
  // there.
  uint8_t ownItems_[kLaneCount] = {};
  uint8_t ownSlots_[kLaneCount] = {};
  uint32_t applied_ = 0;
  uint16_t held_ = 0;
  // How many updates each slot that must be held has been.
  uint8_t charge_[kSlotCount] = {};
  SongSequence song_;
  // A song list entry to play, or songs::kNoRow.
  uint32_t requested_ = songs::kNoRow;
  // A tab's entry was just assigned, its button still held.
  bool assigned_ = false;
};

constinit SlotItems slotItems;

} // namespace

// Called at the start of Play_Update (hooks.s).
void updateSlotItems(void *play) {
  slotItems.update(play);
}

void changeSlotArrows(uint8_t from, uint8_t to) {
  slotItems.changeArrows(from, to);
}

void playSongFromMenu(uint32_t entry) {
  slotItems.request(entry);
}

// Called at the start of Play_SaveAtStatue (hooks.s).
void beforeSave() {
  slotItems.beforeSave();
}

} // namespace z3dmods::mm3d
