// The ocarina's screen, drawn by the app over the game's picture in both games: the five notes as
// buttons, where the thumbs are on touch and on the instrument's picture elsewhere, the
// notes just played on a staff over it, what puts the ocarina away, and the list of the learned
// songs, from which one is played or put on an item slot. The game stays on its own page that takes
// notes, which the patch draws nothing of; what the app knows of it and asks of it goes through the
// link block (slot_link.hpp). While the list is up the game gets nothing of what is held.
#pragma once

#include "hud_atlas.hpp"
#include "pad_input.hpp"
#include "screen_view.hpp"
#include "slot_link.hpp"
#include "touch_controls.hpp"

#include <SDL3/SDL_rect.h>

#include <array>
#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace z3d::app {

class Emulator;
class GameWindow;

// What the HUD lends a screen of its own to draw with; all places are window pixels.
struct HudPen {
  // The game's picture of an instrument, and where each note's button lies on it, low to high, as
  // shares of its sides.
  struct Instrument {
    HudSprite art;
    std::array<SDL_FPoint, PadInput::kNotes> notes{};
  };
  HudAtlas &atlas;
  // What cutouts and system bars leave of the window, and a density-independent point.
  SDL_FRect safe;
  float point;
  // The top of a text box at the picture's foot while a text is up, else the safe area's foot, and
  // the box's two sides.
  float foot;
  float boxLeft;
  float boxRight;
  std::function<void(const HudSprite &, const ViewRect &, float opacity)> quad;
  // What presses it, its top left corner and its size.
  std::function<void(const Prompt &, SDL_FPoint, float size)> prompt;
  // How wide that is: a key's cap is as wide as the key's name.
  std::function<float(const Prompt &, float size)> promptWide;
  // The game's picture of the instrument in hand, that many pixels tall; empty without one.
  std::function<Instrument(float tall)> instrument;
  // What an item slot holds.
  std::function<void(size_t slot, const ViewRect &)> slot;
  // Where the slot's touch button is in play; nothing for one without.
  std::function<std::optional<ViewRect>(size_t slot)> slotPlace;
  // A finger or the mouse presses it there.
  std::function<void(TouchTarget, const ViewRect &)> zone;
};

class OcarinaScreen {
public:
  // A song of hud.toml's `songs`, in the slots' order of them: its row of the game's song table,
  // its note's colour and its name.
  struct Song {
    uint8_t row = 0;
    uint32_t colour = HudAtlas::kNoTint;
    std::string name;
  };

  OcarinaScreen(GameWindow &window, PadInput &pad, SlotLink &link, uint8_t language,
                std::vector<Song> songs);
  ~OcarinaScreen();
  OcarinaScreen(const OcarinaScreen &) = delete;
  OcarinaScreen &operator=(const OcarinaScreen &) = delete;
  OcarinaScreen(OcarinaScreen &&) = delete;
  OcarinaScreen &operator=(OcarinaScreen &&) = delete;

  // Whether the player's hands are on it: the rest of the window takes no finger.
  [[nodiscard]] bool up() const;
  // Once a frame, the ocarina out or not.
  void update();
  void draw(const HudPen &pen);

private:
  enum class Page : uint8_t { Play, List, Slots };
  // What a finger presses of it besides the notes and what puts the ocarina away, which are the
  // game's buttons; then the songs of the list, then the slots.
  static constexpr uint8_t kSongs = 0;
  static constexpr uint8_t kBack = 1;
  static constexpr uint8_t kPut = 2;
  static constexpr uint8_t kFirstRow = 16;
  static constexpr uint8_t kFirstSlot = 64;

  struct Entry {
    size_t song = 0;
    std::vector<uint8_t> notes;
  };

  void open();
  void showList();
  // Back to the notes; the game gets the pad again once everything is let go.
  void close();
  void choose(size_t entry);
  void chooseSlots(size_t entry);
  // The song the cursor is on, on a slot.
  void put(size_t slot);
  void readList(const MenuPad &now);
  void readSlots(const MenuPad &now);
  void pressed(uint8_t what);
  void listen();

  void drawNotes(const HudPen &pen);
  // The instrument in hand at the foot, no wider than `room`, and its place; no height without one.
  static ViewRect drawInstrument(const HudPen &pen, const HudPen::Instrument &instrument,
                                 float room);
  void drawStaff(const HudPen &pen, float foot);
  void drawList(const HudPen &pen);
  void drawSlots(const HudPen &pen);
  // A plate with what presses it and its word; how wide it is, placed by `right` from its right
  // side.
  struct Key {
    TouchTarget target;
    Prompt by;
    std::string_view word;
    bool lit = false;
  };
  float drawKey(const HudPen &pen, const Key &key, SDL_FPoint at, bool right);
  [[nodiscard]] float keyTall(const HudPen &pen) const;
  [[nodiscard]] bool byTouch() const;
  [[nodiscard]] size_t rows() const;

  struct Words {
    std::string_view songs;
    std::string_view away;
    std::string_view play;
    std::string_view put;
    std::string_view back;
    std::string_view choose;
  };
  static const Words &wordsOf(uint8_t language);

  GameWindow &window_;
  PadInput &pad_;
  SlotLink &link_;
  const Words &words_;
  std::vector<Song> songs_;
  Page page_ = Page::Play;
  // The list's songs, and the one the cursor is on.
  std::vector<Entry> entries_;
  size_t cursor_ = 0;
  // Touch: the next song tapped goes on a slot.
  bool putting_ = false;
  // The list is gone and the pad still held as it was.
  bool letGo_ = false;
  MenuPad before_;
  bool songsBefore_ = false;
  uint16_t slotsBefore_ = 0;
  // The notes played, the ones sounding as last seen, and when the last one was played, in
  // SDL_GetTicks' milliseconds.
  std::vector<uint8_t> played_;
  uint8_t sounding_ = 0;
  uint64_t playedAt_ = 0;
};

} // namespace z3d::app
