"""What every run a tool makes of the app or of Azahar starts with: no sound, no real gamepad, away
from the player's desktop. A run started any other way plays through the machine's speakers."""

from __future__ import annotations

import os

from z3dmods import config

# The app opens no sound output and no microphone, and only the test's own virtual pad: a real one
# is never opened, so nothing can make it vibrate.
SILENT = {config.SILENT_ENV: "1", config.TEST_PAD_ENV: "1"}
# The same for standalone Azahar, as its global settings: AudioCore::SinkType::Null, InputType::Null.
AZAHAR_SILENT = {"Audio": {"output_type": 1, "input_type": 1}}


# Gamescope on no desktop. It ends with the tool's process however that ends: killed outright, it cleans nothing up.
GAMESCOPE = ("setpriv", "--pdeathsig", "TERM", "gamescope", "--backend", "headless")


def environment(extra: dict[str, str] | None = None) -> dict[str, str]:
    """This process's environment without the player's display, `extra` added; silence is not
    `extra`'s to undo."""
    own = {key: value for key, value in os.environ.items() if key not in ("WAYLAND_DISPLAY", "DISPLAY")}
    return {**own, **(extra or {}), **SILENT}


def azahar_settings(wanted: dict[str, dict[str, object]] | None) -> dict[str, dict[str, object]]:
    """`wanted` global Azahar settings for one run, with its sound off."""
    settings = {section: dict(values) for section, values in (wanted or {}).items()}
    for section, values in AZAHAR_SILENT.items():
        settings.setdefault(section, {}).update(values)
    return settings
