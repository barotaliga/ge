// LAB `se-hotspots`: A MAP'S HOT SPOTS FROM RECORDED GAMES, as `secli hotspots build` makes them
// (docs/goals/M80.md): every demo in `--dir` (or `--file`; by default scripted matches written in
// code on the fixture halls) read into its map's hot spot file (client/demo_hotspots.hpp,
// kits/shooterbots/hotspots.hpp) and drawn over the live map's plate (livemap/hot_map.hpp).
//
// What it shows, a map: the counts (hits, kills, hurts, deaths, deaths in a liquid, rocket
// jumps, the seconds players spent); the hottest danger and attack spots as a table (place,
// weight, kills, the time spent there, the weight a minute, the attackers' speed, a camping
// spot); the pictures: everything, danger alone, attack alone, the circles by weight a minute
// spent, and the time spent. The file is written beside the report as `<map>.hot`.
// Deterministic: the digest holds the counts and the file's size.
//
// ge:summary Lab: recordings read into a map's hot spots, tabled and drawn over the map from above
// ge:keywords lab se-hotspots hotspots hot-spots danger attack camp liquid-deaths rocket-jump
// ge:keywords time-spent rate demos many-demos hot-file waypoints
// ge:skill bots labs
// ge:test tests/shooters_edge_demo_hotspots_test.cpp
// Its fixtures are Quake's (its rules, maps or recordings): a build without Quake has no such lab
// (SE_GAMES).
#if SE_BUILT_Q1
#include <algorithm>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <map>
#include <string>
#include <vector>

#include "brush/write.hpp"
#include "core/num_text.hpp"
#include "core/prng.hpp"
#include "lab/lab.hpp"
#include "lab/png.hpp"
#include "shooters_edge/client/demo.hpp"
#include "shooters_edge/client/demo_hotspots.hpp"
#include "shooters_edge/client/files.hpp"
#include "shooters_edge/livemap/hot_map.hpp"
#include "shooters_edge/q1/client/q1_demo_write.hpp"

namespace {

namespace gl = ge::lab;
namespace sh = ge::shooter;
namespace sb = ge::shooterbots;
namespace cl = shooters_edge::client;
namespace lv = shooters_edge::livemap;
using ge::core::num::to_fixed;

using In = std::vector<std::pair<std::string, std::string>>;

// The scripted match, each time moved a little, so the spots have a spread to merge.
std::vector<std::vector<uint8_t>> written_matches(int count) {
  std::vector<std::vector<uint8_t>> out;
  ge::core::Rng rng = ge::core::make_rng(77);
  for (int m = 0; m < count; m++) {
    cl::MatchScript s = cl::highlight_match();
    for (cl::MatchPlayer& p : s.players) {
      const float dx = static_cast<float>(ge::core::range(rng, -24, 24));
      const float dy = static_cast<float>(ge::core::range(rng, -24, 24));
      for (sh::Vec3f& o : p.origins) o = {o.x + dx, o.y + dy, o.z};
    }
    out.push_back(cl::write_multiview_match(s));
  }
  return out;
}

std::vector<uint8_t> read_whole(const std::string& path) {
  std::ifstream in(path, std::ios::binary);
  return {std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
}

gl::Picture picture(const ge::ui::Image& img) { return {img.width, img.height, img.rgba}; }

void run(gl::Lab& lab) {
  std::string error;
  const std::string dir = lab.arg("dir"), file = lab.arg("file"), folder = lab.arg("game");
  const std::string only = lab.arg("map");
  const float merge = std::max(16.0f, static_cast<float>(lab.arg_num("merge")));
  const int size = std::max(256, static_cast<int>(lab.arg_num("size")));

  std::vector<std::string> paths;
  if (!file.empty()) paths.push_back(file);
  if (!dir.empty()) {
    std::error_code ec;
    for (const auto& e : std::filesystem::directory_iterator(dir, ec))
      if (e.is_regular_file()) paths.push_back(e.path().string());
    std::sort(paths.begin() + (file.empty() ? 0 : 1), paths.end());
  }
  const bool written = paths.empty();
  std::vector<std::vector<uint8_t>> made;
  if (written) made = written_matches(static_cast<int>(lab.arg_num("written")));
  const size_t demos = written ? made.size() : paths.size();

  std::map<std::string, sb::HotSpots> maps;
  int read = 0, broken = 0;
  for (size_t i = 0; i < demos; i++) {
    const std::string name = written ? "match-" + std::to_string(i)
                                     : std::filesystem::path(paths[i]).filename().string();
    cl::Demo d;
    cl::HotRead got;
    if (!cl::open_demo(written ? made[i] : read_whole(paths[i]), d, error) ||
        !cl::demo_hotspots(d, name, got, error)) {
      if (broken++ < 5) lab.note(std::string("skipped ").append(name).append(": ").append(error));
      continue;
    }
    read++;
    for (const sb::HotSpots& h : got.maps)
      if (only.empty() || h.map == only) sb::merge_hotspots(maps[h.map], h);
  }
  lab.metric("recordings-read", read, "count");
  lab.metric("recordings-skipped", broken, "count");
  if (maps.empty()) {
    lab.fail("se-hotspots: no recording was read" + (only.empty() ? "" : " of the map " + only),
             "next: pass --dir=<a folder of demos> or --file=<a demo>; skill: bots");
    return;
  }

  // The maps' files: a game folder's, else the fixture halls with a made-up palette.
  cl::SearchPath files;
  std::vector<uint8_t> pal_store;
  std::span<const uint8_t> palette;
  if (!folder.empty()) {
    const size_t cut = folder.find_last_of('/');
    const std::string base = cut == std::string::npos ? "." : folder.substr(0, cut);
    const std::string game = cut == std::string::npos ? folder : folder.substr(cut + 1);
    if (!cl::open_game_dir(base, game, files, error)) {
      lab.fail("se-hotspots: " + error, "Pass --game=<basedir>/<game folder>. Skill: bots.");
      return;
    }
    palette = cl::game_palette(files, pal_store);
  } else {
    pal_store.resize(768);
    for (int i = 0; i < 256; ++i) {
      pal_store[static_cast<size_t>(i) * 3] = static_cast<uint8_t>(std::min(255, i + 30));
      pal_store[static_cast<size_t>(i) * 3 + 1] = static_cast<uint8_t>(i * 7 / 8 + 20);
      pal_store[static_cast<size_t>(i) * 3 + 2] = static_cast<uint8_t>(i * 3 / 4 + 14);
    }
    palette = pal_store;
  }

  for (auto& [name, h] : maps) {
    std::vector<uint8_t> bsp_store;
    std::span<const uint8_t> bsp;
    if (!folder.empty()) {
      bsp = cl::find_file(files, "maps/" + name + ".bsp", bsp_store);
    } else if (name == "halls") {
      if (ge::brush::write_bsp(ge::brush::sample_fixture(), ge::brush::Family::v29, &bsp_store,
                               &error))
        bsp = bsp_store;
    }
    lv::Plate plate;
    const bool drawn =
        !bsp.empty() && lv::build_plate(bsp, name, palette, size, &plate, &error, &files);
    if (drawn) lv::name_liquids(h, plate);

    int64_t hits = 0, kills = 0, hurts = 0, deaths = 0, liquid = 0, jumps = 0;
    for (const sb::HotEvent& e : h.events) {
      hits += e.kind == sb::HotKind::hit;
      kills += e.kind == sb::HotKind::kill;
      hurts += e.kind == sb::HotKind::hurt;
      deaths += e.kind == sb::HotKind::death;
      jumps += e.kind == sb::HotKind::jump;
      liquid += e.kind == sb::HotKind::death &&
                (e.what == "lava" || e.what == "slime" || e.what == "water");
    }
    double seconds = 0, spent = 0;
    for (const sb::HotSource& s : h.sources) seconds += s.seconds;
    for (const sb::HotStay& s : h.stays) spent += static_cast<double>(s.seconds);
    const std::string text = sb::write_hotspots(h);
    lab.metric(name + "-recordings", static_cast<double>(h.sources.size()), "count");
    lab.metric(name + "-hits", static_cast<double>(hits), "count");
    lab.metric(name + "-kills", static_cast<double>(kills), "count");
    lab.metric(name + "-hurts", static_cast<double>(hurts), "count");
    lab.metric(name + "-deaths", static_cast<double>(deaths), "count");
    lab.metric(name + "-liquid-deaths", static_cast<double>(liquid), "count");
    lab.metric(name + "-rocket-jumps", static_cast<double>(jumps), "count");
    lab.metric(name + "-player-seconds", std::round(spent), "s");
    lab.metric(name + "-file-bytes", static_cast<double>(text.size()), "bytes");
    lab.attach(name + ".hot", std::vector<uint8_t>(text.begin(), text.end()));

    gl::LabTable t;
    t.title = "THE HOTTEST SPOTS OF " + name;
    t.columns = {"layer",  "rank",  "x",       "y",          "z",     "weight",
                 "events", "kills", "s spent", "weight/min", "speed", "camp"};
    for (const sb::HotLayer layer : {sb::HotLayer::danger, sb::HotLayer::attack}) {
      std::vector<sb::HotSpot> spots = sb::cluster_points(sb::layer_points(h, layer), merge);
      const bool attack = layer == sb::HotLayer::attack;
      for (size_t i = 0; i < spots.size() && i < 8; i++) {
        const sb::HotSpot& s = spots[i];
        const float stay = sb::stay_seconds(h, s.at, std::max(merge, s.radius));
        t.rows.push_back({attack ? "attack" : "danger", std::to_string(i + 1), to_fixed(s.at.x, 0),
                          to_fixed(s.at.y, 0), to_fixed(s.at.z, 0), to_fixed(s.weight, 0),
                          std::to_string(s.count), std::to_string(s.kills), to_fixed(stay, 0),
                          to_fixed(stay > 0 ? s.weight * 60 / stay : 0, 0),
                          attack ? to_fixed(s.speed, 0) : "",
                          attack && sb::is_camp(s) ? "camp" : ""});
      }
    }
    lab.table(std::move(t));

    if (!drawn) {
      lab.note("no picture of " + name + ": " +
               (bsp.empty() ? "the game folder holds no maps/" + name + ".bsp" : error));
      continue;
    }
    const In in = {{"map", name},
                   {"recordings", std::to_string(h.sources.size())},
                   {"minutes", to_fixed(seconds / 60, 1)},
                   {"merge", to_fixed(merge, 0)}};
    lv::HotMapView all, danger, attack, rate, stay;
    danger.attack = danger.jumps = false;
    attack.danger = attack.liquid = attack.jumps = false;
    rate.rate = true;
    rate.jumps = rate.liquid = false;
    stay.attack = stay.danger = stay.liquid = false;
    stay.stay = true;
    struct View {
      const char* id;
      const char* title;
      const char* caption;
      const char* look_for;
      lv::HotMapView* view;
    };
    for (const View& v :
         {View{"all", "HOT SPOTS",
               "Where players took damage and died (red), where it came from (blue), camping "
               "spots (gold ring), deaths in a liquid (crosses) and rocket jumps to their "
               "landings (pink).",
               "a few large circles where the map's fights are, not a cloud of dots", &all},
          View{"danger", "DANGER", "Where players took damage and died; 1 is the hottest.",
               "the circles sit where players are hit, the numbers match the table", &danger},
          View{"attack", "ATTACK",
               "Where the damage and the kills came from; a gold ring is a camping spot.",
               "the circles sit where the attackers stood", &attack},
          View{"rate", "BY TIME SPENT",
               "The same circles sized by weight a minute players spent there.",
               "a busy corridor shrinks, a corner few survive grows", &rate},
          View{"stay", "TIME SPENT", "Each cube players stood in, brighter by its seconds.",
               "the squares follow the map's floors where players go", &stay}}) {
      v.view->merge = merge;
      lab.shot({name + "-" + v.id, std::string(v.title) + " OF " + name, v.caption, v.look_for, in},
               picture(lv::draw_hot_map(plate, h, *v.view)));
    }
  }
}

const gl::LabSpec kSpec{
    "se-hotspots",
    gl::LabKind::picture,
    "game:shooters_edge",
    "games/shooters_edge/client/demo_hotspots.hpp over recordings, "
    "kits/shooterbots/hotspots.hpp, "
    "games/shooters_edge/livemap/hot_map.hpp",
    "bots",
    "Where on a map do players deal and take damage, die and rocket jump, read off recorded "
    "games, and do the merged spots show the map's fights rather than where people walk?",
    {
        {"dir", "", "a folder of demos (any format, packed or not), every map in it"},
        {"file", "", "one demo's path (with --dir: read too)"},
        {"written", "4", "with neither: how many scripted matches to write in code"},
        {"game", "", "a game folder, <basedir>/<game>: its maps (empty: the fixture halls)"},
        {"map", "", "keep one map's recordings"},
        {"merge", "96", "events this near are one circle, units"},
        {"size", "1400", "the pictures' long side, px"},
    },
    "--written=2 --size=640",
    run,
};
GE_LAB(kSpec);

}  // namespace

#endif  // SE_BUILT_Q1
