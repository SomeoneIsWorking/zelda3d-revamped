// The Songs tab (docs/plans/single-screen-menu-mockups.md), drawn over the Gear screen when its tab
// is picked or when the song list's slot opens it: the ocarina's twelve songs and the
// song list, the cursor's on a staff with where it was learned and what it does, and the slots.
#pragma once

#include <stdint.h>

namespace z3dmods::mm3d {

// Whether the Songs tab is up.
bool songMenuUp();

// Whether the Gear screen, now or once it opens, shows the Songs tab; it is the Gear screen again
// after it closes.
void showSongs(bool songs);

// The cursor's song list entry, once learned, songs::kSongList or songs::kOcarina; else -1.
int32_t songMenuEntry();

// The tab's rows, for a page that shows the songs its own way (room_menu.cpp): each one's name, or
// ??? for one not known, its notes from the lowest as a count and then each, or null, and the
// cursor put on it. The last two rows are the song list
// and the ocarina alone.
inline constexpr int32_t kSongMenuRows = 14;
inline constexpr int32_t kSongListRow = kSongMenuRows - 2;
inline constexpr int32_t kOcarinaRow = kSongMenuRows - 1;
bool songRowKnown(int32_t row);
int32_t songRowName(int32_t row);
const uint8_t *songRowNotes(int32_t row);
void placeSongCursor(int32_t row);
// Whether X plays the cursor's song, or takes the ocarina out.
bool songMenuPlays();
// Whether a slot in play opened the tab as its list of songs.
bool songMenuListed();

// Whether the cursor's song is taken, waiting for the slot's button that assigns it
// (slot_items.cpp), and the end of that.
bool songTaken();
void dropSong();

// The song list's slot: the Gear screen up with the tab on it, in either menu layout.
void openSongList();

// Takes this frame's buttons before the Gear screen's update reads them: up and down move the
// cursor, A takes its song and X plays it in play, or A in the list a slot opened; B, L and R are
// left (pause_menu.cpp). Off the Gear screen it
// only forgets the Songs tab.
void updateSongMenu(uint8_t *play);

// GearScreen_Draw's page, with the tab in its place (gear_screen.cpp).
void drawSongMenu(void *manager);

} // namespace z3dmods::mm3d
