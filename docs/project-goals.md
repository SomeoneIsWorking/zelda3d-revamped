# Project goals

| ID | Goal | Success conditions | Non-goals |
|---|---|---|---|
| G001 | OoT3D and MM3D on one desktop app, from the player's own dumps | Both games boot and play in `z3d` from a fresh setup; the title picker shows both live and boots either without a reload | Shipping game data or third-party mods |
| G002 | Smooth 60 fps over the original 30 fps logic | Every scene's camera, characters and effects present halfway in-betweens; cuts never blend; logic rate unchanged | Changing game speed or logic |
| G003 | One screen | The game on a single screen with its touch-screen items, map and menus on it, drawn by the modded game in its own look | An app overlay standing in for the game's UI |
| G004 | PC controls | Keyboard, mouse and gamepads play the whole game, with Xbox glyphs and mouse camera and aim | |
| G005 | Revamped look | Stepped stairs, 3D grass and vines, texture packs without misaligned textures | Reworking the games' art direction |
| G006 | Less waiting | Optional skips of cutscenes and long fixed animations (chests), Quick Text, autosave, faster climbing and pushing | Skips that change what the game records |
| G007 | Every platform | Linux, macOS, Windows and Android packages, each run from a release | |
| G008 | No setup step: the app's own code and drawing in place of changed game files | A game starts as soon as its dump is chosen, and an update prepares nothing; only things like shaders are made ahead, out of sight ([plan 0199](plans/0199-no-setup-step.md)) | Recreating the whole games' source |
