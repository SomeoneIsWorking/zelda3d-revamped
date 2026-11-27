# The tools' runs play sound

User, 2026-11-27 (Fedora): the test runs are audible

Input tests (gamescope) and the nested Wayland check run the app windowed, so the core plays
through cubeb on the user's speakers. A tool's run is silent.

User, 2026-11-27 (Fedora): test runs should be silent and run at unbounded speed where possible,
without waiting for vsync
