// The core's settings and user path from the app's config; applied before the window and the
// game exist, since both read them.
#pragma once

#include "app_config.hpp"

namespace z3d::app {

// Once, before the window.
void applyCoreSettings(const AppConfig &config);
// Before each game loads, and before a window for a direct launch takes its shape.
void applyGameSettings(const GameSetup &game);
// The core's frame limit: real time, or as fast as it runs (the tools' default).
void setRealTimePacing(bool realTime);
// Real time times `speed`; a run without a limit stays without one.
void setPlaySpeed(double speed);
// No limit for a while, whatever it is (area_load.hpp).
void liftPacing(bool lifted);

} // namespace z3d::app
