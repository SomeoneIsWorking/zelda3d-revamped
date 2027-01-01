#include "install/setup.hpp"

#include "base/file.hpp"
#include "base/heap.hpp"
#include "base/refused.hpp"
#include "formats/texture_pack.hpp"
#include "imaging/hud.hpp"
#include "imaging/hud_icons.hpp"
#include "imaging/menu_atlas.hpp"
#include "imaging/menu_text.hpp"
#include "imaging/pack_fixes.hpp"
#include "imaging/prompt_sheet.hpp"
#include "imaging/room_maps.hpp"
#include "imaging/staff_notes.hpp"
#include "imaging/text.hpp"
#include "install/code_layer.hpp"
#include "install/copied_pack.hpp"
#include "install/debug_places.hpp"
#include "install/dump.hpp"
#include "install/game_files.hpp"
#include "install/placed_folder.hpp"
#include "install/player_mods.hpp"
#include "install/set_rooms.hpp"
#include "vegetation/chains.hpp"
#include "vegetation/chests.hpp"
#include "vegetation/hidden_cards.hpp"
#include "vegetation/ivy_art.hpp"

#include <algorithm>
#include <mutex>
#include <optional>
#include <set>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace z3d::setup {
namespace {

namespace fs = std::filesystem;

// Where the core reads a title's mods and textures in the user folder.
constexpr const char *kModsFolder = "Azahar/load/mods";
constexpr const char *kTexturesFolder = "Azahar/load/textures";
// What the app reads in a set's mods folder (app/src).
constexpr const char *kOptions = "z3d-options.json";
constexpr const char *kHudIcons = "z3d-hud-icons";
constexpr const char *kRomfs = "romfs";
// Our images in the textures folder, which the core reads at any depth.
constexpr const char *kMenuImages = "z3dmods-hud";
constexpr const char *kStairImages = "z3dmods-stairs";
constexpr const char *kTextImages = "z3dmods-text";
constexpr const char *kFixedImages = "z3dmods-pack-fixes";
// The player's pack and what is made from its images: the core shows these while the pack is on,
// and every other image always (custom_texture_pack).
constexpr const char *kPack = "pack";
// How the pack names textures; the core reads it for ours too, so it stands beside them.
constexpr const char *kPackConfig = "pack.json";
// Images the app chooses to show: variants/<name>.
constexpr const char *kVariants = "variants";
constexpr const char *kKeyboard = "keyboard";
constexpr const char *kTouch = "touch";
constexpr const char *kPlayStation = "playstation";
// The game whose staff takes its notes from a text's prompts.
constexpr std::string_view kStaffNotesGame = "mm3d";

Dump dumpOf(const GameSet &set, const PlayerFiles &player) {
  const auto found = player.dumps().find(set.titleId);
  if (found == player.dumps().end()) {
    throw Refused("The folder has no dump of " + set.dump);
  }
  return readDump(set, found->second);
}

void add(Files &files, Files more) {
  for (auto &[path, data] : more) {
    files.insert_or_assign(path, std::move(data));
  }
}

// The optional find() gives, or none where it refuses what the player has.
template <typename Find> auto unlessRefused(const Find &find) -> decltype(find()) {
  try {
    return find();
  } catch (const Refused &) {
    return std::nullopt;
  }
}

struct Chests {
  // By romfs path.
  Files archives;
  // For the texture pack, by file name.
  Files images;
};

// The treasure chests from the other game, where the player has that game too; and, for a set with
// a texture pack, that game's pack: a chest without its image is coarser than the one it replaces.
Chests chests(const Kit &kit, const GameSet &set, const PlayerFiles &player, const GameFiles &files,
              const TexturePack *pack, const fs::path &user, const Say &say) {
  if (!set.chests) {
    return {};
  }
  const GameSet other = GameSet::load(kit, gameNamed(*set.chests));
  // Without the game or its pack, or with another version of either, the set is made without them.
  const auto dump = unlessRefused([&] {
    return std::optional(dumpOf(other, player));
  });
  if (!dump) {
    say("The treasure chests stay as they are: no dump of " + other.dump);
    return {};
  }
  const Bytes archive = dump->game.romfs().read(vegetation::kMajoraChests);
  const cmb::Model chest = vegetation::majoraChest(archive);
  Chests made;
  if (pack != nullptr) {
    const auto theirs = playerPack(other, player, say, user);
    auto image = theirs ? vegetation::chestImage(chest, TexturePack(*theirs), pack->newHash())
                        : std::nullopt;
    if (!image) {
      say("The treasure chests stay as they are: no texture pack for " + other.dump);
      return {};
    }
    made.images.insert(*std::move(image));
  }
  made.archives.emplace(vegetation::kOcarinaChests,
                        vegetation::withChest(files.read(vegetation::kOcarinaChests), chest));
  return made;
}

// The mods folder's files but the code: the changed ones of the game.
void writeMods(const PlacedFolder &mods, const SetRooms &rooms, const Files &others) {
  mods.write(kRomfs, rooms.files);
  mods.write(kRomfs, others);
  for (const auto &[folder, stepped] : rooms.stairs) {
    mods.write(folder, stepped);
  }
}

struct SetImages {
  Files text;
  // Images of the pack's moved or drawn anew.
  Files fixed;
};

void writeTextures(const PlacedFolder &textures, const TexturePack *pack, const SetImages &images,
                   std::set<std::string> menus, const SetRooms &rooms) {
  if (pack != nullptr) {
    // The core keeps one image a texture: ours stand in for the pack's of the same name.
    for (const Files *files : {&images.fixed, &rooms.stone}) {
      for (const auto &[name, data] : *files) {
        menus.insert(name);
      }
    }
    textures.copy(pack->root(), pack->empty() ? kCopiedPlace : kPack, menus);
    if (const fs::path config = pack->root() / kPackConfig; fs::exists(config)) {
      textures.write(kPackConfig, readFile(config));
    }
  }
  textures.write(fs::path(kPack) / kFixedImages, images.fixed);
  textures.write(fs::path(kVariants) / vegetation::kIvyVariant, rooms.hiddenVines);
  textures.write(kTextImages, images.text);
  textures.write(fs::path(kPack) / kStairImages, rooms.stone);
}

} // namespace

fs::path manifestOf(const std::string &titleId) {
  return fs::path(kModsFolder) / titleId / kOptions;
}

fs::path texturesOf(const fs::path &user, const std::string &titleId) {
  return user / kTexturesFolder / titleId;
}

void setUp(const Kit &kit, const GameName &game, const PlayerFiles &player, const fs::path &user,
           const AppKeys &keys, const Say &say) {
  const HeapGivenBack heap;
  say("Reading the game");
  const GameSet set = GameSet::load(kit, game);
  const Dump dump = dumpOf(set, player);
  unpackPacks(player, say, user);
  // A pack copied into the textures folder comes before one the app finds: it is what they put
  // there.
  CopiedPack copied(texturesOf(user, set.titleId), copiedPackOf(user, set.titleId));
  copied.keep();
  const auto copiedFolder = copied.folder();
  const auto packFolder = copiedFolder ? std::nullopt : playerPack(set, player, say, user);
  const std::string prebuilt = "prebuilt/" + std::string(game.name) + "/";
  const GameFiles files(dump.game.romfs());
  std::optional<TexturePack> textures;
  if (packFolder) {
    textures.emplace(*packFolder);
  } else if (copiedFolder) {
    say("Taking in the textures that were copied");
    textures.emplace(TexturePack(*copiedFolder).naming());
  }
  const TexturePack *const pack = textures ? &*textures : nullptr;
  // How a texture is named where the player has no pack: by its pixels.
  const bool newHash = pack != nullptr && pack->newHash();
  const ReadGame read = [&](std::string_view path) {
    return files.game().read(path);
  };

  const Bytes &code = dump.code;
  checkDebugPlaces(kit.table(prebuilt + "debug-checks.json"), code);
  PlacedFolder mods(user / kModsFolder / set.titleId);
  const CodeLayer layer = codeLayer(kit, set, code, dump.game.exheader.raw);
  mods.write("code.bin", layer.code);
  mods.write("code.ips", layer.patch);
  mods.write("exheader.bin", layer.exheader);
  mods.write(kOptions, readFile(kit.path(prebuilt + kOptions)));

  say("Building the world");
  const SetRooms rooms = setRooms(kit, set, files, pack, code);
  Files others;
  for (const auto &[archive, model] : set.chains) {
    others.emplace(archive, vegetation::linkedChain(files.read(archive), model));
  }
  SetImages images;
  Chests boxes = chests(kit, set, player, files, pack, user, say);
  add(others, std::move(boxes.archives));
  images.fixed = std::move(boxes.images);

  say("Writing the text");
  GameText text = makeText(kit, set.text, read, MenuText(kit, game.name, code, read), newHash);
  add(others, std::move(text.files));
  images.text = std::move(text.images);

  say("Drawing the menus");
  // Written as they are made: held together they are hundreds of megabytes.
  PlacedFolder shown(texturesOf(user, set.titleId));
  std::set<std::string> menus;
  std::mutex naming;
  const PutImage menu = [&](const std::string &name, const Bytes &png) {
    shown.write(fs::path(kMenuImages) / name, png);
    const std::scoped_lock lock(naming);
    menus.insert(name);
  };
  const auto variant = [&shown](const char *device) {
    return [&shown, device](const std::string &name, const Bytes &png) {
      shown.write(fs::path(kVariants) / device / kMenuImages / name, png);
    };
  };
  const PutImage touch = variant(kTouch);
  const PutImage playStation = variant(kPlayStation);
  const PutImage icon = [&](const std::string &name, const Bytes &png) {
    mods.write(fs::path(kHudIcons) / (name + ".png"), png);
  };
  menuImages(
      kit, set.hud, read, pack, keys,
      {.pad = menu, .keyboard = variant(kKeyboard), .touch = touch, .playStation = playStation});
  MenuAtlas atlas = menuAtlas(kit, game.name, newHash);
  for (const auto &[name, png] : atlas.touch) {
    touch(name, png);
  }
  for (const auto &[name, png] : atlas.playStation) {
    playStation(name, png);
  }
  Files drawn = std::move(atlas.images);
  PromptSheet prompts = promptSheet(kit, game.name, keys, newHash);
  add(others, std::move(prompts.files));
  add(others, roomMaps(files.game()));
  if (game.name == kStaffNotesGame) {
    others.emplace(kStaffNotesArchive, withStaffNotes(files.read(kStaffNotesArchive)));
  }
  add(drawn, std::move(prompts.images));
  if (set.ivy) {
    add(drawn, vegetation::ivyPackImages(newHash));
  }
  for (const auto &[name, png] : drawn) {
    menu(name, png);
  }
  hudIcons(kit, game.name, read, pack, code, icon, menu);
  if (packFolder && set.textures && set.textures->fixes) {
    add(images.fixed, fixedImages(kit, *set.textures->fixes, *packFolder));
    for (std::string &name : leftOutImages(kit, *set.textures->fixes)) {
      menus.insert(std::move(name));
    }
  }

  say("Putting it in place");
  writeMods(mods, rooms, others);
  mods.record({{"patch", std::string(game.name)}, {"stairs", set.stairs ? "yes" : "no"}});
  writeTextures(shown, pack, images, std::move(menus), rooms);
  shown.record({{"textures", copiedFolder                 ? "copied"
                             : packFolder && set.textures ? set.textures->name
                                                          : ""},
                {"hud", set.hud},
                {"text", set.text}});
  copied.takeOut();
  // Every refusal comes before the first file of the last set is taken out.
  const std::vector<fs::path> oldMods = mods.placed();
  const std::vector<fs::path> oldTextures = shown.placed();
  mods.replace(oldMods);
  shown.replace(oldTextures);
  say("Done");
}

} // namespace z3d::setup
