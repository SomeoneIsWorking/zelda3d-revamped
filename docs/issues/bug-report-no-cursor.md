---
id: 0005
title: The bug report says to drag on the picture, but the mouse is not visible
status: resolved
symptom: the mouse cursor is hidden over the bug report form, which asks to drag on the pictures
tags: app,bug-report,mouse
created: 2026-11-27
updated: 2026-12-08
---

# The bug report says to drag on the picture, but the mouse is not visible

User, 2026-11-27 (Fedora, 3840x2160, OoT3D): bug report on the screen saying to drag on the picture while the mouse
cursor is not visible (`<user>/bug-reports/20261127-124528-it-says-drag-on-a-picture-bug-the-mouse-isn-t-vi`).

## Cause
In play `MouseAim` captures the mouse (relative mode, hidden cursor), and the report screen did not
release it, so the cursor stayed hidden over the form.

## Fix
`GameWindow::pollMenu` releases the mouse whenever a menu screen polls; `MouseAim` captures it again
in play. The log reads `mouse released` when the report opens and `mouse captured` after it closes.

## Verified (2026-12-08)
Fixed by 115b40a and not reproduced since: the windowed `inputtest report` (Fedora) now expects
`mouse released` when the form opens and `mouse captured` when Escape closes it, and passes; the
app's log has the pair at each open and close
(`scratch/lanes/openissues/proof/bug-report/log-lines.txt`, the form in `01-form.png`).
