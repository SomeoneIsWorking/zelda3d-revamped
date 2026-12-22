// The Debug menu's warps checked against the player's own code before the menu lists them.
#pragma once

#include "base/bytes.hpp"
#include "base/json.hpp"

namespace z3d::setup {

// Throws, naming the place, when an entrance leads to another scene in `code` than its place says.
// `checks` is the kit's debug-checks.json (tools/z3dmods/debug_places.py checks).
void checkDebugPlaces(const json::Value &checks, View code);

} // namespace z3d::setup
