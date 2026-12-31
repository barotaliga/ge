// secli hotspots (hotspots.hpp).
//
// ge:summary The hotspots commands: recordings gathered and read, files merged and written, the
// ge:summary pictures drawn, the answer's tables
// ge:keywords secli hotspots build draw maps gather merge pictures answer
// ge:skill agent-interface bots replay
// ge:test tests/shooters_edge_cli_hotspots_test.cpp
#include "shooters_edge/cli/hotspots.hpp"

#include <algorithm>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <map>
#include <string>

#include "core/json_write.hpp"
#include "core/num_text.hpp"
#include "shooterbots/hotspots.hpp"
#include "shooters_edge/cli/spec.hpp"
#include "shooters_edge/client/demos/demo.hpp"
#include "shooters_edge/client/demos/demo_hotspots.hpp"
#if SE_HOT_MAP
#include "lab/png.hpp"
#include "shooters_edge/livemap/hot_map.hpp"
#endif

namespace shooters_edge::cli {

namespace {

namespace fs = std::filesystem;
namespace gc = ge::gamecli;
namespace cl = shooters_edge::client;
namespace sb = ge::shooterbots;
using ge::core::json_arr;
using ge::core::json_num;
using ge::core::json_obj;
using ge::core::json_str;
using ge::core::num::to_fixed;

constexpr int kTopSpots = 5;

bool read_bytes(const fs::path& f, std::vector<uint8_t>& out) {
  std::ifstream in(f, std::ios::binary);
  if (!in) return false;
  out.assign(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
  return true;
}

bool write_text(const fs::path& f, const std::string& text) {
  std::ofstream o(f, std::ios::binary);
  o << text;
  return static_cast<bool>(o);
}

std::string lower(std::string s) {
  for (char& c : s)
    if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
  return s;
}

// The files `words` name: each file, and every file under each folder, in name order.
std::vector<fs::path> gather(const std::vector<std::string>& words, std::string& missing) {
  std::vector<fs::path> out;
  for (const std::string& w : words) {
    std::error_code ec;
    if (fs::is_directory(w, ec)) {
      std::vector<fs::path> found;
      for (auto it = fs::recursive_directory_iterator(w, ec);
           !ec && it != fs::recursive_directory_iterator(); it.increment(ec))
        if (it->is_regular_file(ec) && it->path().extension() != ".hot" &&
            it->path().extension() != ".png")
          found.push_back(it->path());
      std::sort(found.begin(), found.end());
      out.insert(out.end(), found.begin(), found.end());
    } else if (fs::is_regular_file(w, ec)) {
      out.emplace_back(w);
    } else if (missing.empty()) {
      missing = w;
    }
  }
  return out;
}

std::string place_json(ge::shooter::Vec3f p) {
  return json_arr(
      {json_num(std::lround(p.x)), json_num(std::lround(p.y)), json_num(std::lround(p.z))});
}

std::string place_text(ge::shooter::Vec3f p) {
  return std::to_string(std::lround(p.x)) + " " + std::to_string(std::lround(p.y)) + " " +
         std::to_string(std::lround(p.z));
}

struct Counts {
  int64_t hits = 0, kills = 0, hurts = 0, deaths = 0, liquid = 0, jumps = 0;
  double seconds = 0, stay_s = 0;
};

Counts count(const sb::HotSpots& h) {
  Counts c;
  for (const sb::HotEvent& e : h.events) {
    c.hits += e.kind == sb::HotKind::hit;
    c.kills += e.kind == sb::HotKind::kill;
    c.hurts += e.kind == sb::HotKind::hurt;
    c.deaths += e.kind == sb::HotKind::death;
    c.jumps += e.kind == sb::HotKind::jump;
    c.liquid += e.kind == sb::HotKind::death &&
                (e.what == "lava" || e.what == "slime" || e.what == "water");
  }
  for (const sb::HotSource& s : h.sources) c.seconds += s.seconds;
  for (const sb::HotStay& s : h.stays) c.stay_s += static_cast<double>(s.seconds);
  return c;
}

// A layer's hottest spots as the answer tables them (the picture's numbers): JSON rows and lines.
void top_spots(const sb::HotSpots& h, sb::HotLayer layer, const char* name, float merge,
               std::vector<std::string>& rows, std::string& text) {
  std::vector<sb::HotSpot> spots = sb::cluster_points(sb::layer_points(h, layer), merge);
  if (spots.size() > static_cast<size_t>(kTopSpots)) spots.resize(kTopSpots);
  for (size_t i = 0; i < spots.size(); i++) {
    sb::HotSpot& s = spots[i];
    s.seconds = sb::stay_seconds(h, s.at, std::max(merge, s.radius));
    const double rate = s.seconds > 0 ? static_cast<double>(s.weight) * 60 / s.seconds : 0;
    const bool camp = layer == sb::HotLayer::attack && sb::is_camp(s);
    rows.push_back(json_obj({{"layer", json_str(name)},
                             {"rank", json_num(static_cast<long long>(i) + 1)},
                             {"at", place_json(s.at)},
                             {"weight", json_num(std::lround(s.weight))},
                             {"events", json_num(s.count)},
                             {"kills", json_num(s.kills)},
                             {"speed", json_num(std::lround(s.speed))},
                             {"seconds_spent", json_num(std::lround(s.seconds))},
                             {"weight_a_minute", json_num(std::lround(rate))},
                             {"camp", ge::core::json_bool(camp)}}));
    text += std::string("    ") + name + " " + std::to_string(i + 1) + ": " + place_text(s.at) +
            "  weight " + std::to_string(std::lround(s.weight)) + ", " + std::to_string(s.kills) +
            (layer == sb::HotLayer::attack ? " kills" : " deaths") + ", " +
            std::to_string(std::lround(s.seconds)) + " s spent" +
            (layer == sb::HotLayer::attack
                 ? ", attackers at " + std::to_string(std::lround(s.speed)) + " u/s"
                 : std::string()) +
            (camp ? "  (camping spot)" : "") + "\n";
  }
}

// The map's pictures written beside `stem` (`<stem>.png`, `<stem>-danger.png` ...), the deaths in
// a liquid named in `h` first; the files written, none (with `why`) when the map is not at hand.
std::vector<std::string> pictures(const gc::Ctx& ctx, sb::HotSpots& h, const fs::path& stem,
                                  int size, float merge, std::string& why) {
  std::vector<std::string> out;
#if SE_HOT_MAP
  namespace lv = shooters_edge::livemap;
  const std::string id = h.game == "quake"    ? "q1"
                         : h.game == "quake2" ? "q2"
                         : h.game == "quake3" ? "q3"
                                              : "";
  if (id.empty()) {
    why = "the hot spots name no game this program plays (game " +
          (h.game.empty() ? std::string("unset") : h.game) + ")";
    return out;
  }
  cl::SearchPath files;
  if (!game_files(ctx, id, files, why)) return out;
  std::vector<uint8_t> pal_store, bsp_store;
  const ge::classic::content::Profile* profile = ge::classic::content::find_profile(id);
  const std::span<const uint8_t> palette = cl::game_palette(files, pal_store, *profile);
  const std::span<const uint8_t> bsp = cl::find_file(files, "maps/" + h.map + ".bsp", bsp_store);
  if (bsp.empty()) {
    why = "the install holds no maps/" + h.map + ".bsp";
    return out;
  }
  lv::Plate plate;
  if (!lv::build_plate(bsp, h.map, palette, size, &plate, &why, &files, profile)) return out;
  lv::name_liquids(h, plate);
  struct Shot {
    const char* suffix;
    lv::HotMapView view;
  };
  lv::HotMapView all, danger, attack, rate, stay;
  danger.attack = danger.jumps = false;
  attack.danger = attack.liquid = attack.jumps = false;
  rate.rate = true;
  rate.jumps = rate.liquid = false;
  stay.attack = stay.danger = stay.liquid = false;
  stay.stay = true;
  for (Shot s : {Shot{"", all}, Shot{"-danger", danger}, Shot{"-attack", attack},
                 Shot{"-rate", rate}, Shot{"-stay", stay}}) {
    s.view.merge = merge;
    const ge::ui::Image img = lv::draw_hot_map(plate, h, s.view);
    const std::string file = stem.string() + s.suffix + ".png";
    if (ge::lab::write_file(file, ge::lab::encode_png_rgb(img.width, img.height, img.rgba)))
      out.push_back(file);
  }
#else
  (void)ctx, (void)h, (void)stem, (void)size, (void)merge;
  why = "this build draws no pictures (it was built without the live map)";
#endif
  return out;
}

struct MapAnswer {
  std::string json, text;
};

MapAnswer answer_of(const sb::HotSpots& h, const std::string& file,
                    const std::vector<std::string>& shots, const std::string& no_shots,
                    float merge) {
  const Counts c = count(h);
  std::vector<std::string> spots, shot_rows;
  std::string spot_text;
  top_spots(h, sb::HotLayer::danger, "danger", merge, spots, spot_text);
  top_spots(h, sb::HotLayer::attack, "attack", merge, spots, spot_text);
  for (const std::string& s : shots) shot_rows.push_back(json_str(s));
  MapAnswer a;
  a.json = json_obj({{"map", json_str(h.map)},
                     {"game", json_str(h.game)},
                     {"file", json_str(file)},
                     {"recordings", json_num(static_cast<long long>(h.sources.size()))},
                     {"seconds", json_num(std::lround(c.seconds))},
                     {"player_seconds", json_num(std::lround(c.stay_s))},
                     {"hits", json_num(c.hits)},
                     {"hurts", json_num(c.hurts)},
                     {"kills", json_num(c.kills)},
                     {"deaths", json_num(c.deaths)},
                     {"liquid_deaths", json_num(c.liquid)},
                     {"jumps", json_num(c.jumps)},
                     {"spots", json_arr(spots)},
                     {"pictures", json_arr(shot_rows)},
                     {"no_pictures", json_str(no_shots)}});
  a.text = h.map + ": " + std::to_string(h.sources.size()) + " recordings, " +
           to_fixed(c.seconds / 60, 1) + " min; " + std::to_string(c.hits) + " hits, " +
           std::to_string(c.kills) + " kills, " + std::to_string(c.hurts) + " hurts, " +
           std::to_string(c.deaths) + " deaths (" + std::to_string(c.liquid) + " in a liquid), " +
           std::to_string(c.jumps) + " rocket jumps -> " + file + "\n" + spot_text;
  if (shots.empty())
    a.text += "    no pictures: " + no_shots + "\n";
  else
    a.text += "    pictures: " + shots.front() + " (and " + std::to_string(shots.size() - 1) +
              " more beside it)\n";
  return a;
}

float merge_flag(const gc::Ctx& ctx) {
  return std::clamp(static_cast<float>(std::atof(ctx.flag("merge", "96").c_str())), 16.0f, 1024.0f);
}

int size_flag(const gc::Ctx& ctx) {
  return std::clamp(std::atoi(ctx.flag("size", "1600").c_str()), 256, 4096);
}

int cmd_build(gc::Ctx& ctx) {
  if (ctx.words.empty())
    return gc::refuse(ctx, 2, "hotspots build takes recordings or folders of them",
                      "secli hotspots build demos/ --out=hotspots");
  std::string missing;
  const std::vector<fs::path> files = gather(ctx.words, missing);
  if (!missing.empty())
    return gc::refuse(ctx, 1, "there is no file or folder " + missing,
                      "secli demos (lists the game folder's recordings)");
  const std::string only = lower(ctx.flag("map"));
  const fs::path out_dir = ctx.flag("out", "hotspots");
  std::error_code ec;
  fs::create_directories(out_dir, ec);

  std::map<std::string, sb::HotSpots> maps;
  std::vector<std::string> skipped;
  std::string skipped_text;
  int read = 0, twice = 0;
  const auto skip = [&](const fs::path& f, const std::string& why) {
    skipped.push_back(json_obj({{"file", json_str(f.string())}, {"why", json_str(why)}}));
    skipped_text += "  skipped " + f.string() + ": " + why + "\n";
  };
  for (const fs::path& f : files) {
    std::vector<uint8_t> bytes;
    std::string error;
    cl::Demo demo;
    if (!read_bytes(f, bytes) || !cl::open_demo(std::move(bytes), demo, error)) {
      skip(f, error.empty() ? "cannot be read" : "not a recording: " + error);
      continue;
    }
    if (!only.empty() && lower(cl::demo_first_map(demo)) != only) continue;
    cl::HotRead got;
    if (!cl::demo_hotspots(demo, f.filename().string(), got, error)) {
      skip(f, error);
      continue;
    }
    read++;
    for (sb::HotSpots& h : got.maps) {
      const std::string key = lower(h.map);
      if (!only.empty() && key != only) continue;
      h.map = key;
      sb::HotSpots& into = maps[key];
      if (into.map.empty()) {
        // What the file already holds, so a folder read again adds only what is new.
        std::vector<uint8_t> old;
        sb::HotSpots had;
        const fs::path file = out_dir / (key + ".hot");
        if (read_bytes(file, old) &&
            !sb::read_hotspots({reinterpret_cast<const char*>(old.data()), old.size()}, had, error))
          return gc::refuse(ctx, 1, file.string() + " does not read: " + error,
                            "delete it or pass another --out");
        into = std::move(had);
        into.map = key;
      }
      if (!into.game.empty() && into.game != h.game) {
        skip(f, "its map " + key + " is " + h.game + "'s; the file is " + into.game + "'s");
        continue;
      }
      if (!sb::merge_hotspots(into, h)) twice++;
    }
  }
  if (maps.empty())
    return gc::refuse(ctx, 1,
                      "no recording was read" +
                          (only.empty() ? std::string() : " of the map " + only) + " (" +
                          std::to_string(files.size()) + " files looked at)\n" + skipped_text,
                      "secli hotspots maps <folder> says which map each recording is of");

  const float merge = merge_flag(ctx);
  std::vector<std::string> rows;
  std::string text;
  for (auto& [key, h] : maps) {
    const fs::path file = out_dir / (key + ".hot");
    std::string why;
    const std::vector<std::string> shots =
        ctx.has("no-pictures") ? std::vector<std::string>()
                               : pictures(ctx, h, out_dir / key, size_flag(ctx), merge, why);
    if (ctx.has("no-pictures")) why = "--no-pictures";
    if (!write_text(file, sb::write_hotspots(h)))
      return gc::refuse(ctx, 1, "cannot write " + file.string(), "pass a folder you may write");
    const MapAnswer a = answer_of(h, file.string(), shots, why, merge);
    rows.push_back(a.json);
    text += a.text;
  }
  text += skipped_text;
  if (twice > 0)
    text += "  " + std::to_string(twice) + " recordings were already in their map's file\n";
  return gc::answer(ctx,
                    json_obj({{"maps", json_arr(rows)},
                              {"read", json_num(read)},
                              {"already_there", json_num(twice)},
                              {"skipped", json_arr(skipped)}}),
                    text,
                    std::to_string(read) + " recordings read into " + std::to_string(maps.size()) +
                        " maps' hot spots",
                    "secli hotspots draw " + (out_dir / (maps.begin()->first + ".hot")).string());
}

int cmd_draw(gc::Ctx& ctx) {
  if (ctx.words.size() != 1)
    return gc::refuse(ctx, 2, "hotspots draw takes one hot spot file",
                      "secli hotspots draw hotspots/dm3.hot");
  const fs::path file = ctx.words[0];
  std::vector<uint8_t> bytes;
  sb::HotSpots h;
  std::string error;
  if (!read_bytes(file, bytes))
    return gc::refuse(ctx, 1, "cannot read " + file.string(), "secli hotspots build <recordings>");
  if (!sb::read_hotspots({reinterpret_cast<const char*>(bytes.data()), bytes.size()}, h, error))
    return gc::refuse(ctx, 1, error, "secli hotspots build <recordings>");
  fs::path stem = fs::path(file).replace_extension();
  if (ctx.has("out")) {
    std::error_code ec;
    fs::create_directories(ctx.flag("out"), ec);
    stem = fs::path(ctx.flag("out")) / stem.filename();
  }
  const float merge = merge_flag(ctx);
  std::string why;
  const std::vector<std::string> shots = pictures(ctx, h, stem, size_flag(ctx), merge, why);
  if (shots.empty())
    return gc::refuse(ctx, 1, "no picture of " + h.map + " was drawn: " + why,
                      "point --fs_basedir_q1 (or _q2, _q3) at the install that holds the map");
  const MapAnswer a = answer_of(h, file.string(), shots, why, merge);
  return gc::answer(ctx, a.json, a.text,
                    std::to_string(shots.size()) + " pictures of " + h.map + "'s hot spots");
}

int cmd_maps(gc::Ctx& ctx) {
  if (ctx.words.empty())
    return gc::refuse(ctx, 2, "hotspots maps takes recordings or folders of them",
                      "secli hotspots maps demos/");
  std::string missing;
  const std::vector<fs::path> files = gather(ctx.words, missing);
  if (!missing.empty())
    return gc::refuse(ctx, 1, "there is no file or folder " + missing, "secli demos");
  std::vector<std::string> rows;
  std::string text;
  std::map<std::string, int> per_map;
  for (const fs::path& f : files) {
    std::vector<uint8_t> bytes;
    std::string error;
    cl::Demo demo;
    if (!read_bytes(f, bytes) || !cl::open_demo(std::move(bytes), demo, error)) continue;
    const std::string map = lower(cl::demo_first_map(demo));
    per_map[map]++;
    rows.push_back(json_obj({{"file", json_str(f.string())},
                             {"map", json_str(map)},
                             {"game", json_str(cl::demo_family(demo.state.format))}}));
    text += (map.empty() ? std::string("?") : map) + "\t" + f.string() + "\n";
  }
  std::string summary = std::to_string(rows.size()) + " recordings:";
  for (const auto& [map, n] : per_map) summary += " " + map + " " + std::to_string(n) + ",";
  summary.pop_back();
  return gc::answer(ctx, json_obj({{"recordings", json_arr(rows)}}), text, summary,
                    "secli hotspots build <folder> --map=<name>");
}

}  // namespace

std::vector<gc::Command> hotspots_commands() {
  return {
      {"hotspots build", "<recording|folder>...",
       "recordings read into each map's hot spot file (<map>.hot: damage dealt and taken, kills, "
       "deaths, rocket jumps, time spent) and its pictures from above",
       "hotspots build demos/ --out=hotspots", "shooters_edge", cmd_build},
      {"hotspots draw", "<file.hot>", "a hot spot file's pictures drawn again over its map",
       "hotspots draw hotspots/dm3.hot", "shooters_edge", cmd_draw},
      {"hotspots maps", "<recording|folder>...",
       "the map each recording is of, read off its first frames", "hotspots maps demos/",
       "shooters_edge", cmd_maps},
  };
}

std::vector<gc::CommandFlags> hotspots_flags() {
  const gc::Flag merge = {"merge", "<units>",
                          "events this near are one circle and one spot (default 96)"};
  const gc::Flag size = {"size", "<px>", "the pictures' long side (default 1600)"};
  return {
      {"hotspots build",
       {{"out", "<dir>", "where the files and pictures go (default: hotspots)"},
        {"map", "<name>", "only this map's recordings"},
        {"no-pictures", "", "write the files alone"},
        merge,
        size}},
      {"hotspots draw",
       {{"out", "<dir>", "where the pictures go (default: beside the file)"}, merge, size}},
  };
}

}  // namespace shooters_edge::cli
