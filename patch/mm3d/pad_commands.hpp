// The pad's commands for the main touch screen's buttons (pad_commands.cpp).
#pragma once

#include <stdint.h>

namespace z3dmods::mm3d {

// The look button in play answers Tatl while she calls (tatl_call.cpp); false while she does not.
bool answerTatl(void *play);

// The touch screen's item buttons I and II as ZR with X and with Y hold them down, or as they were
// pressed since this was last asked.
uint8_t padTouchButtons(bool pressed);
// Whether ZR is held in play, though the game does not see it.
bool padHoldsZr();
// Start or Select on the Ocarina screen since this was last asked (ocarina_screen.cpp).
bool padTurnsOcarina();

// The look button under water changes Zora Link between his fast and his slow swim
// (zora_swim.cpp); false when he does not swim.
bool changeSwim(void *play);

} // namespace z3dmods::mm3d
