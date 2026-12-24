// LAB `se-lay-items`: THE SETS OF ITEMS LAID ON MAPS THAT HAVE NONE. Return to Castle
// Wolfenstein's match maps hold nothing to pick up, so classic remix lays a set on each. Every
// floor a player reaches is found and the set spread over it (classic/lay_items.hpp), which takes
// seconds a map, so the places are kept as rows (classic/rtcw_laid_items.hpp). This lab writes
// those rows: run it when the kinds of a set or the way items are laid change, and paste the notes
// into the table.
//
// `--game` is that game's folder (<basedir>/<folder>) and `--map` its maps, commas between. With
// neither, a room compiled here.
//
// ge:summary Lab: a set of items laid on a match map that has none, printed as the table's rows
// ge:keywords lab se-lay-items lay_items laid-items laid-items rtcw match-map rows
// ge:skill classic shooterbots labs
// ge:test tests/classic_lay_items_test.cpp
#include <cstdio>
#include <span>
#include <sstream>
#include <string>
#include <vector>

#include "brush/compile/compile.hpp"
#include "brush/compile/plan.hpp"
#include "brush/read.hpp"
#include "lab/lab.hpp"
#include "shooters_edge/classic/content/files.hpp"
#include "shooters_edge/classic/content/profile.hpp"
#include "shooters_edge/classic/lay_items.hpp"
#include "shooters_edge/classic/rtcw_laid_items.hpp"
#include "shooters_edge/classic/rtcw_map.hpp"

namespace {

namespace br = ge::brush;
namespace ct = ge::classic::content;
namespace gc = ge::classic;
namespace gl = ge::lab;

// Two rooms and the way between them.
constexpr const char* kSample = R"(
room west z=0..192 box 0,0 640,640
room way z=0..128 box 640,256 800,384
room east z=0..192 box 800,0 1440,640
spawn 64,64,24 class=info_player_deathmatch
light 320,320,150 300
light 1120,320,150 300
)";
constexpr const char* kMaps =
    "mp_assault,mp_base,mp_beach,mp_castle,mp_depot,mp_destruction,mp_sub,mp_village";

// The set laid on `map`, a row a thing.
void lay(gl::Lab& lab, const std::string& name, const br::Map& map) {
  std::vector<gc::LaidItem> set;
  std::string error;
  if (!gc::lay_items(map, gc::kRtcwLaidKinds, set, error)) {
    lab.fail("se-lay-items: " + name + ": " + error,
             "next: pass a map with starts and floors to lay a set on. Skill: classic.");
    return;
  }
  for (const gc::LaidItem& i : set) {
    char row[160];
    std::snprintf(row, sizeof row, "{\"%s\", \"%.*s\", %.0f, %.0f, %.0f},", name.c_str(),
                  int(i.class_name.size()), i.class_name.data(), double(i.floor.x),
                  double(i.floor.y), double(std::ceil(i.floor.z)));  // on the floor, never in it
    lab.note(row);
  }
  lab.metric("laid." + name, double(set.size()), "count");
}

void run(gl::Lab& lab) {
  std::string error;
  br::Map map;
  const std::string folder = lab.arg("game");
  if (folder.empty()) {
    br::mapc::Source src;
    br::mapc::CompileReport rep;
    std::vector<uint8_t> bytes;
    if (br::mapc::read_plan(kSample, &src, &error) &&
        br::mapc::compile_map(src, {}, &bytes, &rep, &error) && br::read_bsp(bytes, &map, &error))
      lay(lab, "sample", map);
    else
      lab.fail("se-lay-items: the sample: " + error, "next: fix the lab's sample. Skill: brush.");
    return;
  }
  const size_t cut = folder.find_last_of('/');
  const std::string base = cut == std::string::npos ? "." : folder.substr(0, cut);
  ct::SearchPath files;
  if (!ct::open_game_dir(base, cut == std::string::npos ? folder : folder.substr(cut + 1), files,
                         error, *ct::find_profile("rtcw"), true)) {
    lab.fail("se-lay-items: " + error, "next: pass --game=<basedir>/<game folder>.");
    return;
  }
  const auto file = [&](const std::string& path) {
    std::vector<uint8_t> store;
    const std::span<const uint8_t> found = ct::find_file(files, path, store);
    return std::vector<uint8_t>(found.begin(), found.end());
  };
  std::stringstream names(lab.arg("map"));
  for (std::string name; std::getline(names, name, ',');) {
    const std::vector<uint8_t> beside = file("maps/" + name + ".script");
    const std::string script(beside.begin(), beside.end());
    std::string text;
    // A name of its own, so the set in the table is not laid first.
    if (!br::read_bsp(file("maps/" + name + ".bsp"), &map, &error) ||
        !gc::rtcw_map_entities({"", map.entity_text, script}, map, "q3", text, error) ||
        !br::parse_entities(text, &map.entities, &error)) {
      std::string what = "se-lay-items: ";
      what.append(name).append(": ").append(error);
      lab.fail(what, "next: pass --map=<names under maps/>.");
      return;
    }
    // What a map with no set of its own gets at its starts is no part of the new one.
    std::erase_if(map.entities, [](const br::Entity& e) {
      const std::string cls = e.get("classname");
      return cls.starts_with("item_") || cls.starts_with("weapon_") || cls.starts_with("ammo_");
    });
    lay(lab, name, map);
  }
}

const gl::LabSpec kSpec{
    "se-lay-items",
    gl::LabKind::scenario,
    "game:shooters_edge",
    "games/shooters_edge/classic/lay_items.hpp, rtcw_laid_items.hpp",
    "classic",
    "Where does a set of items lie on a match map that has none, as rows for the table?",
    {
        {"game", "", "Return to Castle Wolfenstein's folder, <basedir>/main (empty: a sample)"},
        {"map", kMaps, "with --game: maps by name, commas between"},
    },
    "",
    run,
};
GE_LAB(kSpec);

}  // namespace
