---
id: 125
title: A Windows release is built from the shared checkouts as they are
status: open
symptom: "SOURCE.txt of the Windows zip names other commits than the AppImage's, or one \"with uncommitted changes\""
state_items: [S017]
tags: [package, windows]
created: 2026-12-25
updated: 2026-12-25
---

# A Windows release is built from the shared checkouts as they are

The hosted Linux and macOS builds fetch each source at its pin (`sources.py`); the Windows zip is built on the maintainer's PC
from the live checkouts, which other work moves. Found 2026-12-25 at v0.14.1: its first zip held self-update with uncommitted
changes, and was not used. v0.14.0's had setup-ui and port-assets at later commits than the other two packages.

v0.14.1's was built again with clones at the pins mounted over the checkouts (`unshare -rm`, `mount --bind`), for that build alone.

Fix to make: build the Windows zip in the workflow too, or have the release build refuse a source that is not at its pin.
