// The player CLI's files commands (files.hpp).
//
// ge:summary secli files, files list, which, check, add and remove: what they say as text and JSON
// ge:keywords files-list asset-kinds names-of-a-kind
// ge:keywords secli files which-file-wins check_pack install_pack remove_pack texture-pack charset
// ge:skill shooter agent-interface
// ge:test tests/shooters_edge_cli_files_test.cpp
#include "shooters_edge/cli/files.hpp"

#include <algorithm>
#include <array>
#include <filesystem>
#include <map>
#include <set>
#include <string>
#include <utility>

#include "audio/sound_file.hpp"
#include "core/json_write.hpp"
#include "core/read_file.hpp"
#include "shooters_edge/classic/content/asset_kinds.hpp"
#include "shooters_edge/classic/content/files.hpp"
#include "shooters_edge/classic/content/game_homes.hpp"
#include "shooters_edge/classic/content/known_pictures.hpp"
#include "shooters_edge/classic/content/load_order.hpp"
#include "shooters_edge/classic/content/own_packs.hpp"
#include "shooters_edge/classic/content/own_pictures.hpp"
#include "shooters_edge/cli/spec_internal.hpp"

namespace shooters_edge::cli {

namespace {

namespace fs = std::filesystem;
namespace gc = ge::gamecli;
namespace content = ge::classic::content;
namespace vfs = ge::vfs;
using ge::core::json_arr;
using ge::core::json_bool;
using ge::core::json_num;
using ge::core::json_obj;
using ge::core::json_str;
using namespace detail::spec;

std::string strings(const std::vector<std::string>& words) {
  std::vector<std::string> out;
  out.reserve(words.size());
  for (const std::string& w : words) out.push_back(json_str(w));
  return json_arr(out);
}

std::string number(uint64_t n) { return json_num(static_cast<long long>(n)); }

// THE GAME NAMED, its files as the window opens them.
struct Opened {
  const content::Profile* game = nullptr;
  std::string word;  // as the player named it
  std::string root;  // holds the base folder
  fs::path keeps;    // where the player's own files for the base folder go
  content::SearchPath files;
  content::KnownPictures known;

  std::string_view base() const { return game->base_dir; }
};

// The game folder the window plays, or the one `--game` names.
bool open_files(const gc::Ctx& ctx, Opened& o, std::string* error) {
  const std::string folder = ctx.has("game") ? ctx.flag("game") : cl::game_of(o.root, *o.game);
  // Both programs' packs of a game that has two: a picture of either is the game's.
  return content::open_whole_game(o.root, folder, o.files, *error, *o.game);
}

// The game the first word names, taken off the words; false when it was refused (`*exit`).
bool open_named(gc::Ctx& ctx, const char* usage, Opened* out, int* exit) {
  std::string id;
  if (!ctx.words.empty())
    for (const gc::GameWord& g : ctx.spec.game_words)
      if (ctx.words[0] == g.word) id = g.value;
  if (id.empty() && !ctx.words.empty() && content::find_profile(ctx.words[0]) != nullptr)
    id = ctx.words[0];
  if (id.empty() && !ctx.words.empty() && ctx.words[0] == "wolfenstein") id = "rtcw";
  if (id.empty() && !ctx.words.empty() && ctx.words[0] == "doom2") id = "doom";
  out->game = id.empty() ? nullptr : content::find_profile(id);
  if (out->game == nullptr) {
    *exit = gc::refuse(ctx, 2, "say which game first: quake, quake2, quake3, wolfenstein or doom",
                       usage);
    return false;
  }
  out->word = ctx.words[0];
  ctx.words.erase(ctx.words.begin());
  out->root = base_game(ctx).dir(id);
  if (out->root.empty()) out->root = taken_copy(ctx, *out->game);
  std::string error;
  if (out->root.empty() || !open_files(ctx, *out, &error)) {
    *exit = gc::refuse(
        ctx, 1,
        std::string(out->game->what) +
            (out->root.empty() ? " is not added" : " does not open in " + out->root + ": " + error),
        "secli games find <folder>");
    return false;
  }
  out->keeps = content::kept_path((fs::path(out->root) / out->game->base_dir).string());
  return true;
}

// A word of the line offered next. A name from a download may hold what a shell would run: then it
// stands in single quotes, where nothing is.
std::string in_quotes(const std::string& s) {
  if (s.find_first_of("\"$`\\!") == std::string::npos) return "\"" + s + "\"";
  std::string out = "'";
  for (const char c : s)
    if (c == '\'')
      out += "'\\''";
    else
      out += c;
  return out + "'";
}

// WHICH FILE.

constexpr std::array<std::string_view, 3> kEndings = {".png", ".tga", ".jpg"};

std::string stem_of(std::string_view name) {
  const size_t dot = name.rfind('.');
  const bool ends = dot != std::string_view::npos && name.find('/', dot) == std::string_view::npos;
  // `player.mdl_0` ends in no ending.
  const std::string_view ending = ends ? name.substr(dot) : std::string_view{};
  const bool picture = std::ranges::find(kEndings, ending) != kEndings.end() || ending == ".jpeg" ||
                       ending == ".lmp" || ending == ".pcx" || ending == ".wal" ||
                       ending == ".link";
  return std::string(picture ? name.substr(0, dot) : name);
}

bool coloured(const content::Profile& game) { return game.palette.empty(); }

// The places the game looks for the player's picture over `stem`, the first wins.
std::vector<std::string> places_of(const Opened& o, const std::string& stem,
                                   const std::string& map) {
  const std::string_view id = o.game->id;
  const auto after = [&](std::string_view folder) { return stem.substr(folder.size()); };
  if (id == "q1" && (stem == content::letters_place(*o.game) || stem == "gfx/conchars"))
    return {"textures/charsets/conchars", "gfx/conchars"};
  if (id == "q2" && stem == "pics/conchars") return {stem, "textures/charsets/conchars"};
  if (id == "q1" && stem.starts_with("textures/wad/"))
    return {stem, "gfx/" + after("textures/wad/")};
  if (id == "q1" && stem.starts_with("textures/gfx/"))
    return {stem, "gfx/" + after("textures/gfx/")};
  if (id == "q1" && stem.starts_with("gfx/") && stem.find('/', 4) == std::string::npos)
    return {"textures/wad/" + after("gfx/"), "textures/gfx/" + after("gfx/"), stem};
  if (id == "q1" && (stem.starts_with("progs/") || stem.starts_with("textures/models/"))) {
    std::string plain = after(stem.starts_with("progs/") ? "progs/" : "textures/models/");
    std::string beside = plain;
    if (const size_t at = plain.find(".mdl_"); at != std::string::npos)
      plain.erase(at, 4);
    else if (const size_t k = plain.rfind('_'); k != std::string::npos)
      beside = plain.substr(0, k) + ".mdl" + plain.substr(k);
    return {"progs/" + beside, "textures/models/" + plain, "textures/" + plain};
  }
  if (stem.starts_with("textures/")) return content::own_places(o.files, map, stem);
  return {stem};
}

struct Holder {
  std::string name;  // the place, its ending on
  std::string kind;  // loose, texture_pack, pack
  std::string at;    // the file on disk, or the archive that holds it
  uint64_t size = 0;
  int width = 0, height = 0;
  bool wins = false;
  // A texture pack answers with and without `textures/`: one file under two names is one holder.
  bool operator==(const Holder& h) const {
    const auto bare = [](std::string_view n) {
      return n.starts_with("textures/") ? n.substr(9) : n;
    };
    return at == h.at && (name == h.name ||
                          (kind == "texture_pack" && h.kind == kind && bare(name) == bare(h.name)));
  }
};

void measure(Holder* h, std::span<const uint8_t> bytes) {
  h->size = bytes.size();
  content::picture_size(bytes, std::string_view(h->name).substr(h->name.rfind('.')), &h->width,
                        &h->height);
}

Holder mounted(const content::SearchPath& files, const std::string& name, const vfs::FileRef& ref) {
  const vfs::Source& s = files.vfs.sources[ref.source];
  const bool folder = s.kind == vfs::SourceKind::directory;
  Holder h{name, folder ? "loose" : "pack", s.path, ref.size, 0, 0, false};
  if (folder) h.at = (fs::path(s.path) / std::string(vfs::stored_name(files.vfs, ref))).string();
  std::vector<uint8_t> bytes;
  if (vfs::read(files.vfs, ref, &bytes, nullptr)) measure(&h, bytes);
  return h;
}

// Everything that holds `name`, the one the game takes first. `over`: own_pictures.hpp.
void holders_of(const Opened& o, const std::string& name, const std::string& over,
                std::vector<Holder>* out) {
  const auto put = [&](Holder h) {
    if (std::ranges::find(*out, h) == out->end()) out->push_back(std::move(h));
  };
  const content::OwnWhere won = content::where_own(o.files, name, over);
  const auto packed = [&](const vfs::SearchPath& packs, const vfs::FileRef& ref) {
    Holder h{name, "texture_pack", packs.sources[ref.source].path, ref.size, 0, 0, false};
    std::vector<uint8_t> bytes;
    if (vfs::read(packs, ref, &bytes, nullptr)) measure(&h, bytes);
    return h;
  };
  if (won.kind == content::OwnKind::loose) {
    Holder h{name, "loose", won.path, 0, 0, 0, false};
    std::vector<uint8_t> bytes;
    if (ge::core::read_file(won.path, bytes)) measure(&h, bytes);
    put(h);
  }
  if (won.kind == content::OwnKind::packed) put(packed(won.own->packs, won.file));
  if (won.kind == content::OwnKind::mounted) put(mounted(o.files, name, won.file));
  if (won.own != nullptr)
    for (const auto* shelf : {&won.own->packed, &won.own->loosely})
      if (const auto it = shelf->find(name); it != shelf->end())
        put(packed(won.own->packs, it->second));
  size_t below = o.files.vfs.sources.size();
  while (const auto ref = vfs::find_below(o.files.vfs, name, below)) {
    put(mounted(o.files, name, *ref));
    below = ref->source;
  }
}

struct Which {
  std::string stem;                 // what was asked for, as the game names it
  std::vector<std::string> places;  // where the player's may lie
  std::vector<Holder> player;       // the player's, the one shown first
  std::vector<Holder> own;          // the game's own, the one shown first
  std::string like;                 // a file: its name
};

Which which(const Opened& o, const std::string& stem, const std::string& map) {
  Which w;
  w.stem = stem;
  w.places = places_of(o, stem, map);
  const bool colour = coloured(*o.game);
  const std::string over = colour ? content::theirs_of(o.files, stem) : "";
  std::vector<Holder> all;
  for (const std::string& place : w.places)
    for (const std::string_view ending : kEndings)
      holders_of(o, place + std::string(ending), over, &all);
  // A full-colour game's packs hold its own pictures under the same names.
  for (Holder& h : all) (colour && h.kind == "pack" ? w.own : w.player).push_back(std::move(h));
  for (const char* ending : {".lmp", ".pcx", ".wal"})
    if (const vfs::FileRef* ref = vfs::find(o.files.vfs, stem + ending); ref != nullptr)
      w.own.push_back(mounted(o.files, stem + ending, *ref));
  if (!w.player.empty()) {
    const Holder& first = w.player.front();
    const bool shown = content::where_own(o.files, first.name, over).kind != content::OwnKind::none;
    w.player.front().wins = shown;
  }
  if (!w.own.empty() && (w.player.empty() || !w.player.front().wins)) w.own.front().wins = true;
  return w;
}

// Each wall the player has a picture of for some maps alone, by its name for every map, with those
// maps: there that picture goes before the one for every map.
using MapsOwn = std::map<std::string, std::set<std::string>>;
MapsOwn maps_own(const Opened& o) {
  MapsOwn out;
  const auto one = [&](std::string_view name) {
    const std::string key = content::own_key(name);
    if (!key.starts_with("textures/")) return;
    const size_t cut = key.find('/', 9), dot = key.rfind('.');
    if (cut == std::string::npos || dot == std::string::npos || dot < cut) return;
    const std::string folder = key.substr(9, cut - 9);
    if (vfs::find(o.files.vfs, "maps/" + folder + ".bsp") == nullptr) return;
    const std::string_view ending = std::string_view(key).substr(dot);
    if (std::ranges::find(kEndings, ending) == kEndings.end() && ending != ".link") return;
    out["textures/" + key.substr(cut + 1, dot - cut - 1)].insert(folder);
  };
  if (const auto own = content::own_listing(o.files); own != nullptr) {
    for (const auto& [name, at] : own->loose) one(name);
    for (const auto& [name, at] : own->packed) one(name);
    for (const auto& [name, at] : own->loosely) one(name);
  }
  for (const vfs::Source& src : o.files.vfs.sources) {
    for (const std::string& f : src.files) one(f);
    for (const auto& e : src.pak.entries) one(e.path);
    for (const auto& e : src.zip.entries) one(e.name);
  }
  return out;
}

std::string joined(const auto& words, size_t most = 12) {
  std::string out;
  size_t n = 0;
  for (const std::string& w : words) {
    if (n++ == most) return out + " and " + std::to_string(words.size() - most) + " more";
    out += (out.empty() ? "" : ", ") + w;
  }
  return out;
}

std::string size_text(const Holder& h) {
  return h.width > 0 ? std::to_string(h.width) + " x " + std::to_string(h.height)
                     : std::to_string(h.size) + " bytes";
}

std::string holder_json(const Holder& h) {
  return json_obj({{"name", json_str(h.name)},
                   {"kind", json_str(h.kind)},
                   {"file", json_str(h.at)},
                   {"bytes", number(h.size)},
                   {"width", json_num(h.width)},
                   {"height", json_num(h.height)},
                   {"wins", json_bool(h.wins)}});
}

std::string holder_text(const Holder& h) {
  return h.name + " (" + size_text(h) + ") " + (h.kind == "loose" ? "at " : "in ") + h.at;
}

// The game's names with `word` in them: its pictures, then its sounds, models and other files.
std::vector<std::string> names_like(const Opened& o, const std::string& word) {
  std::vector<std::string> out;
  for (const auto& [name, size] : o.known)
    if (name.find(word) != std::string::npos) out.push_back(name);
  for (const vfs::Listed& l : vfs::list(o.files.vfs))
    if (l.name.find(word) != std::string_view::npos && !o.known.contains(stem_of(l.name)))
      out.emplace_back(l.name);
  return out;
}

// Any other file than a picture: the mounted one that wins, then the ones it hides.
int which_file(gc::Ctx& ctx, const Opened& o, const std::string& name) {
  // A sound or a track under each ending it may have, the one mounted last first.
  const std::vector<std::string> names = ge::audio::sound_names(name);
  std::vector<std::pair<uint32_t, Holder>> held;
  for (const std::string& n : names)
    for (size_t below = o.files.vfs.sources.size();;) {
      const auto ref = vfs::find_below(o.files.vfs, n, below);
      if (!ref) break;
      held.emplace_back(ref->source, mounted(o.files, n, *ref));
      below = ref->source;
    }
  std::ranges::stable_sort(held, [](const auto& a, const auto& b) { return a.first > b.first; });
  std::vector<Holder> all;
  all.reserve(held.size());
  for (auto& [source, h] : held) all.push_back(std::move(h));
  if (all.empty())
    return gc::refuse(ctx, 1, std::string(o.game->what) + " has no file " + name,
                      "secli files " + o.word);
  all.front().wins = true;
  std::vector<std::string> rows;
  std::string text;
  for (const Holder& h : all) {
    rows.push_back(holder_json(h));
    text += (h.wins ? "Used: " : "Behind it: ") + holder_text(h) + "\n";
  }
  const content::FileKind* kind = content::kind_of(*o.game, name);
  std::vector<std::string> painted;
  if (std::vector<uint8_t> bytes;
      vfs::find(o.files.vfs, name) != nullptr &&
      vfs::read(o.files.vfs, *vfs::find(o.files.vfs, name), &bytes, nullptr))
    painted = content::pictures_of(o.files, name, bytes);
  if (!painted.empty()) text += "Painted with: " + joined(painted, 40) + "\n";
  if (kind != nullptr) {
    text += "Yours must be: " + std::string(kind->form) + "\n";
    if (!kind->mind.empty()) text += "Mind: " + std::string(kind->mind) + "\n";
  }
  // Loose, it would lose to the packs in some games; `files add` puts it where it wins.
  const std::string yours = "secli files add " + o.word + " <your file> --as=" + in_quotes(name);
  return gc::answer(ctx,
                    json_obj({{"name", json_str(name)},
                              {"known", json_bool(true)},
                              {"kind", json_str(kind == nullptr ? "" : kind->word)},
                              {"painted_with", strings(painted)},
                              {"files", json_arr(rows)},
                              {"put_yours_with", json_str(yours)}}),
                    text + "To put yours before it: " + yours + "\n",
                    all.front().name + " comes from " + all.front().at, "");
}

int cmd_which(gc::Ctx& ctx) {
  constexpr const char* kUsage = "secli files which quake city4_2";
  Opened o;
  int exit = 0;
  if (!open_named(ctx, kUsage, &o, &exit)) return exit;
  if (ctx.words.size() != 1)
    return gc::refuse(ctx, 2, "say which texture, picture or file, by its name in the game",
                      kUsage);
  const std::string asked = content::own_key(ctx.words[0]);
  const size_t dot = asked.rfind('.');
  const std::string ending = dot == std::string::npos ? "" : asked.substr(dot);
  const auto held = [&](const std::string& n) {
    return vfs::find_any(o.files.vfs, ge::audio::sound_names(n), nullptr) >= 0;
  };
  if (stem_of(asked) == asked && held(asked)) return which_file(ctx, o, asked);
  if (stem_of(asked) == asked && asked.starts_with("music/"))  // a track by its number
    if (held(asked + ".flac")) return which_file(ctx, o, asked + ".flac");
  // A model or a sound by its file's name alone: the one place the game has of that name.
  if (stem_of(asked) == asked && !ending.empty())
    if (const auto named = content::places_named(o.files, asked); named.size() == 1)
      return which_file(ctx, o, named[0]);
  o.known = content::known_pictures(o.files, *o.game);
  std::string stem = stem_of(asked);
  if (stem == "charset" || stem == "letters" || stem == "font" || stem == "conchars")
    stem = content::letters_place(*o.game);
  const auto known = [&](const std::string& s) {
    return o.known.contains(s) || o.known.contains(content::without_map_ending(s));
  };
  if (!known(stem)) stem = stem_of(content::place_of(o.known, *o.game, stem + ".png"));
  const Which w = which(o, stem, content::own_key(ctx.flag("map")));
  const bool there = known(stem) || !w.own.empty();
  if (!there && w.player.empty()) {
    const std::vector<std::string> like = names_like(o, stem_of(asked));
    if (like.size() == 1 && vfs::find(o.files.vfs, like[0]) != nullptr)
      return which_file(ctx, o, like[0]);
    std::string why = like.empty()
                          ? std::string(o.game->what) + " has nothing named " + ctx.words[0]
                          : ctx.words[0] + " is a part of more than one name";
    if (like.size() == 1) why = "the whole name is";
    for (size_t i = 0; i < like.size() && i < 12; ++i)
      why += (i > 0 ? ", " : like.size() == 1 ? " " : ": ") + like[i];
    if (like.size() > 12) why += " and " + std::to_string(like.size() - 12) + " more";
    return gc::refuse(ctx, 1, why,
                      like.empty() ? "secli files which " + o.word + " <part of a name>"
                                   : "secli files which " + o.word + " " + like[0]);
  }
  std::string text, short_text;
  const auto it = o.known.find(stem);
  const content::PictureSize size = it == o.known.end() ? content::PictureSize{} : it->second;
  std::vector<std::string> rows, own;
  for (const Holder& h : w.player) {
    rows.push_back(holder_json(h));
    text += (h.wins ? "Drawn: " : "Behind it: ") + holder_text(h) + "\n";
  }
  for (const Holder& h : w.own) {
    own.push_back(holder_json(h));
    text +=
        std::string(h.wins ? "Drawn: " : "Behind it: ") + "the game's own " + holder_text(h) + "\n";
  }
  const bool mine = !w.player.empty() && w.player.front().wins;
  if (!mine && w.own.empty()) text += "Drawn: the game's own " + stem + "\n";
  if (size.width > 0)
    text += "The game's own is " + std::to_string(size.width) + " x " +
            std::to_string(size.height) + "; yours may be up to 8 times as wide and tall\n";
  if (!there) text += std::string(o.game->what) + " has no picture of this name of its own\n";
  std::set<std::string> others;
  if (ctx.flag("map").empty())
    if (const MapsOwn all = maps_own(o); all.contains(stem)) others = all.at(stem);
  if (!others.empty())
    text += "On these maps a picture for that map alone is drawn instead (--map=<map> names it): " +
            joined(others, 40) + "\n";
  const std::vector<std::string> on =
      it == o.known.end() ? std::vector<std::string>{} : it->second.maps;
  if (!on.empty()) text += "Seen on: " + joined(on) + "\n";
  text += "A loose picture may lie in any of these, the first that has one wins:\n";
  for (const std::string& p : w.places)
    text += "  " + (o.keeps / p).string() + "  (.png, .tga or .jpg)\n";
  short_text = mine ? stem + " is drawn from " + w.player.front().at : stem + " is the game's own";
  return gc::answer(
      ctx,
      json_obj({{"name", json_str(stem)},
                {"known", json_bool(there)},
                {"yours_is_drawn", json_bool(mine)},
                {"game_size", json_arr({json_num(size.width), json_num(size.height)})},
                {"yours", json_arr(rows)},
                {"game", json_arr(own)},
                {"other_on_maps", strings({others.begin(), others.end()})},
                {"seen_on_maps", strings(on)},
                {"places", strings(w.places)},
                {"folder", json_str(o.keeps.string())}}),
      text, short_text, "");
}

// WHAT A GAME READS.

bool is_archive(const std::string& key) {
  return key.ends_with(".pak") || key.ends_with(".pk3") || key.ends_with(".pkz") ||
         key.ends_with(".zip");
}

int cmd_files(gc::Ctx& ctx) {
  constexpr const char* kUsage = "secli files quake";
  Opened o;
  int exit = 0;
  if (!open_named(ctx, kUsage, &o, &exit)) return exit;
  if (!ctx.words.empty()) return gc::refuse(ctx, 2, "files takes the game alone", kUsage);
  std::vector<std::string> sources, packs, refused, off, added;
  const auto& all = o.files.vfs.sources;
  std::string text = std::string(o.game->what) + " in " + o.root + "\n";
  text += "Your own files go in " + o.keeps.string() + "\n";
  text += "Textures, skins, letters and status bar pictures, the first wins:\n";
  const auto own = content::own_listing(o.files);
  text += "  loose pictures in textures/, for the map alone before every map's\n";
  if (own != nullptr) {
    for (size_t i = own->packs.sources.size(); i-- > 0;) {
      packs.push_back(own->packs.sources[i].path);
      text += "  " + packs.back() + "\n";
    }
    refused = own->refused;
  }
  text += "Every file, the first wins:\n";
  for (size_t i = all.size(); i-- > 0;) {
    const vfs::Source& s = all[i];
    const bool folder = s.kind == vfs::SourceKind::directory;
    // Packs, and what this program keeps there, are no loose files of the game's.
    const auto loose = [](const std::string& f) {
      const std::string key = content::own_key(f);
      return !is_archive(key) && key != "files-added.txt" && !key.starts_with("settings/") &&
             !key.starts_with("screenshots/") && !key.starts_with("saves/");
    };
    const size_t n = folder ? size_t(std::ranges::count_if(s.files, loose))
                     : s.kind == vfs::SourceKind::pack  ? s.pak.entries.size()
                     : s.kind == vfs::SourceKind::lumps ? s.lumps.lumps.size()
                                                        : s.zip.entries.size();
    sources.push_back(json_obj({{"path", json_str(s.path)},
                                {"kind", json_str(folder ? "folder" : "archive")},
                                {"folder", json_str(s.game)},
                                {"files", number(n)}}));
    text += "  " + s.path + (folder ? " (loose files, " : " (") + std::to_string(n) +
            (folder ? ")" : " files)") +
            (i < o.files.other_program && content::two_programs(*o.game)
                 ? ", the multiplayer game's alone"
                 : "") +
            "\n";
    if (!folder) continue;
    for (const std::string& f : s.files) {
      const std::string key = content::own_key(f);
      const size_t cut = key.rfind('/');
      const std::string file = cut == std::string::npos ? key : key.substr(cut + 1);
      const bool read_there = cut == std::string::npos || key.substr(0, cut) == "textures";
      if (read_there && is_archive(key) && file.starts_with("_") && !coloured(*o.game))
        off.push_back((fs::path(s.path) / f).string());
    }
  }
  const auto lines = [&](const char* head, const std::vector<std::string>& some) {
    if (some.empty()) return;
    text += std::string(head) + "\n";
    for (const std::string& s : some) text += "  " + s + "\n";
  };
  lines("Turned off by the _ before its name:", off);
  lines("Packs that do not read:", refused);
  const std::vector<content::AddedPack> put = content::added_packs(o.keeps);
  if (!put.empty()) text += "Put in with files add:\n";
  for (const content::AddedPack& p : put) {
    std::vector<std::string> files;
    files.reserve(p.files.size());
    text += "  " + p.name + " (from " + p.source + ")\n";
    for (const auto& f : p.files) files.push_back((o.keeps / f.path).string());
    added.push_back(json_obj(
        {{"name", json_str(p.name)}, {"source", json_str(p.source)}, {"files", strings(files)}}));
  }
  return gc::answer(
      ctx,
      json_obj({{"game", json_str(o.game->id)},
                {"root", json_str(o.root)},
                {"your_files", json_str(o.keeps.string())},
                {"texture_packs", strings(packs)},
                {"sources", json_arr(sources)},
                {"off", strings(off)},
                {"refused", strings(refused)},
                {"added", json_arr(added)}}),
      text,
      std::to_string(all.size()) + " sources, " + std::to_string(packs.size()) + " texture packs",
      "secli files which " + o.word + " <name>");
}

// PACKS.

// WHAT THERE IS TO REPLACE, kind by kind, and the names of one kind.
int cmd_list(gc::Ctx& ctx) {
  constexpr const char* kUsage = "secli files list quake sounds";
  Opened o;
  int exit = 0;
  if (!open_named(ctx, kUsage, &o, &exit)) return exit;
  if (ctx.words.size() > 2)
    return gc::refuse(ctx, 2, "say a kind, and a part of a name if you like", kUsage);
  const std::string me = "secli files list " + o.word;
  const auto row = [&](const content::FileKind& k, size_t count) {
    return std::vector<std::pair<std::string, std::string>>{
        {"kind", json_str(k.word)},
        {"what", json_str(k.what)},
        {"folders", json_str(k.starts)},
        {"endings", json_str(k.pictures ? ".png .tga .jpg" : k.endings)},
        {"form", json_str(k.form)},
        {"mind", json_str(k.mind)},
        {"count", number(count)}};
  };
  if (ctx.words.empty()) {
    std::vector<std::string> kinds;
    std::string text;
    for (const content::FileKind& k : content::asset_kinds(*o.game)) {
      const std::vector<std::string> names = content::files_of(o.files, *o.game, k);
      auto fields = row(k, names.size());
      fields.emplace_back("one", json_str(names.empty() ? "" : names[names.size() / 2]));
      kinds.push_back(json_obj(fields));
      text += std::string(k.word) + ": " + std::string(k.what) + "\n  " +
              (names.empty() ? "in " + std::string(k.starts) + ", none in the game's own files"
                             : std::to_string(names.size()) + ", as " + names[names.size() / 2]) +
              "\n";
      if (!k.form.empty()) text += "  yours: " + std::string(k.form) + "\n";
      if (!k.mind.empty()) text += "  mind: " + std::string(k.mind) + "\n";
    }
    return gc::answer(ctx, json_obj({{"game", json_str(o.game->id)}, {"kinds", json_arr(kinds)}}),
                      text, std::string(o.game->what) + " loads these kinds of files",
                      me + " sounds");
  }
  const content::FileKind* k = content::find_kind(*o.game, content::own_key(ctx.words[0]));
  if (k == nullptr) {
    std::string words;
    for (const content::FileKind& one : content::asset_kinds(*o.game))
      words += (words.empty() ? "" : ", ") + std::string(one.word);
    return gc::refuse(ctx, 2, "there is no kind " + ctx.words[0] + "; there are " + words, me);
  }
  std::vector<std::string> names = content::files_of(o.files, *o.game, *k);
  // Two games' tracks are in no pack, and no name of one says what it is: the maps do.
  std::map<std::string, std::vector<std::string>> played;
  if (k->word == "music") played = content::music_of_maps(o.files, *o.game);
  for (const auto& [track, maps] : played)
    if (std::ranges::find(names, track) == names.end()) names.push_back(track);
  std::ranges::sort(names);
  const size_t all = names.size();
  const std::string part = ctx.words.size() == 2 ? content::own_key(ctx.words[1]) : "";
  const auto maps_of = [&](const std::string& n) {
    return played.contains(n) ? played.at(n) : std::vector<std::string>{};
  };
  // A part of a name, or for music the map it is heard on.
  std::erase_if(names, [&](const std::string& n) {
    return n.find(part) == std::string::npos && std::ranges::count(maps_of(n), part) == 0;
  });
  auto fields = row(*k, all);
  fields.emplace_back("names", strings(names));
  std::vector<std::string> rows;
  std::string text;
  for (const std::string& n : names) {
    const std::vector<std::string> maps = maps_of(n);
    text += n + (maps.empty() ? "" : ": " + joined(maps, 40)) + "\n";
    if (!maps.empty()) rows.push_back(json_obj({{"name", json_str(n)}, {"maps", strings(maps)}}));
  }
  if (!rows.empty()) fields.emplace_back("played_on", json_arr(rows));
  return gc::answer(
      ctx, json_obj(fields), text,
      std::to_string(names.size()) + " " + std::string(k->word) + ": " + std::string(k->what),
      names.empty() ? me : "secli files which " + o.word + " " + in_quotes(names[0]));
}

struct Looked {
  Opened o;
  content::PackAsk ask;
  content::PackCheck check;
  std::map<std::string, std::vector<std::string>> played;  // its tracks, the maps each is heard on
};

bool look(gc::Ctx& ctx, const char* usage, Looked* l, int* exit) {
  if (!open_named(ctx, usage, &l->o, exit)) return false;
  if (ctx.words.size() != 1) {
    *exit = gc::refuse(ctx, 2, "say which pack, folder or picture", usage);
    return false;
  }
  l->ask.source = ctx.words[0];
  l->ask.from = ctx.flag("from");
  l->ask.as = ctx.flag("as");
  l->ask.letters = ctx.has("charset");
  l->ask.charset = ctx.flag("charset");
  std::string why;
  if (content::check_pack(l->o.files, *l->o.game, l->ask, &l->check, &why)) {
    std::map<std::string, std::vector<std::string>> all;
    for (const content::PackEntry& e : l->check.take) {
      if (!e.to.starts_with("music/")) continue;
      if (all.empty()) all = content::music_of_maps(l->o.files, *l->o.game);
      // The maps ask for the track by its name, whatever ending this one has.
      for (const auto& [track, maps] : all)
        if (track.substr(0, track.rfind('.')) == e.to.substr(0, e.to.rfind('.')))
          l->played[e.to] = maps;
    }
    return true;
  }
  *exit = gc::refuse(ctx, 1, l->ask.source + ": " + why, usage);
  return false;
}

std::string left_json(const std::vector<content::LeftOut>& some, const char* second) {
  std::vector<std::string> out;
  out.reserve(some.size());
  for (const content::LeftOut& l : some)
    out.push_back(json_obj({{"file", json_str(l.from)}, {second, json_str(l.why)}}));
  return json_arr(out);
}

std::vector<std::pair<std::string, std::string>> check_json(const Looked& l) {
  std::vector<std::string> take;
  take.reserve(l.check.take.size());
  for (const content::PackEntry& e : l.check.take)
    take.push_back(json_obj({{"file", json_str(e.from)},
                             {"place", json_str(e.to)},
                             {"known", json_bool(e.known)},
                             {"width", json_num(e.width)},
                             {"height", json_num(e.height)}}));
  std::vector<std::string> maps, tracks;
  maps.reserve(l.check.maps.size());
  for (const auto& [map, n] : l.check.maps) maps.push_back(map);
  for (const auto& [track, on] : l.played)
    tracks.push_back(json_obj({{"track", json_str(track)}, {"maps", strings(on)}}));
  return {{"game", json_str(l.o.game->id)},
          {"for_maps_alone", strings(maps)},
          {"source", json_str(l.ask.source)},
          {"files", number(l.check.take.size())},
          {"known", number(l.check.known)},
          {"bytes", number(l.check.bytes)},
          {"take", json_arr(take)},
          {"left_out", left_json(l.check.left, "why")},
          {"will_look_wrong", left_json(l.check.minds, "why")},
          {"same_place", left_json(l.check.clashes, "place")},
          {"skies", strings(l.check.skies)},
          {"track_plays_on", json_arr(tracks)},
          {"charsets", strings(l.check.charsets)},
          {"settings_files", strings(l.check.configs)},
          {"read_first", strings(l.check.read_first)}};
}

std::string check_text(const Looked& l) {
  const content::PackCheck& c = l.check;
  std::string text;
  if (c.known > 0 || c.charsets.size() < c.take.size())
    text = std::to_string(c.take.size()) + " files would be used, " + std::to_string(c.known) +
           " of them for something " + std::string(l.o.game->what) + " has\n";
  size_t for_maps = 0;
  std::vector<std::string> maps;
  maps.reserve(l.check.maps.size());
  for (const auto& [map, n] : c.maps) {
    for_maps += n;
    maps.push_back(map + " (" + std::to_string(n) + ")");
  }
  if (!maps.empty())
    text += std::to_string(for_maps) +
            " are each for one map alone, and not seen on any other: " + joined(maps, 40) + "\n";
  const auto some = [&](const std::string& head, size_t n, const auto& line) {
    if (n == 0) return;
    text += head + "\n";
    for (size_t i = 0; i < n && i < 8; ++i) text += "  " + line(i) + "\n";
    if (n > 8) text += "  and " + std::to_string(n - 8) + " more\n";
  };
  std::vector<const content::PackEntry*> good, unknown;
  for (const content::PackEntry& e : c.take) {
    const std::string file = fs::path(stem_of(e.from)).filename().string();
    if (!e.known && std::ranges::find(c.charsets, file) != c.charsets.end()) continue;
    (e.known ? good : unknown).push_back(&e);
  }
  const auto entry = [](const content::PackEntry* e) {
    return e->from + " -> " + e->to +
           (e->width > 0 ? " (" + std::to_string(e->width) + " x " + std::to_string(e->height) + ")"
                         : "");
  };
  some("Where they go:", good.size(), [&](size_t i) { return entry(good[i]); });
  some("Names the game does not have (another map's or mod's, or a new model's in it):",
       unknown.size(), [&](size_t i) { return entry(unknown[i]); });
  some("Two for one place, the second left out (--from=<folder> chooses):", c.clashes.size(),
       [&](size_t i) { return c.clashes[i].from + " -> " + c.clashes[i].why; });
  some("Put in, but it will not look or sound right:", c.minds.size(),
       [&](size_t i) { return c.minds[i].from + ": " + c.minds[i].why; });
  for (const std::string& sky : c.skies)
    text += "A sky: r_skyname " + sky + " draws it over every map\n";
  for (const auto& [track, on] : l.played)
    text += track + " is heard on " + (on.empty() ? "no map of the game's" : joined(on, 40)) + "\n";
  some("Left out:", c.left.size(), [&](size_t i) { return c.left[i].from + ": " + c.left[i].why; });
  some("Look like sets of letters (--charset=<name> uses one):", c.charsets.size(),
       [&](size_t i) { return c.charsets[i]; });
  some("Settings files, never put in: read them and take what you want:", c.configs.size(),
       [&](size_t i) { return c.configs[i]; });
  some("From the maker, to read first:", c.read_first.size(),
       [&](size_t i) { return c.read_first[i]; });
  return text;
}

std::string add_line(const gc::Ctx& ctx, const Looked& l) {
  std::string line = "secli files add " + l.o.word + " " + in_quotes(l.ask.source);
  for (const char* f : {"from", "as", "name"})
    if (!ctx.flag(f).empty()) line += std::string(" --") + f + "=" + in_quotes(ctx.flag(f));
  if (l.ask.letters)
    line += l.ask.charset.empty() ? " --charset" : " --charset=" + in_quotes(l.ask.charset);
  return line;
}

// Whether the source is one picture on its own.
bool one_picture(const Looked& l) {
  const std::string key = content::own_key(l.ask.source);
  return std::ranges::any_of(kEndings, [&](std::string_view e) { return key.ends_with(e); });
}

// Nothing in it has a name of the game's: why, and the line that says what it is for.
std::string no_name(const gc::Ctx& ctx, const Looked& l, std::string* next) {
  const std::string game(l.o.game->what);
  if (one_picture(l)) {
    *next = add_line(ctx, l) + " --as=textures/<name of a wall>";
    return game +
           " has no picture of that name: say what it replaces (--as=<name>), or that it "
           "is the letters (--charset)";
  }
  const auto& sets = l.check.charsets;
  if (sets.empty()) {
    *next = "secli files check " + l.o.word + " " + in_quotes(l.ask.source);
    return "nothing in it is for a name " + game + " has";
  }
  *next =
      add_line(ctx, l) + " --charset=" + (sets.size() == 1 ? in_quotes(sets[0]) : "<one of them>");
  return "it holds " + std::to_string(sets.size()) + (sets.size() == 1 ? " set" : " sets") +
         " of letters: " + joined(sets) +
         (sets.size() == 1 ? "" : "; look at the pictures and choose one");
}

int cmd_check(gc::Ctx& ctx) {
  Looked l;
  int exit = 0;
  if (!look(ctx, "secli files check quake textures.zip", &l, &exit)) return exit;
  std::string next = add_line(ctx, l), sum = std::to_string(l.check.known) + " of " +
                                             std::to_string(l.check.take.size()) + " files fit";
  if (l.check.known == 0) sum = no_name(ctx, l, &next);
  return gc::answer(ctx, json_obj(check_json(l)), check_text(l), sum, next);
}

int cmd_add(gc::Ctx& ctx) {
  Looked l;
  int exit = 0;
  if (!look(ctx, "secli files add quake textures.zip", &l, &exit)) return exit;
  const std::string file = fs::path(l.ask.source).filename().string();
  const std::string given = l.ask.letters && !l.ask.charset.empty() ? l.ask.charset : file;
  const std::string name = content::pack_name(
      !ctx.flag("name").empty() ? ctx.flag("name")
                                : std::string_view(given).substr(0, given.find_first_of(".[(", 1)));
  auto fields = check_json(l);
  fields.emplace_back("name", json_str(name));
  fields.emplace_back("folder", json_str(l.o.keeps.string()));
  if (l.check.known == 0 && !ctx.has("anyway")) {
    std::string next;
    const std::string why = no_name(ctx, l, &next);
    return gc::refuse(ctx, 1, why + ". --anyway puts it in under its own name", next);
  }
  if (!ctx.has("yes")) {
    fields.emplace_back("done", json_bool(false));
    return gc::answer(
        ctx, json_obj(fields),
        check_text(l) + "Would be put in " + l.o.keeps.string() + " as " + name + "\n",
        "nothing was put in yet", add_line(ctx, l) + " --yes");
  }
  content::AddedPack put;
  std::string why;
  if (!content::install_pack(l.check, l.o.keeps, name, file, &put, &why))
    return gc::refuse(ctx, 1, file + " was not put in: " + why,
                      add_line(ctx, l) + " --name=<another name> --yes");
  // What of it is hidden by another file of the player's.
  std::vector<std::string> hidden, files;
  std::string error;
  Opened now;
  now.game = l.o.game;
  now.root = l.o.root;
  now.keeps = l.o.keeps;
  std::set<std::string> others;  // maps with a picture of their own before one of these
  if (open_files(ctx, now, &error)) {
    const MapsOwn on_maps = maps_own(now);
    for (const content::PackEntry& e : l.check.take) {
      if (!e.picture || e.to.ends_with(".link")) continue;
      if (const auto at = on_maps.find(stem_of(e.to)); at != on_maps.end())
        others.insert(at->second.begin(), at->second.end());
      const Which w = which(now, stem_of(e.to), "");
      const auto ours = std::ranges::find_if(w.player, &Holder::wins);
      if (ours == w.player.end() || ours->at != (now.keeps / put.files[0].path).string())
        hidden.push_back(e.to + (ours == w.player.end() ? "" : " behind " + ours->at));
    }
  }
  std::string text;
  for (const auto& f : put.files) {
    files.push_back((l.o.keeps / f.path).string());
    text += "  " + files.back() + "\n";
  }
  for (size_t i = 0; i < hidden.size() && i < 8; ++i)
    text += (i == 0 ? "Not drawn, another file of yours wins:\n  " : "  ") + hidden[i] + "\n";
  if (!others.empty())
    text +=
        "On these maps a picture for that map alone is drawn instead: " + joined(others, 40) + "\n";
  const auto any = [&](auto&& is) { return std::ranges::any_of(l.check.take, is); };
  if (any([](const content::PackEntry& e) { return e.picture; }))
    text += "Textures show at the next map; letters and the status bar when the game starts.\n";
  if (any([](const content::PackEntry& e) { return !e.picture; }))
    text += "Models, sounds, music and skies are read with the next map.\n";
  text += "To take it out: secli files remove " + l.o.word + " " + name + "\n";
  fields.emplace_back("done", json_bool(true));
  fields.emplace_back("files_written", strings(files));
  fields.emplace_back("hidden", strings(hidden));
  fields.emplace_back("hidden_on_maps", strings({others.begin(), others.end()}));
  return gc::answer(ctx, json_obj(fields), text, name + " was put in", "");
}

int cmd_remove(gc::Ctx& ctx) {
  Opened o;
  int exit = 0;
  if (!open_named(ctx, "secli files remove quake <name>", &o, &exit)) return exit;
  if (ctx.words.size() != 1)
    return gc::refuse(ctx, 2, "say which pack, by its name in the list", "secli files " + o.word);
  std::vector<std::string> kept;
  std::string why;
  if (!content::remove_pack(o.keeps, ctx.words[0], &kept, &why))
    return gc::refuse(ctx, 1, why, "secli files " + o.word);
  std::string text;
  for (const std::string& k : kept) text += "Changed since, so it stays: " + k + "\n";
  return gc::answer(ctx, json_obj({{"removed", json_str(ctx.words[0])}, {"kept", strings(kept)}}),
                    text, ctx.words[0] + " was taken out", "");
}

}  // namespace

std::vector<gc::Command> files_commands() {
  return {
      {"files", "<game>",
       "where a game's files come from, the source that wins first; the player's texture packs, "
       "packs turned off, and what files add put in",
       "files quake", "shooters_edge", cmd_files},
      {"files list", "<game> [kind] [part of a name]",
       "every kind of file a game loads (walls, skins, models, weapons in the hand, sounds, music, "
       "status bar, menus, skies, sprites, maps, films), what the player's own must be, and the "
       "names of one kind",
       "files list quake sounds rocket", "shooters_edge", cmd_list},
      {"files which", "<game> <name>",
       "which file a texture, a picture, the charset, a model or a sound comes from, what it "
       "hides, and where the player's own would go",
       "files which quake city4_2", "shooters_edge", cmd_which},
      {"files check", "<game> <pack|folder|picture>",
       "a downloaded pack looked through: where each file would go, which fit the game, what is "
       "left out and why; nothing is written",
       "files check quake textures.zip", "shooters_edge", cmd_check},
      {"files add", "<game> <pack|folder|picture>",
       "a pack or a file of textures, letters, skins, models, sounds, music, skies or maps put in "
       "a game; says what it would do "
       "until --yes, and never changes a file of the game's own",
       "files add quake textures.zip --yes", "shooters_edge", cmd_add},
      {"files remove", "<game> <name>", "a pack that files add put in, taken out again",
       "files remove quake textures", "shooters_edge", cmd_remove}};
}

std::vector<gc::CommandFlags> files_command_flags() {
  const std::vector<gc::Flag> pack = {
      {"charset", "<name>",
       "use this one picture of it as the letters (no name: the only one there)"},
      {"from", "<folder>", "only what lies in this folder of it"},
      {"as", "<place>", "one file: where in the game's files it goes (crosshairs/dot.png)"}};
  std::vector<gc::Flag> add = pack;
  add.push_back({"name", "<name>", "the name it is listed and removed by (default: the file's)"});
  add.push_back({"yes", "", "put it in (without it: only say what would be done)"});
  add.push_back({"anyway", "", "put it in though no name in it is one the game has"});
  return {{"files which", {{"map", "<name>", "on this map (textures/<map>/ wins there)"}}},
          {"files check", pack},
          {"files add", add}};
}

const char* files_notes() {
  return " `files <game>` lists where a game's files come from, `files list <game>` every kind of "
         "file it loads and their names, `files which <game> <name>` says "
         "which file a picture, a model or a sound comes from, and `files check`, `files add` and "
         "`files "
         "remove` look through a downloaded pack, put it in and take it out.";
}

}  // namespace shooters_edge::cli
