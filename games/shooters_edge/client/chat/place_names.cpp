// The window's place names (place_names.hpp).
//
// ge:summary The window's place names: read at map start, added, removed and saved in the game
// ge:keywords place-names map_started add_place_commands addloc saveloc
// ge:skill shooter console
// ge:test tests/shooters_edge_place_names_test.cpp
#include "shooters_edge/client/chat/place_names.hpp"

#include <cmath>
#include <cstdio>
#include <fstream>
#include <system_error>
#include <utility>

namespace shooters_edge::client {

namespace {

namespace fs = std::filesystem;
namespace con = ge::console;
namespace sh = ge::shooter;

using CArgs = con::Args;

// A file's name as a player gives it: `.loc` added when it has no dot; "" when it would leave
// the locs folder.
std::string file_name(const std::string& name) {
  if (name.empty() || name.find("..") != std::string::npos ||
      name.find_first_of("/\\:") != std::string::npos)
    return {};
  return name.find('.') == std::string::npos ? name + ".loc" : name;
}

// The text of `locs/<file>`: the player's saved one under the game folder, else the game's own.
bool read_file(const PlaceNames& p, const SearchPath& files, const std::string& file,
               std::string& text) {
  if (!p.game_dir.empty()) {
    const std::filesystem::path at = on_disk_any_case(p.game_dir, "locs/" + file);
    std::ifstream f(at, std::ios::binary);
    if (!at.empty() && f) {
      text.assign(std::istreambuf_iterator<char>(f), std::istreambuf_iterator<char>());
      return true;
    }
  }
  std::vector<uint8_t> store;
  const std::span<const uint8_t> bytes = find_file(files, "locs/" + file, store);
  if (bytes.empty()) return false;
  text.assign(bytes.begin(), bytes.end());
  return true;
}

float range_of(const PlaceNames& p) {
  return p.range != nullptr ? static_cast<float>(p.range->number) : 0;
}

// What a point must pass to be the nearest: in sight when `loc_trace` is on and a map can say.
ge::classic::LocSight sight_of(const PlaceNames& p) {
  return p.trace != nullptr && p.trace->on() && p.clear_line ? p.clear_line
                                                             : ge::classic::LocSight{};
}

std::string lower(std::string s) {
  for (char& ch : s) ch = ch >= 'A' && ch <= 'Z' ? static_cast<char>(ch - 'A' + 'a') : ch;
  return s;
}

std::string at_text(sh::Vec3f v) {
  char s[64];
  std::snprintf(s, sizeof s, "(%4.0f, %4.0f, %4.0f)", static_cast<double>(v.x),
                static_cast<double>(v.y), static_cast<double>(v.z));
  return s;
}

// The points of the map's own file, else its map group's.
void read_points(PlaceNames& p, const GameAdapter& adapter, const SearchPath& files,
                 const std::string& map) {
  std::string text;
  // The map's own file, else its map group's (mapgroup:
  // shooters_edge/classic/content/map_groups.hpp).
  const std::string group =
      files.groups ? ge::classic::content::group_of(files.groups->maps, map, false) : "";
  for (const std::string& stem : {map, group}) {
    if (stem.empty()) continue;
    if (read_file(p, files, stem + ".loc", text) && ge::classic::parse_locs(text, p.locs) > 0) {
      p.locs.from = "locs/" + stem + ".loc";
      return;
    }
    p.locs = {};
    if (adapter.open_locations != nullptr) adapter.open_locations(adapter, files, stem, p.locs);
    if (!p.locs.points.empty()) return;
  }
}

}  // namespace

void map_started(PlaceNames& p, const GameAdapter& adapter, const SearchPath& files,
                 const std::string& map, const ge::bsp::Map* drawn) {
  if (map == p.map) return;  // the same map again: the points as they are, edits and all
  p.map = map;
  p.locs = {};
  if (map.empty() || (p.load != nullptr && !p.load->on())) return;
  read_points(p, adapter, files, map);
  if (drawn != nullptr) ge::classic::map_places(*drawn, p.locs);  // beside the file's
}

std::string place_line(const PlaceNames& p) {
  sh::Vec3f me;
  if (!p.where || !p.where(me)) return {};
  const sh::PlaceHere here = sh::place_here(p.locs, me, range_of(p), sight_of(p));
  if (here.name.empty()) return {};
  return (here.in ? "You are in " : "You are near ") + std::string(here.name);
}

bool place_markers(const PlaceNames& p, double t, std::vector<PlaceMarker>& out) {
  out.clear();
  sh::Vec3f me;
  if (p.draw == nullptr || !p.draw->on() || !p.where || !p.where(me)) return false;
  const float range = range_of(p);
  const ge::classic::Loc* near = ge::classic::nearest_loc(p.locs, me, range, sight_of(p));
  if (near == nullptr) return false;
  for (const ge::classic::Loc& c : p.locs.points) {
    const float dx = c.at.x - me.x, dy = c.at.y - me.y, dz = c.at.z - me.z;
    if (range > 0 &&
        static_cast<float>(static_cast<int>(std::sqrt(dx * dx + dy * dy + dz * dz))) > range)
      continue;
    PlaceMarker m{.at = c.at, .light = c.at, .nearest = &c == near};
    if (m.nearest) m.at.z += static_cast<float>(10 * std::sin(t * 10));
    out.push_back(m);
  }
  return true;
}

std::string place_at(const PlaceNames& p, sh::Vec3f at) {
  std::string name = ge::classic::loc_name_at(p.locs, at, range_of(p), sight_of(p));
  if (name.empty()) name = std::string(kSomeplace);
  return name;
}

std::string fill_place_codes(const PlaceNames& p, std::string_view text) {
  std::string out;
  out.reserve(text.size());
  std::string here;
  bool known = false;
  for (size_t i = 0; i < text.size(); ++i) {
    if (text[i] != '%' || i + 1 >= text.size() || text[i + 1] != 'l') {
      out += text[i];
      continue;
    }
    if (!known) {
      known = true;
      sh::Vec3f at;
      if (p.where && p.where(at)) here = place_at(p, at);
      if (here.empty()) here = std::string(kSomeplace);
    }
    out += here;
    ++i;
  }
  return out;
}

PlaceCvars add_place_cvars(con::Cvars& v, std::string_view range) {
  PlaceCvars out;
  out.load = &v.add({.name = "tp_loadlocs",
                     .fallback = "1",
                     .flags = con::kArchive,
                     .help = "Whether each map's place names are read when it starts.",
                     .kind = con::CvarKind::boolean,
                     .values = "0: not read; 1: read (the default)",
                     .related = "locations_loadfile"});
  out.range = &v.add({.name = "loc_dist",
                      .fallback = range,
                      .flags = con::kArchive,
                      .help = "How far a place name reaches from its point, in units.",
                      .kind = con::CvarKind::number,
                      .min = 0,
                      .values = "0: no limit; NUMBER: a point farther than this is no place"});
  out.trace = &v.add(
      {.name = "loc_trace",
       .fallback = "0",
       .flags = con::kArchive,
       .help =
           "Whether a named place behind a wall is passed over when the game says where you are.",
       .kind = con::CvarKind::boolean,
       .values = "0: the nearest place, walls or not (the default); 1: only places in sight"});
  out.draw =
      &v.add({.name = "loc_draw",
              .fallback = "0",
              .flags = con::kArchive,
              .help = "Whether a marker stands at every named place within reach, the nearest "
                      "bobbing in a white light.",
              .kind = con::CvarKind::boolean,
              .values = "0: none (the default); 1: drawn"});
  return out;
}

void add_place_commands(con::Console& con, PlaceNames& p, const GameAdapter& adapter,
                        const SearchPath& files, const WhereAmI& where) {
  p.where = where;
  const PlaceCvars cv = add_place_cvars(
      con.cvars(), adapter.game != nullptr ? adapter.game->place_range : std::string_view("500"));
  p.load = cv.load;
  p.range = cv.range;
  p.trace = cv.trace;
  p.draw = cv.draw;
  // The place macros, in every game (Quake II's client brought them): where the player is and
  // where the view looks, `unknown` when no place is within reach or no game is playing. Team
  // macros (console.hpp): a strict ruleset keeps scripts from acting on them.
  {
    con.add_macro(
        "loc_here",
        [&p, where] {
          sh::Vec3f at;
          if (!where || !where(at)) return std::string("unknown");
          const std::string name = ge::classic::loc_name_at(p.locs, at, range_of(p), sight_of(p));
          return name.empty() ? std::string("unknown") : name;
        },
        con::MacroKind::team,
        "The place you stand in, by the map's place names (unknown when none is near).");
    con.add_macro(
        "loc_there",
        [&p] {
          sh::Vec3f at;
          if (!p.looked_at || !p.looked_at(at)) return std::string("unknown");
          const std::string name = ge::classic::loc_name_at(p.locs, at, range_of(p), sight_of(p));
          return name.empty() ? std::string("unknown") : name;
        },
        con::MacroKind::team,
        "The place you look at, by the map's place names (unknown when none is near).");
  }
  // Each command under its name and its older short name, the same command either way.
  const auto both = [&con](const char* name, const char* old_name, const std::string& help,
                           const con::CommandFn& fn) {
    con.add_command(name, help, fn);
    con.add_command(old_name, help, fn);
  };
  const auto add = [&p, where](con::Console& c, const CArgs& a) {
    if (a.size() != 2) {
      c.print("Usage: addloc <name>");
      return;
    }
    sh::Vec3f at;
    if (!where || !where(at)) {
      c.print("You need to be in a game to add a place.");
      return;
    }
    ge::classic::add_loc(p.locs, at, a[1]);
    c.print("Added place \"" + a[1] + "\" at " + at_text(at));
  };
  both("locations_add", "addloc",
       "locations_add <name>: Names the place where you stand, for the team's place codes.", add);
  const auto remove = [&p, where](con::Console& c, const CArgs&) {
    sh::Vec3f at{0, 0, 0};
    if (where) where(at);
    ge::classic::Loc gone;
    if (!ge::classic::remove_nearest_loc(p.locs, at, &gone, range_of(p), sight_of(p))) {
      c.print("There are no places left to remove.");
      return;
    }
    c.print("Removed place \"" + (gone.raw.empty() ? gone.name : gone.raw) + "\" at " +
            at_text(gone.at));
  };
  both("locations_remove", "removeloc", "locations_remove: Forgets the named place nearest you.",
       remove);
  both("locations_clearall", "clearlocs",
       "locations_clearall: Forgets every named place on this map.",
       [&p](con::Console& c, const CArgs&) {
         const size_t n = p.locs.points.size();
         p.locs.points.clear();
         c.print("Cleared " + std::to_string(n) + " places.");
       });
  // The points no spot needs: each one whose going leaves every spot in the map named the same.
  const auto prune = [&p](con::Console& c, const CArgs&) {
    const std::vector<sh::Vec3f> spots = p.spots ? p.spots() : std::vector<sh::Vec3f>{};
    if (spots.empty()) {
      c.print("You need to be in a game to tidy the places.");
      return;
    }
    const size_t was = p.locs.points.size();
    const int gone = ge::shooter::prune_locs(p.locs, spots, range_of(p), sight_of(p));
    c.print("Took out " + std::to_string(gone) + " of " + std::to_string(was) +
            " places that named nowhere new; " + std::to_string(p.locs.points.size()) +
            " left. Save them with saveloc.");
  };
  both("locations_prune", "pruneloc",
       "locations_prune: Takes out every named place whose removal changes no spot's name.", prune);
  const auto save = [&p](con::Console& c, const CArgs& a) {
    if (a.size() != 2) {
      c.print("Usage: saveloc <name>");
      return;
    }
    const std::string file = file_name(a[1]);
    if (file.empty() || file.size() > 64) {
      c.print("That is not a name a place file can have.");
      return;
    }
    if (p.locs.points.empty()) {
      c.print("There are no places to save.");
      return;
    }
    std::error_code ec;
    const fs::path dir = (p.game_dir.empty() ? fs::path(".") : p.game_dir) / "locs";
    fs::create_directories(dir, ec);
    std::ofstream f(dir / file, std::ios::binary | std::ios::trunc);
    const std::string text = ge::classic::locs_text(p.locs);
    f.write(text.data(), static_cast<std::streamsize>(text.size()));
    if (!f) {
      c.print("Couldn't save locs/" + file + ".");
      return;
    }
    c.print("Saved " + std::to_string(p.locs.points.size()) + " places in locs/" + file + ".");
  };
  both("locations_savefile", "saveloc",
       "locations_savefile <name>: Saves this map's named places to a file.", save);
  both("locations_loadfile", "loadloc", "locations_loadfile <name>: Reads a file of named places.",
       [&p, &files](con::Console& c, const CArgs& a) {
         if (a.size() != 2) {
           c.print("Usage: loadloc <name>");
           return;
         }
         const std::string file = file_name(a[1]);
         std::string text;
         if (file.empty() || !read_file(p, files, file, text)) {
           c.print("Couldn't load locs/" + (file.empty() ? a[1] : file) + ".");
           return;
         }
         ge::classic::Locs read;
         const int n = ge::classic::parse_locs(text, read);
         read.from = "locs/" + file;
         p.locs = std::move(read);
         c.print(n == 0 ? "locs/" + file + " has no places."
                        : "Loaded locs/" + file + " (" + std::to_string(n) + " places).");
       });
  // mapgroup and skygroup (shooters_edge/classic/content/map_groups.hpp): the groups the path's
  // lookups use.
  for (const bool sky : {false, true})
    con.add_command(sky ? "skygroup" : "mapgroup",
                    sky ? "skygroup [<group> [+|-]<map> ...|clear]: Lists or changes the groups of "
                          "maps that draw one group's sky."
                        : "mapgroup [<group> [+|-]<map> ...|clear]: Lists or changes the groups of "
                          "maps that share files.",
                    [&files, sky](con::Console& c, const CArgs& a) {
                      if (!files.groups) return;
                      std::vector<std::string> words;
                      for (size_t i = 1; i < a.size(); ++i) words.push_back(a[i]);
                      auto& groups = sky ? files.groups->skies : files.groups->maps;
                      for (const std::string& line :
                           ge::classic::content::apply_group(groups, words, sky ? "sky" : "map"))
                        c.print(line);
                    });
  // `loc` alone says where you are; `loc add|del|set|list|save` edits the places as Quake II's
  // client spells it.
  const auto in_game = [where](con::Console& c, sh::Vec3f& at) {
    if (where && where(at)) return true;
    c.print("You need to be in a game.");
    return false;
  };
  con.add_command(
      "loc",
      "loc: Says the place you are in. add, del, set, list, save and prune edit the named places.",
      [&p, in_game, add, remove, save, prune](con::Console& c, const CArgs& a) {
        const std::string sub = a.size() > 1 ? lower(a[1]) : "";
        const auto shifted = [&a](const char* name, bool joined) {
          CArgs b = a;
          b.words = {name};
          std::string rest;
          for (size_t i = 2; i < a.size(); ++i) rest += (rest.empty() ? "" : " ") + a[i];
          if (joined && !rest.empty()) b.words.push_back(rest);
          if (!joined && a.size() > 2) b.words.push_back(a[2]);
          return b;
        };
        sh::Vec3f at;
        if (sub.empty()) {
          if (!in_game(c, at)) return;
          const std::string name = ge::classic::loc_name_at(p.locs, at, range_of(p), sight_of(p));
          c.print(name.empty() ? std::string(kSomeplace) : name);
        } else if (sub == "add") {
          add(c, shifted("addloc", true));
        } else if (sub == "del") {
          remove(c, shifted("removeloc", false));
        } else if (sub == "set") {
          if (a.size() < 3) {
            c.print("Usage: loc set <name>");
            return;
          }
          if (!in_game(c, at)) return;
          const ge::classic::Loc* near =
              ge::classic::nearest_loc(p.locs, at, range_of(p), sight_of(p));
          if (near == nullptr) {
            c.print("There is no place near you to rename.");
            return;
          }
          ge::classic::Loc& l = p.locs.points[static_cast<size_t>(near - p.locs.points.data())];
          l.raw = shifted("", true).words[1];
          l.name = ge::classic::expand_loc_name(l.raw);
          c.print("Renamed the place at " + at_text(l.at) + " to \"" + l.raw + "\"");
        } else if (sub == "list") {
          for (const ge::classic::Loc& l : p.locs.points)
            c.print((l.raw.empty() ? l.name : l.raw) + " at " + at_text(l.at));
          c.print(p.locs.points.empty() ? "There are no places on this map."
                                        : std::to_string(p.locs.points.size()) + " places.");
        } else if (sub == "prune") {
          prune(c, a);
        } else if (sub == "save") {
          CArgs b = shifted("saveloc", false);
          if (b.size() < 2) b.words.push_back(p.map);
          save(c, b);
        } else {
          c.print("Usage: loc, or loc add|del|set|list|save|prune");
        }
      });
  // What a player reads next after each of these (the Related line in their help).
  constexpr std::pair<const char*, const char*> kRelated[] = {
      {"locations_add", "locations_remove locations_savefile"},
      {"locations_clearall", "locations_loadfile locations_add"},
      {"locations_loadfile", "locations_savefile tp_loadlocs"},
      {"locations_prune", "locations_remove"},
      {"locations_remove", "locations_add"},
      {"skygroup", "mapgroup"},
      {"mapgroup", "skygroup maps"},
      {"locations_savefile", "locations_loadfile locations_add"},
  };
  for (const auto& [word, related] : kRelated) con.set_related(word, related);
}

}  // namespace shooters_edge::client
