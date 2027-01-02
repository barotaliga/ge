// The tables of kinds, a row a kind, and the look through a player's file (asset_kinds.hpp).
//
// ge:summary The kinds tables of the four games, names by kind, a sound or a model read to check it
// ge:keywords asset-kinds-table kind-row words_in first-fit model-frames skin-file missing-picture
// ge:skill classic vfs agent-interface
// ge:test tests/classic_content_asset_kinds_test.cpp
#include "shooters_edge/classic/content/asset_kinds.hpp"

#include <algorithm>
#include <array>
#include <set>

#include "audio/sound_file.hpp"
#include "morph/model.hpp"
#include "morph/read.hpp"
#include "shooters_edge/classic/content/known_pictures.hpp"
#include "shooters_edge/classic/content/own_pictures.hpp"
#include "shooters_edge/classic/content/sound_files.hpp"
#include "shooters_edge/classic/content/soundtrack.hpp"
#include "vfs/search.hpp"

namespace ge::classic::content {

namespace {

constexpr std::string_view kPicture = ".png .tga .jpg, up to 8 times the game's own in size";
constexpr std::string_view kWall =
    "a map reads its walls by name, so one picture changes every wall of that name";
constexpr std::string_view kSound =
    ".wav, .flac, .ogg or .mp3, any rate, one or two channels; the game's own is a .wav";
constexpr std::string_view kSounds = ".wav .flac .ogg .mp3";
constexpr std::string_view kSoundMind =
    "a sound that goes round (a lift, a lamp) keeps its loop only when the file marks "
    "one: a mark in a .wav, LOOPSTART and LOOPLENGTH tags in the others";
constexpr std::string_view kMapMind =
    "a map under a game's own name is played by you alone: servers refuse a map that differs";
constexpr std::string_view kFrames =
    "the game plays its frames by number: as many as the game's own, in the same order";

constexpr std::array kFirst = {
    FileKind{"walls", "walls, floors, water and skies painted on a map", "textures/", "", kPicture,
             kWall, true},
    FileKind{"letters", "the letters of the console, the menus and the messages",
             "textures/charsets/", "", "a square picture of 16 by 16 letters", "", true},
    FileKind{"hud", "the status bar: numbers, faces, weapons, armour, ammunition", "textures/wad/",
             "", kPicture, "see-through where the game's own is", true},
    FileKind{"menus", "the menus' titles and boxes, the console's back, the loading sign", "gfx/",
             "", kPicture, "see-through where the game's own is", true},
    FileKind{"skins", "what a model is painted with, a picture a skin: player.mdl_0", "progs/", "",
             kPicture, "laid out as the game's own: take that out first and paint over it", true},
    FileKind{"held", "the weapon in your hands", "progs/v_", ".mdl", ".mdl", kFrames},
    FileKind{"models", "players, monsters, items, missiles, gibs, torches", "progs/", ".mdl",
             ".mdl", kFrames},
    FileKind{"sprites", "flat pictures in the world: the explosion, bubbles, a light", "progs/",
             ".spr", ".spr",
             "the explosion is drawn by our own effect in the modern look: r_explosions 0 shows "
             "the sprite"},
    FileKind{"boxes", "ammunition and health boxes, small maps of their own", "maps/b_", ".bsp",
             ".bsp", "loaded as a map is"},
    FileKind{"maps", "the levels", "maps/", ".bsp", ".bsp, or a .pak of a map and its files",
             kMapMind},
    FileKind{"lights", "a map's coloured light", "maps/ lits/", ".lit", ".lit",
             "made for one map, and for that version of it"},
    FileKind{"things", "what stands where in a map, in the place of its own list", "maps/", ".ent",
             "text", "read by the server: on someone else's it changes nothing"},
    FileKind{"places", "the names of places in team messages", "locs/", ".loc", "text", ""},
    FileKind{"sounds", "every sound", "sound/", kSounds, kSound, kSoundMind},
    FileKind{"music", "the disc's tracks, 2 to 11", "music/", kSounds,
             ".flac, .wav, .ogg or .mp3 named track02 and so on",
             "it goes round as a whole, or as its LOOPSTART and LOOPLENGTH tags say"},
    FileKind{"skies", "six pictures of a sky: name and rt lf ft bk up dn", "env/ gfx/env/", "",
             kPicture, "shown with r_skyname <name>", true},
    FileKind{"crosshairs", "the aim in the middle of the screen", "crosshairs/", "",
             ".png .tga .jpg, see-through round it", "chosen with crosshair_image <name>", true},
    FileKind{"levelshots", "a map's picture in the menus and while it loads", "levelshots/", "",
             kPicture, "named as the map", true},
    FileKind{"demos", "recorded games", "", ".dem .qwd .mvd", "", ""},
};

constexpr std::array kSecond = {
    FileKind{"walls", "walls, floors, water painted on a map", "textures/", "", kPicture, kWall,
             true},
    FileKind{"letters", "the letters of the console, the menus and the messages", "pics/conchars",
             "", "a square picture of 16 by 16 letters", "", true},
    FileKind{"menus", "the menus' titles, lines and boxes, the console's back, the loading sign",
             "pics/m_ pics/conback pics/loading pics/pause pics/quit pics/backtile", "", kPicture,
             "see-through where the game's own is", true},
    FileKind{"hud", "the status bar: numbers, weapons, items, ammunition, the crosshairs", "pics/",
             "", kPicture, "see-through where the game's own is", true},
    FileKind{"player skins", "what a player figure is painted with: players/male/grunt", "players/",
             "", kPicture,
             "a new name is a new skin: with its small picture <name>_i beside it the menu lists "
             "it",
             true},
    FileKind{"skins", "what a model is painted with: .../skin", "models/ sprites/", "", kPicture,
             "laid out as the game's own: take that out first and paint over it", true},
    FileKind{"players", "player figures: a folder each with tris.md2, weapon.md2 and skins",
             "players/", ".md2", ".md2", "a new folder is a new figure for the menu"},
    FileKind{"held", "the weapon in your hands", "models/weapons/v_", ".md2", ".md2", kFrames},
    FileKind{"models", "monsters, weapons on the floor, items, missiles, gibs", "models/", ".md2",
             ".md2", kFrames},
    FileKind{"sprites", "flat pictures in the world: explosions, bubbles, the BFG's ball",
             "sprites/", ".sp2", ".sp2, which names its pictures",
             "paint its pictures instead: they are among the skins"},
    FileKind{"maps", "the levels", "maps/", ".bsp", ".bsp, or a .pak of a map and its files",
             kMapMind},
    FileKind{"things", "what stands where in a map, in the place of its own list", "maps/", ".ent",
             "text", "read by the server, where its sv_entpath names the folder: sv_entpath maps"},
    FileKind{"player sounds", "a player figure's own voice", "players/", kSounds, kSound, ""},
    FileKind{"sounds", "every sound", "sound/", kSounds, kSound, kSoundMind},
    FileKind{"music", "the disc's tracks, 2 to 11", "music/", kSounds,
             ".flac, .wav, .ogg or .mp3 named track02 and so on",
             "it goes round as a whole, or as its LOOPSTART and LOOPLENGTH tags say"},
    FileKind{"skies", "six pictures of a sky: name and rt lf ft bk up dn", "env/", "", kPicture,
             "under the map's own sky name it shows by itself", true},
    FileKind{"crosshairs", "the aim in the middle of the screen", "crosshairs/", "",
             ".png .tga .jpg, see-through round it", "chosen with crosshair_image <name>", true},
    FileKind{"levelshots", "a map's picture in the menus and while it loads", "levelshots/", "",
             kPicture, "named as the map", true},
    FileKind{"films", "the films between the units", "video/", ".cin", ".cin", ""},
    FileKind{"demos", "recorded games", "demos/", ".dm2", "", ""},
};

constexpr std::array kThird = {
    FileKind{"walls", "walls, floors, water, skies and effects on a map", "textures/", "", kPicture,
             kWall, true},
    FileKind{"letters", "the letters of the console and the messages", "gfx/2d/bigchars", "",
             "a square picture of 16 by 16 letters", "", true},
    FileKind{"hud", "the status bar: numbers, weapons, items, the crosshairs",
             "icons/ gfx/2d/ gfx/damage/", "", kPicture, "see-through where the game's own is",
             true},
    FileKind{"menus", "the menus' pictures, the console's back, the loading screen",
             "menu/ gfx/misc/ gfx/ ui/", "", kPicture, "see-through where the game's own is", true},
    FileKind{"player skins", "what a player figure is painted with", "models/players/", "",
             kPicture, "a new skin also needs its .skin files and icon_<name>", true},
    FileKind{"skins", "what a model is painted with", "models/ sprites/", "", kPicture,
             "laid out as the game's own: take that out first and paint over it", true},
    FileKind{"players",
             "player figures: a folder each with head, upper and lower .md3 (Wolfenstein: body.mds "
             "and head.mdc), .skin files and the movements' .cfg",
             "models/players/", ".md3 .skin .cfg .mds", ".md3 and its files, all of a folder",
             "a new folder is a new figure for the menu; others see it only if they have it too"},
    FileKind{"held", "the weapons, in the hand and carried: <name>.md3, _hand, _barrel, _flash",
             "models/weapons2/ models/weapons/", ".md3 .mdc", ".md3",
             "its tags tell where the flash and the barrel go: the same names as the game's own"},
    FileKind{"models", "items, missiles, gibs, things on a map", "models/", ".md3 .mdc .mds",
             ".md3", kFrames},
    FileKind{"shaders", "how a surface is drawn: layers, glow, movement, a sky's boxes", "scripts/",
             ".shader", "text",
             "a picture under a name a shader paints is drawn through that shader"},
    FileKind{"maps", "the levels", "maps/", ".bsp", ".bsp, in a .pk3 with all its files", kMapMind},
    FileKind{"bot maps", "where bots can walk on a map", "maps/", ".aas", ".aas",
             "made for that version of the map"},
    FileKind{"player sounds", "a player figure's own voice", "sound/player/", kSounds, kSound, ""},
    FileKind{"sounds", "every sound", "sound/", kSounds, kSound, kSoundMind},
    FileKind{"music", "the levels' music, an intro and a loop", "music/ sound/music/", kSounds,
             kSound, ""},
    FileKind{"skies", "six pictures of a sky: name and _rt _lf _ft _bk _up _dn", "env/", "",
             kPicture, "shown with r_skyname <name>, or named by the map's shader", true},
    FileKind{"crosshairs", "the aim in the middle of the screen", "crosshairs/", "",
             ".png .tga .jpg, see-through round it", "chosen with crosshair_image <name>", true},
    FileKind{"levelshots", "a map's picture in the menus and while it loads", "levelshots/", "",
             kPicture, "named as the map", true},
    FileKind{"films", "the films", "video/", ".roq", ".roq", ""},
    FileKind{"demos", "recorded games", "demos/", ".dm_66 .dm_67 .dm_68 .dm_60", "", ""},
};

// Whether one of `words` (apart by a space) is how `name` starts, or ends.
template <typename Fits>
bool any_word(std::string_view words, const Fits& fits) {
  while (!words.empty()) {
    const size_t cut = std::min(words.find(' '), words.size());
    if (cut > 0 && fits(words.substr(0, cut))) return true;
    words.remove_prefix(std::min(cut + 1, words.size()));
  }
  return false;
}

std::string_view ending_of(std::string_view name) {
  const size_t dot = name.rfind('.'), cut = name.rfind('/');
  return dot == std::string_view::npos || (cut != std::string_view::npos && dot < cut)
             ? std::string_view{}
             : name.substr(dot);
}

bool picture_name(std::string_view name) {
  return any_word(".png .tga .jpg .jpeg .pcx .wal .lmp .link",
                  [&](std::string_view e) { return ending_of(name) == e; });
}

// The row of the longest place the name starts with, its ending one of the row's.
const FileKind* fitting(std::span<const FileKind> rows, std::string_view name, bool pictures) {
  const FileKind* best = nullptr;
  size_t longest = 0;
  for (const FileKind& k : rows) {
    if (k.pictures != pictures) continue;
    if (!pictures && !any_word(k.endings, [&](std::string_view e) { return ending_of(name) == e; }))
      continue;
    const auto starts = [&](std::string_view s) {
      if (!name.starts_with(s) || s.size() <= longest) return false;
      longest = s.size();
      return true;
    };
    bool fits = false;
    any_word(k.starts, [&](std::string_view s) {
      fits = starts(s) || fits;
      return false;
    });
    if (fits || (k.starts.empty() && best == nullptr)) best = &k;
  }
  return best;
}

bool read_any_model(std::span<const uint8_t> bytes, const std::string& name, morph::Model* out,
                    std::string* error) {
  return morph::read_model(bytes, name, out, error);
}

bool there(const SearchPath& files, std::string stem) {
  if (const std::string_view e = ending_of(stem); !e.empty()) stem.resize(stem.size() - e.size());
  for (const char* e : {".tga", ".jpg", ".png", ".pcx"})
    if (vfs::find(files.vfs, stem + e) != nullptr) return true;
  return false;
}

}  // namespace

std::span<const FileKind> asset_kinds(const Profile& content) {
  if (content.id == "q2") return kSecond;
  if (content.id == "q3" || content.id == "rtcw") return kThird;
  // A game of one named archive keeps its files by their place in its list, not by folder and
  // ending.
  if (!content.archives.empty()) return {};
  return kFirst;
}

const FileKind* find_kind(const Profile& content, std::string_view word) {
  if (word.empty()) return nullptr;
  for (const FileKind& k : asset_kinds(content))
    if (k.word == word || (k.word.size() == word.size() + 1 && k.word.starts_with(word))) return &k;
  // Other words an agent or a player says for them.
  static constexpr std::pair<std::string_view, std::string_view> kAlso[] = {
      {"textures", "walls"},   {"texture", "walls"},    {"charset", "letters"},
      {"charsets", "letters"}, {"font", "letters"},     {"fonts", "letters"},
      {"icons", "hud"},        {"statusbar", "hud"},    {"pictures", "menus"},
      {"menu", "menus"},       {"weapons", "held"},     {"viewmodels", "held"},
      {"sky", "skies"},        {"entities", "things"},  {"locs", "places"},
      {"videos", "films"},     {"cinematics", "films"}, {"scripts", "shaders"}};
  for (const auto& [said, ours] : kAlso)
    if (said == word) return find_kind(content, ours);
  return nullptr;
}

const FileKind* kind_of(const Profile& content, std::string_view name) {
  const bool picture =
      ending_of(name).empty() || picture_name(name) ||
      (!any_word(".mdl .spr .md2 .sp2 .md3 .mdc .mds .wav .flac .ogg .mp3 .bsp .lit .ent "
                 ".loc .skin .cfg .shader .aas .cin .roq",
                 [&](std::string_view e) { return ending_of(name) == e; }) &&
       name.find(".mdl_") != std::string_view::npos);
  return fitting(asset_kinds(content), name, picture);
}

std::vector<std::string> files_of(const SearchPath& files, const Profile& content,
                                  const FileKind& kind) {
  std::set<std::string> out;
  const auto take = [&](std::string_view name) {
    if (fitting(asset_kinds(content), name, kind.pictures) == &kind) out.emplace(name);
  };
  if (kind.pictures) {
    for (const auto& [name, size] : known_pictures(files, content)) take(name);
    // Pictures the packs keep whole, not among the ones a texture pack stands for (the skies).
    for (const vfs::Listed& l : vfs::list(files.vfs))
      if (picture_name(l.name) && !l.name.ends_with(".link"))
        take(l.name.substr(0, l.name.size() - ending_of(l.name).size()));
  } else {
    for (const vfs::Listed& l : vfs::list(files.vfs)) take(l.name);
  }
  return {out.begin(), out.end()};
}

std::vector<std::string> places_named(const SearchPath& files, std::string_view file) {
  std::vector<std::string> out;
  if (file.empty()) return out;
  for (const vfs::Listed& l : vfs::list(files.vfs))
    if (l.name.ends_with(file) &&
        (l.name.size() == file.size() || l.name[l.name.size() - file.size() - 1] == '/'))
      out.emplace_back(l.name);
  return out;
}

std::map<std::string, std::vector<std::string>> music_of_maps(const SearchPath& files,
                                                              const Profile& content) {
  std::map<std::string, std::vector<std::string>> out;
  const auto u32 = [](std::span<const uint8_t> b, size_t at) {
    return at + 4 > b.size() ? 0u
                             : uint32_t(b[at]) | uint32_t(b[at + 1]) << 8 |
                                   uint32_t(b[at + 2]) << 16 | uint32_t(b[at + 3]) << 24;
  };
  // The file that plays for a name: its own, or another ending's mounted over it.
  const auto heard = [&files](const std::string& name) {
    const std::vector<std::string> names = audio::sound_names(name);
    return names[static_cast<size_t>(std::max(vfs::find_any(files.vfs, names, nullptr), 0))];
  };
  for (const std::string& map : map_names(files, content)) {
    std::vector<uint8_t> store;
    const std::span<const uint8_t> b = find_file(files, asset_path(content.maps, map), store);
    // The things' text is the first lump of every family; two of them have a mark before it.
    const size_t lumps = b.size() > 4 && b[0] == 'I' ? 8 : 4;
    const size_t at = u32(b, lumps), size = u32(b, lumps + 4);
    if (at > b.size() || size > b.size() - at) continue;
    const std::string_view text(reinterpret_cast<const char*>(b.data()) + at, size);
    if (soundtrack_of(content.id) != nullptr) {
      if (const int n = level_track(text); n > 1) {
        out[heard("music/" + track_file(n))].push_back(map);
      }
      continue;
    }
    // An intro, and the loop after it.
    const std::string_view world = text.substr(0, text.find('}'));
    size_t from = world.find("\"music\"");
    from = from == std::string_view::npos ? from : world.find('"', from + 7);
    if (from == std::string_view::npos) continue;
    const size_t to = std::min(world.find('"', from + 1), world.size());
    std::set<std::string> named;
    any_word(world.substr(from + 1, to - from - 1), [&](std::string_view w) {
      std::string name = own_key(w);
      std::replace(name.begin(), name.end(), '\\', '/');
      if (ending_of(name).empty()) name += ".wav";
      named.insert(std::move(name));
      return false;
    });
    for (const std::string& name : named) out[heard(name)].push_back(map);
  }
  return out;
}

std::vector<std::string> pictures_of(const SearchPath& files, std::string_view name,
                                     std::span<const uint8_t> bytes) {
  const std::string_view ending = ending_of(name);
  std::set<std::string> out;
  if (ending == ".sp2") {
    morph::Sprite s;
    std::string why;
    if (morph::read_sprite(bytes, std::string(name), &s, &why))
      for (const morph::SpriteFrame& f : s.frames) out.insert(f.picture);
    out.erase("");
    return {out.begin(), out.end()};
  }
  if (ending != ".md2" && ending != ".md3" && ending != ".mdc") return {};
  morph::Model m;
  std::string why;
  if (!read_any_model(bytes, std::string(name), &m, &why)) return {};
  out.insert(m.skin_paths.begin(), m.skin_paths.end());
  for (const morph::Surface& s : m.surfaces) out.insert(s.materials.begin(), s.materials.end());
  // A figure's skin files: head_blue.skin beside head.md3, a line a surface.
  const std::string stem(name.substr(0, name.size() - ending.size()));
  for (const vfs::Listed& l : vfs::list(files.vfs)) {
    if (!l.name.starts_with(stem + "_") || !l.name.ends_with(".skin")) continue;
    std::vector<uint8_t> text;
    if (!vfs::read(files.vfs, l.ref, &text, &why)) continue;
    std::string line;
    text.push_back('\n');
    for (const uint8_t c : text) {
      if (c != '\n' && c != '\r') {
        line += char(c);
        continue;
      }
      const size_t comma = line.find(',');
      std::string picture = comma == std::string::npos ? "" : line.substr(comma + 1);
      picture.erase(std::remove_if(picture.begin(), picture.end(),
                                   [](char x) { return x == ' ' || x == '\t'; }),
                    picture.end());
      out.insert(picture);
      line.clear();
    }
  }
  out.erase("");
  out.erase("nodraw");
  return {out.begin(), out.end()};
}

std::string unfit(const SearchPath& files, std::string_view to, std::span<const uint8_t> bytes,
                  std::vector<std::string>* mind) {
  const std::string_view ending = ending_of(to);
  const std::string name(to);
  std::string why;
  if (audio::is_sound_name(to)) {
    audio::Pcm pcm;
    if (!audio::read_sound_mono(bytes, name, &pcm, &why)) return "it is not a sound the games play";
    if (pcm.loops()) return {};
    std::vector<uint8_t> store;
    audio::Pcm own;
    const std::span<const uint8_t> theirs = find_sound(files, to, store);
    if (!theirs.empty() && audio::read_sound_mono(theirs, name, &own, &why) && own.loops())
      mind->push_back("the game's own goes round and this one marks no loop: it is heard once");
    return {};
  }
  if (ending == ".spr" || ending == ".sp2") {
    morph::Sprite s;
    return morph::read_sprite(bytes, name, &s, &why) ? "" : "it is not a sprite the games can read";
  }
  if (ending != ".mdl" && ending != ".md2" && ending != ".md3" && ending != ".mdc") return {};
  morph::Model m;
  if (!read_any_model(bytes, name, &m, &why)) return "it is not a model the games can read";
  std::vector<uint8_t> store;
  const std::span<const uint8_t> theirs = find_file(files, to, store);
  morph::Model own;
  if (theirs.empty() || !read_any_model(theirs, name, &own, &why)) return {};
  if (m.frames.size() < own.frames.size())
    mind->push_back("it has " + std::to_string(m.frames.size()) +
                    (m.frames.size() == 1 ? " frame" : " frames") + " and the game's own " +
                    std::to_string(own.frames.size()) + ": it stands still where they are missing");
  for (const std::string& tag : own.tag_names)
    if (std::find(m.tag_names.begin(), m.tag_names.end(), tag) == m.tag_names.end())
      mind->push_back("it lacks the game's own " + tag + ": what hangs there is not drawn");
  for (const std::string& p : pictures_of(files, to, bytes))
    if (ending == ".md2" && !there(files, p))
      mind->push_back("its picture " + p + " is not in the game: bring it in the same pack");
  return {};
}

}  // namespace ge::classic::content
