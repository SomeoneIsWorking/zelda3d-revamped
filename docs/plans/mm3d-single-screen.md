# Our own single screen (MM3D; OoT3D as fallback)

User: a single-screen version exists; on the CC BY-NC-ND and fork routes: MIT versions of
those are preferred.

## MM3D
User, 2026-11-13: copy the RE if possible, otherwise do what can be done, then on building
DekUI: no Qt.

DekUI (GPL-2.0) is not usable: it is its own Azahar fork whose single screen is host code in the
emulator (`src/mm3d/`, native inventory, file select, notebook and minimap drawn by the frontend),
and it builds only with the Qt or Android frontend. Its source (v1.1.0, `5cf063e`, checked out
read-only at `<dekui-checkout>`) is evidence for which guest functions and state each menu uses;
its code is not copied.

User, 2026-11-13: this has to be an app with Azahar's libretro core underneath: single screen moves
to the packed app (docs/plans/packed-app.md), drawn by the app. The code-patch route below is the
fallback for plain Azahar.

Fallback: an MIT code patch that moves the bottom-screen UI (items, masks, map, notebook, Ocarina,
file select) onto the top screen in the game's own code, in the same `code.ips` as the skip, on
Project Restoration's v1.0-layout `code.bin`, built from mm3d-decomp and PR's source (GPL, evidence
only). It does not fork Azahar.

## OoT3D (fallback only)
If The One Screen cannot be used, the same approach for OoT3D, built on zeldaret/oot3d (CC0), with
the OoT3D Randomizer's loader as evidence only (no licence for its own code), in the same `code.ips` as the skip and Quick Text.
