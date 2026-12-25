// The app starting itself again with the arguments it had, once everything of it is closed: the
// player's data moves to another folder between the two (setup_ui::DataPlace).
#pragma once

namespace z3d::app::restart {

void whenClosed();
[[nodiscard]] bool asked();
// The last thing the program does. Takes its place, and returns only what stopped that as an exit
// code; on Windows the new one starts beside it and this returns 0.
[[nodiscard]] int now(int argc, char **argv);

} // namespace z3d::app::restart
