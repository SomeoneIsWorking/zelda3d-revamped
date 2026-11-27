# The bug report screen is not Lucent's RmlUi one, and Backspace closes it

User, 2026-11-27 (Fedora): the screen looks very poor; use Lucent's RmlUi bug report, and Backspace wrongly
closes the bug report screen

The in-game report (B) is drawn by the app's own `BugReportScreen` on the menu canvas; it is to be
Lucent's RmlUi bug report. Backspace, meant to delete typed text, leaves the screen.

User, 2026-11-27 (Fedora): the existing bug report is also slow to open
