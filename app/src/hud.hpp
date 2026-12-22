// Our own play HUD, drawn over the top screen from the game's state: hearts, a meter, counters and
// item buttons with the pad's glyphs. A game is data: the manifest's "hud" (z3d-options.json,
// from patch/<game>/hud.toml) places the elements and says which guest memory each reads. The
// game's own text prompts follow the same device: the texture pack's keyboard or touch variant.
// On touch the buttons are what the fingers press: the HUD says where (touch_controls.hpp), and
// what the rest of the screen does.
#pragma once

#include "emulator.hpp"
#include "game_options.hpp"
#include "hud_atlas.hpp"
#include "pad_input.hpp"
#include "game_screens.hpp"
#include "slot_link.hpp"
#include "touch_controls.hpp"
#include "touch_places.hpp"

#include <cstdint>
#include <filesystem>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace z3d::app {

class GameWindow;

class Hud {
public:
  struct Files {
    // A port-assets copy.
    std::filesystem::path assets;
    // The game's z3d-options.json.
    std::filesystem::path manifest;
  };
  // Draws nothing without the assets or without "hud" in the manifest; `options` say its size and
  // opacity as it draws.
  Hud(GameWindow &window, Emulator &emulator, const PadInput &pad, const SlotLink &link,
      const GameScreens &screens, const GameOptions &options, const Files &files);
  ~Hud();
  Hud(const Hud &) = delete;
  Hud &operator=(const Hud &) = delete;
  Hud(Hud &&) = delete;
  Hud &operator=(Hud &&) = delete;

private:
  // A little-endian unsigned value in guest memory; `bytes` 0 is no value. With `pointer`, the
  // address is an offset from what that guest pointer holds, or with `hop` from the pointer kept
  // that far into what it holds (the player actor in the play state). A bit field is masked, then
  // shifted down.
  struct GuestValue {
    uint32_t address = 0;
    uint8_t bytes = 0;
    uint32_t pointer = 0;
    uint8_t shift = 0;
    uint32_t mask = UINT32_MAX;
    std::optional<uint32_t> hop = std::nullopt;
  };

  // Holds while the value reads `least` to `most`, or one of `among` where it names any,
  // and never for one of `except`.
  struct Condition {
    GuestValue value;
    uint32_t least = 0;
    uint32_t most = 0;
    std::vector<uint32_t> among;
    std::vector<uint32_t> except;
  };

  // What the game's own B button holds in a minigame while `when` holds: the item it lends (the
  // one on B without it) and the count it shows, which reads `over` more than are left.
  struct Lent {
    std::vector<Condition> when;
    std::optional<uint32_t> item;
    GuestValue count;
    uint32_t over = 0;
  };

  // The game's art a prompt stands on while `when` holds.
  struct Look {
    std::vector<Condition> when;
    std::string art;
  };

  enum class Kind : uint8_t { Hearts, Meter, Counter, Button, Prompt, Panel };

  // Positions and sizes are in the top screen's 400x240 pixels.
  struct Element {
    Kind kind = Kind::Hearts;
    ViewRect rect;
    GuestValue value;
    // Drawn only while all of these hold.
    std::vector<Condition> when;
    // Hearts: the health all hearts hold. Meter: what a full bar holds. Both unless `full` says.
    GuestValue capacity;
    // Hearts: the health in one heart, hearts in a row, and what all hold where the game fixes it
    // (a horse's carrots). Meter: a full bar.
    uint32_t unit = 0;
    uint32_t columns = 0;
    uint32_t full = 0;
    // Meter: twice as long while this reads nonzero, and `full` twice as much.
    GuestValue longer;
    // Counter: the game's art before the number, and which of the game's array of values to
    // read (if it is one).
    std::string icon;
    GuestValue index;
    // Hearts: the art of a heart (or a carrot) from empty to full. Counter: the art for each
    // `tier`, where it changes with one (a wallet's size).
    std::vector<std::string> art;
    GuestValue tier;
    // Counter: the most it holds, drawn in the full colour: the game's table by `tier`.
    GuestValue limit;
    // Counter: the value that stands for none yet (a dungeon's keys before the first), drawn as
    // nothing.
    std::optional<uint32_t> none;
    // Button and Panel: the frame (hud set); a button without one lies on a panel, the D-pad's
    // arms. A button shows an item slot's content (`slot`), or the item `value` reads (a
    // minigame's lent one instead) with its count, under the prompt of its slot or of the verb
    // that presses it; while the chord is held it shows `chordSlot` instead, where it has one. An
    // item without an icon is an empty button.
    std::string frame;
    std::optional<size_t> slot;
    std::optional<size_t> chordSlot;
    std::optional<Verb> verb;
    // Button: the game's number of the action it does now, while `labelWhen` holds; its word is the
    // game's art. The status of the button whose item `value` reads.
    GuestValue label;
    std::vector<Condition> labelWhen;
    GuestValue status;
    // Button: when the item `value` reads is the button's to show.
    std::vector<Condition> valueWhen;
    // Prompt: the chord's own glyph (a pad's button or the keyboard's wide cap), on its own; or a
    // pad glyph by name; or a verb's glyph at the corner of the game's icon for it, the first of
    // `looks` that holds, dim while `dim` reads nonzero.
    bool chord = false;
    std::string glyph;
    std::vector<Look> looks;
    GuestValue dim;
    // Button: no prompt of its own, where a shared one beside it says which it is.
    bool bare = false;
    // Drawn while a screen that assigns slots is up, instead of in play; `byGame`: only pressed
    // there, where the game draws the slot itself.
    bool assign = false;
    bool byGame = false;
    // Drawn for a while after a touch where neither is up: the title, a cutscene.
    bool outside = false;
    // On touch: the button's place, its silhouette (touch set) while it shows neither an item
    // nor a word, and what it presses where that is not its slot or verb: a 3DS button, the
    // app's options.
    std::optional<TouchPlace> place;
    std::string mark;
    std::optional<TouchTarget> presses;
    // Drawn only while the device used last is this one; for both without it.
    std::optional<HostDevice> device;
  };

  // What a button's ring shows on one page: a slot's item or song, or the item and action word
  // its element reads.
  struct Face {
    std::optional<uint32_t> item;
    std::optional<uint8_t> song;
    std::optional<uint32_t> action;
    bool operator==(const Face &) const = default;
  };

  void requireArt();
  // The art, which there is whenever the HUD draws.
  [[nodiscard]] HudAtlas &atlas();

  [[nodiscard]] std::optional<uint32_t> read(const GuestValue &value) const;
  struct Stock {
    uint32_t item = 0;
    uint32_t count = 0;
  };
  // Whether that is as many of the item as the game holds of it now.
  [[nodiscard]] bool full(const Stock &stock) const;
  [[nodiscard]] Face face(const Element &element, std::optional<size_t> slot) const;
  // Moves the chord's flip on by the frames shown since the last update.
  void turn();
  [[nodiscard]] bool hold(const std::vector<Condition> &conditions) const;
  // The minigame item lent now, for an element that reads the game's B item.
  [[nodiscard]] const Lent *lent(const Element &element) const;
  // The item `element` shows from the game's memory, `lend`'s where it names one.
  [[nodiscard]] std::optional<uint32_t> item(const Element &element, const Lent *lend) const;
  // The number of the action word `element` shows now.
  [[nodiscard]] std::optional<uint32_t> action(const Element &element) const;
  // Whether the game has the item button `lane` of its status array disabled.
  [[nodiscard]] bool laneDisabled(uint32_t lane) const;
  void update();
  // Which of the elements are up.
  enum class View : uint8_t { None, Play, Assign, Outside };
  [[nodiscard]] View view();
  [[nodiscard]] bool isUp(const Element &element, View view) const;
  void draw(const Element &element);
  [[nodiscard]] ViewRect boxOf(const Element &element) const;
  // Touch: whether a button has anything to press, its zone, its art, and the stick's.
  [[nodiscard]] bool usable(const Element &element) const;
  [[nodiscard]] static std::optional<TouchTarget> target(const Element &element);
  void touchButton(const Element &element, const ViewRect &box);
  void touchStick();
  // Where fingers land: the buttons up, then what the rest of the screen is for.
  void layTouch(View view);
  // Logs the zones' middles, as shares of the window, when they changed.
  void reportZones(float wide, float tall);
  void quad(const HudSprite &sprite, const ViewRect &at, float opacity = 1.0F);
  // The game's art of that name, scaled to the size.
  [[nodiscard]] HudSprite art(const std::string &name, float width, float height);
  // A button element with what it shows now.
  void button(const Element &element, const ViewRect &box);
  // What a slot holds, dim while it cannot be used, with the ring of its hold.
  void slotContent(size_t slot, const ViewRect &box);
  // An item's icon in a button's box, its count below (`lent`'s own count for a lent
  // item); a song's note.
  void content(const ViewRect &box, std::optional<uint32_t> item, std::optional<uint8_t> song,
               bool dimmed, const Lent *lent = nullptr);
  // The pad glyph or key cap of `by`, `size` pixels, its top left corner at (x, y).
  void prompt(const Prompt &by, float x, float y, float size);

  GameWindow &window_;
  Emulator &emulator_;
  const PadInput &pad_;
  const SlotLink &link_;
  const GameScreens &screens_;
  const GameOptions &options_;
  HudLook look_;
  std::optional<HudAtlas> atlas_;
  std::vector<Element> elements_;
  TouchPlaces places_;
  std::vector<TouchZone> zones_;
  std::string_view touchFor_;
  std::string reported_;
  // When play's view was last up, in SDL_GetTicks' milliseconds.
  std::optional<uint64_t> played_;
  // A game without a table of its screens (game_screens.hpp) is in play while all of these hold.
  std::vector<Condition> show_;
  // The game's array of counts and the index in it of each item that has one; the game's array
  // of button statuses, by the game's button index, and the value that dims an item.
  GuestValue ammo_;
  std::vector<std::pair<uint32_t, uint32_t>> ammoIndex_;
  GuestValue status_;
  uint32_t disabled_ = 0;
  // The game's item buttons in the status array: a slot on none of them is dim while the game
  // has every one disabled.
  std::vector<uint32_t> statusLanes_;
  std::vector<Lent> lent_;
  // An item's count is full at its upgrade's capacity at the level the save holds (the game's
  // tables: the save's upgrades word, each upgrade's mask and shift, and its capacity by level),
  // or at a fixed `most`.
  struct FullAt {
    uint32_t item = 0;
    std::optional<uint32_t> upgrade;
    uint32_t most = 0;
  };
  std::vector<FullAt> ammoFull_;
  GuestValue upgrades_;
  GuestValue upgradeMasks_;
  GuestValue upgradeShifts_;
  GuestValue upgradeCapacities_;
  uint32_t upgradeLevels_ = 0;
  // A song's colour by its number, 0xRRGGBB.
  std::vector<uint32_t> songColours_;
  // <icons>/<name>.png: the game's or the pack's art, an item's icon by its id; `art_` names
  // what is there.
  std::filesystem::path icons_;
  std::set<std::string> art_;
  // The A button's words in the console's language: <words_><action>.
  std::string words_;
  // A button that swaps with the chord turns over like a card: 0 is its own page, 1 the chord's,
  // and between them the ring is squashed to |cos(pi x flip)| of its height. It steps toward the
  // chord's state by the frames shown, so a quick re-press turns it back from where it is.
  float flip_ = 0.0F;
  uint64_t flipFrame_ = 0;
  unsigned width_ = 0;
  unsigned height_ = 0;
  std::vector<Settings::OverlayQuad> quads_;
  Emulator::Observation frameObservation_;
};

} // namespace z3d::app
