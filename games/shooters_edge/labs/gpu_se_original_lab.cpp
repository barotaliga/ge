// LAB `se-original`: DOES OUR GAME, STAGED AS THE ORIGINAL GAME WAS, SHOW AND DO WHAT IT DOES?
// The `classic-compare` skill runs the original game first (its own agent tools: a map at a skill,
// the player stood at a place, the entities dumped as JSON at set game times, a picture taken),
// then this lab stages the same in Shooter's Edge's listen server on the same packs and program:
// the same map at the same skill, the player made a god no monster notices (as the original run
// does), the world run to the same game times after the map's start, every entity sampled there
// and the frame drawn from the same eye in the classic look.
//
// What comes back: ours beside the original's picture; a table of every entity the original
// dumped (`--filter`: a class name's start, `monster_` by default) matched to ours by class and
// nearest place at the first time, with each one's place at every time, how far it moved, its
// health and whether it stands on the ground, a row marked DIFFERS where the two part by more
// than `--tolerance` units, a ground or a health differs, or one side has it and the other not; a
// chart of each one's move in both games; the picture's score (the share of pixels within 4 and
// within 16 levels of the original's on every channel, the mean gap) and the gap pictured; and our
// dumps in the original's JSON shape
// (`ours.ents.<n>.json`), so a script can read both alike. Every number is the observed outcome of
// a run: nothing of the original is read but what its tools printed.
//
// `--rules=own` plays our own campaign rules on the pack's map in place of the pack's program: what
// a remixed campaign runs, held against the original the same way.
//
// Without `--original` the lab stages its own side alone (the smoke: the fixture halls with one
// grunt on our own campaign program, sampled twice; no game data).
//
// ge:summary Lab: our classic game staged as the original game was, entities and picture compared
// ge:keywords lab se-original classic-compare original vanilla reference black-box agent_ents
// ge:keywords monster-positions side-by-side compare-original entity-dump game-time
// ge:keywords pixel-match picture-score within4
// ge:skill classic-compare shooter labs
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <memory>
#include <optional>
#include <span>
#include <sstream>
#include <string>
#include <vector>

#include "bsp/write.hpp"
#include "console/console.hpp"
#include "core/json_read.hpp"
#include "core/json_write.hpp"
#include "core/math.hpp"
#include "core/num_text.hpp"
#include "gpu/device.hpp"
#include "gpu/target.hpp"
#include "lab/lab.hpp"
#include "lab/png.hpp"
#include "lab/raster.hpp"
#include "quakec/file.hpp"
#include "shooters_edge/app/look.hpp"
#include "shooters_edge/client/content/files.hpp"
#include "shooters_edge/client/effects/world_fx.hpp"
#include "shooters_edge/client/listen/listen.hpp"
#include "shooters_edge/client/module/game_adapter.hpp"
#include "shooters_edge/client/view/present.hpp"
#include "shooters_edge/client/view/view.hpp"
#include "shooters_edge/client/world/world_draw.hpp"
#include "shooters_edge/games/q1/client/qw_adapter.hpp"
#include "shooters_edge/games/q1/net/qw_game.hpp"
#include "shooters_edge/games/q2/client/q2_adapter.hpp"
#include "shooters_edge/games/q2/server/q2_server.hpp"
#include "shooters_edge/menu/quality.hpp"
#include "shooters_edge/profiles/game_profile.hpp"
#include "shooters_edge/server/baseline_mod.hpp"
#include "vfs/pak.hpp"

namespace {

namespace gl = ge::lab;
namespace cl = shooters_edge::client;
namespace sh = ge::shooter;
namespace sv = shooters_edge::server;
namespace pf = shooters_edge::profiles;
using ge::core::num::to_fixed;

constexpr double kTic = 0.013;                              // the listen server's frame, s
constexpr int kGod = 64, kNotarget = 128, kOnGround = 512;  // the classic program's flag bits

// One entity as either game's dump has it.
struct Ent {
  int num = -1;
  std::string classname, targetname, model;
  float origin[3] = {0, 0, 0};
  float angles[3] = {0, 0, 0};
  float health = 0;
  bool onground = false;
  bool dead = false;
};

struct Sample {
  double time = 0;  // the game's own clock
  std::vector<Ent> ents;
};

// The list of times, `0.1,3`.
std::vector<double> times_of(const std::string& text) {
  std::vector<double> out;
  std::stringstream in(text);
  for (std::string one; std::getline(in, one, ',');)
    if (!one.empty()) out.push_back(std::strtod(one.c_str(), nullptr));
  return out;
}

std::string read_text(const std::filesystem::path& p) {
  std::ifstream in(p, std::ios::binary);
  std::stringstream s;
  s << in.rdbuf();
  return s.str();
}

double num_at(const ge::core::FlatJson& j, const std::string& key, double fallback = 0) {
  const auto it = j.find(key);
  return it == j.end() ? fallback : it->second.number;
}
std::string text_at(const ge::core::FlatJson& j, const std::string& key) {
  const auto it = j.find(key);
  return it == j.end() ? std::string() : it->second.text;
}

// One of the original's dumps (agent_ents' JSON) read back.
bool read_dump(const std::filesystem::path& p, Sample& out, std::string& error) {
  const std::string text = read_text(p);
  if (text.empty()) {
    error = "no dump at " + p.string();
    return false;
  }
  ge::core::FlatJson j;
  if (!ge::core::read_flat(text, j, error, true)) {
    error = p.string() + ": " + error;
    return false;
  }
  out.time = num_at(j, "time");
  for (int i = 0;; ++i) {
    const std::string at = "entities." + std::to_string(i) + ".";
    if (!j.contains(at + "classname")) break;
    Ent e;
    e.num = static_cast<int>(num_at(j, at + "num", -1));
    e.classname = text_at(j, at + "classname");
    e.targetname = text_at(j, at + "targetname");
    e.model = text_at(j, at + "model");
    for (int k = 0; k < 3; ++k) {
      e.origin[k] = static_cast<float>(num_at(j, at + "origin." + std::to_string(k)));
      e.angles[k] = static_cast<float>(num_at(j, at + "angles." + std::to_string(k)));
    }
    e.health = static_cast<float>(num_at(j, at + "health"));
    const auto g = j.find(at + "onground");
    e.onground = g != j.end() && g->second.boolean;
    e.dead = num_at(j, at + "deadflag") > 0;
    out.ents.push_back(std::move(e));
  }
  return true;
}

// Our dump, in the original's JSON shape.
std::string dump_json(const std::string& map, int skill, const Sample& s) {
  std::vector<std::string> ents;
  for (const Ent& e : s.ents) {
    const auto v3 = [](const float* v) {
      return ge::core::json_arr({to_fixed(v[0], 3), to_fixed(v[1], 3), to_fixed(v[2], 3)});
    };
    ents.push_back(ge::core::json_obj({{"num", ge::core::json_num(e.num)},
                                       {"classname", ge::core::json_str(e.classname)},
                                       {"targetname", ge::core::json_str(e.targetname)},
                                       {"model", ge::core::json_str(e.model)},
                                       {"origin", v3(e.origin)},
                                       {"angles", v3(e.angles)},
                                       {"health", to_fixed(e.health, 1)},
                                       {"onground", ge::core::json_bool(e.onground)},
                                       {"deadflag", ge::core::json_num(e.dead ? 1 : 0)}}));
  }
  return ge::core::json_obj({{"map", ge::core::json_str(map)},
                             {"skill", ge::core::json_num(skill)},
                             {"time", to_fixed(s.time, 4)},
                             {"entities", ge::core::json_arr(ents)}}) +
         "\n";
}

// Our entities now: the classic rules' edicts, or Quake II's entities and monsters.
Sample sample_ours(const cl::Listen& l, const std::string& filter, double time) {
  Sample s;
  s.time = time;
  const auto keep = [&](std::string_view name) { return name.substr(0, filter.size()) == filter; };
  if (const sv::Q2Server* q2 = l.rules != nullptr ? sv::q2_of(*l.rules) : nullptr) {
    std::vector<const sv::Q2Monster*> of(q2->entities.size(), nullptr);
    for (const sv::Q2Monster& m : q2->monsters)
      if (m.entity >= 0 && static_cast<size_t>(m.entity) < of.size())
        of[static_cast<size_t>(m.entity)] = &m;
    for (size_t i = 0; i < q2->entities.size(); ++i) {
      const sv::Q2Entity& q = q2->entities[i];
      if (q.classname.empty() || !keep(q.classname)) continue;
      // A monster the skill left out stays in the list with no monster behind it: not in the map.
      if (q.classname.starts_with("monster_") && of[i] == nullptr) continue;
      // One our rules keep waiting unseen for a boss or a spawner to bring out: the original has
      // no entity for it until then.
      if (of[i] != nullptr && of[i]->spare && of[i]->waiting) continue;
      Ent e;
      e.num = static_cast<int>(i);
      e.classname = q.classname;
      e.targetname = q.targetname;
      e.model = q.model;
      for (int k = 0; k < 3; ++k) {
        e.origin[k] = (&q.origin.x)[k];
        e.angles[k] = (&q.angles.x)[k];
      }
      e.health = static_cast<float>(q.health);
      if (const sv::Q2Monster* m = of[i]) {
        e.onground = m->on_ground;
        e.dead = m->dead;
      }
      s.ents.push_back(std::move(e));
    }
    return s;
  }
  if (l.server == nullptr) return s;
  for (int i = 1; i < l.server->sv.num_edicts; ++i) {
    const sh::Edict& ed = l.server->sv.edicts[static_cast<size_t>(i)];
    if (ed.free) continue;
    const std::string_view name = cl::string_field_named(l, i, "classname");
    if (name.empty() || !keep(name)) continue;
    Ent e;
    e.num = i;
    e.classname = std::string(name);
    e.targetname = std::string(cl::string_field_named(l, i, "targetname"));
    e.model = std::string(cl::string_field_named(l, i, "model"));
    for (int k = 0; k < 3; ++k) {
      e.origin[k] = (&ed.origin.x)[k];
      e.angles[k] = (&ed.angles.x)[k];
    }
    e.health = ed.health;
    e.onground = (ed.flags & kOnGround) != 0;
    e.dead = cl::field_named(l, i, "deadflag") > 0;
    s.ents.push_back(std::move(e));
  }
  return s;
}

double gap(const Ent& a, const Ent& b) {
  double d = 0;
  for (int k = 0; k < 3; ++k) d += double(a.origin[k] - b.origin[k]) * (a.origin[k] - b.origin[k]);
  return std::sqrt(d);  // correctly rounded
}

const Ent* by_num(const Sample& s, int num) {
  for (const Ent& e : s.ents)
    if (e.num == num) return &e;
  return nullptr;
}

// The original's entities paired with ours: same class, nearest at the first time, each of ours
// taken once. -1 where ours has none.
std::vector<int> pair_up(const Sample& orig, const Sample& ours) {
  std::vector<int> pairs(orig.ents.size(), -1);
  std::vector<bool> taken(ours.ents.size(), false);
  for (size_t i = 0; i < orig.ents.size(); ++i) {
    double best = 1e30;
    for (size_t k = 0; k < ours.ents.size(); ++k) {
      if (taken[k] || ours.ents[k].classname != orig.ents[i].classname) continue;
      const double d = gap(orig.ents[i], ours.ents[k]);
      if (d < best) {
        best = d;
        pairs[i] = static_cast<int>(k);
      }
    }
    if (pairs[i] >= 0) taken[static_cast<size_t>(pairs[i])] = true;
  }
  return pairs;
}

std::string place(const Ent* e) {
  if (e == nullptr) return "-";
  return to_fixed(e->origin[0], 0) + " " + to_fixed(e->origin[1], 0) + " " +
         to_fixed(e->origin[2], 0);
}

// The fixture halls with one grunt standing in the second hall, in a pack (the smoke).
bool fixture_pack(std::vector<uint8_t>& out, std::string& error) {
  ge::bsp::Fixture f = ge::bsp::sample_fixture();
  const auto entity = [](std::initializer_list<std::pair<std::string, std::string>> pairs) {
    ge::bsp::Entity e;
    for (const auto& p : pairs) e.pairs.push_back(p);
    return e;
  };
  f.entities.push_back(
      entity({{"classname", "info_player_start"}, {"origin", "128 192 40"}, {"angle", "0"}}));
  f.entities.push_back(
      entity({{"classname", "monster_army"}, {"origin", "384 192 40"}, {"angle", "180"}}));
  std::vector<uint8_t> bsp;
  if (!ge::bsp::write_bsp(f, ge::bsp::Family::v29, &bsp, &error)) return false;
  return ge::vfs::write_pak({{"maps/halls.bsp", bsp}}, &out, &error);
}

// The moves chart: one row an entity, the original's move from the first time to the last as a
// bar beside ours, the rows that differ in red.
gl::Picture moves_chart(const std::vector<std::string>& names, const std::vector<double>& theirs,
                        const std::vector<double>& ours, const std::vector<bool>& differs) {
  const int row = 14, left = 230, width = 900;
  const int rows = static_cast<int>(names.size());
  gl::Picture p = gl::create_picture(width, 40 + row * std::max(rows, 1), {250, 250, 248, 255});
  double most = 16;
  for (size_t i = 0; i < names.size(); ++i) most = std::max({most, theirs[i], ours[i]});
  const double scale = (width - left - 60) / most;
  gl::draw_text(p, 8, 8, "UNITS MOVED FROM THE FIRST TIME TO THE LAST", {40, 40, 40, 255});
  gl::fill_rect(p, left, 22, 10, 6, {90, 90, 90, 255});
  gl::draw_text(p, left + 14, 20, "ORIGINAL", {40, 40, 40, 255});
  gl::fill_rect(p, left + 90, 22, 10, 6, {40, 110, 200, 255});
  gl::draw_text(p, left + 104, 20, "OURS", {40, 40, 40, 255});
  gl::draw_text(p, left + 160, 20, "(RED NAME: DIFFERS)", {190, 40, 40, 255});
  for (int i = 0; i < rows; ++i) {
    const double y = 36 + i * row;
    const auto u = static_cast<size_t>(i);
    gl::draw_text(p, 8, y + 2, names[u],
                  differs[u] ? gl::Rgba{190, 40, 40, 255} : gl::Rgba{40, 40, 40, 255});
    gl::fill_rect(p, left, y + 1, std::max(1.0, theirs[u] * scale), 5, {90, 90, 90, 255});
    gl::fill_rect(p, left, y + 7, std::max(1.0, ours[u] * scale), 5, {40, 110, 200, 255});
    gl::draw_text(p, left + std::max(theirs[u], ours[u]) * scale + 6, y + 2,
                  to_fixed(theirs[u], 0) + " / " + to_fixed(ours[u], 0), {90, 90, 90, 255});
  }
  return p;
}

void run(gl::Lab& lab) {
  const std::string folder = lab.arg("game");
  const std::string original = lab.arg("original");
  const std::string filter = lab.arg("filter");
  const std::vector<double> times = times_of(lab.arg("times"));
  const int skill = static_cast<int>(lab.arg_num("skill"));
  std::string error;
  if (times.empty()) {
    lab.fail("se-original: --times names no time", "Pass --times=0.1,3. Skill: classic-compare.");
    return;
  }
  // THE ORIGINAL'S RUN, as its tools wrote it (the skill's scripts/original.sh).
  std::vector<Sample> theirs;
  std::optional<ge::core::FlatJson> state;
  std::optional<gl::Picture> their_shot;
  if (!original.empty()) {
    const std::filesystem::path dir(original);
    for (size_t i = 0; i < times.size(); ++i) {
      Sample s;
      if (!read_dump(dir / ("ents." + std::to_string(i) + ".json"), s, error)) {
        lab.fail("se-original: " + error,
                 "Run the skill's scripts/original.sh with the same --times first. Skill: "
                 "classic-compare.");
        return;
      }
      theirs.push_back(std::move(s));
    }
    ge::core::FlatJson j;
    if (const std::string text = read_text(dir / "state.json");
        !text.empty() && ge::core::read_flat(text, j, error, true))
      state = std::move(j);
    their_shot = gl::read_png((dir / "shot.png").string());
  }

  // OUR SIDE: the same packs, the same program, the same map and skill.
  cl::SearchPath files;
  ge::quakec::Progs progs;
  const bool fixture = folder.empty();
  if (fixture) {
    std::vector<uint8_t> pak;
    if (!fixture_pack(pak, error) || !cl::add_archive(files, "pak0.pak", std::move(pak), error) ||
        !sv::own_mod("campaign", progs, error)) {
      lab.fail("se-original: " + error, "Read the reason above. Skill: shooter.");
      return;
    }
  } else {
    const size_t cut = folder.find_last_of('/');
    const std::string base = cut == std::string::npos ? "." : folder.substr(0, cut);
    const std::string game = cut == std::string::npos ? folder : folder.substr(cut + 1);
    // Quake II's folders (baseq2, or a mission pack's laid over it) when the base holds baseq2.
    const bool q2 = std::filesystem::is_directory(std::filesystem::path(base) / "baseq2");
    const bool opened =
        q2 ? cl::open_game_dir(base, game, files, error, pf::content_of(*pf::find_game("q2")))
           : cl::open_game_dir(base, game, files, error);
    if (!opened) {
      lab.fail("se-original: " + error,
               "Pass --game=<base>/id1, <base>/baseq2 or a mission pack's <base>/<folder>, the "
               "folder of the packs the original "
               "ran on. Skill: classic-compare.");
      return;
    }
    std::vector<uint8_t> store;
    const std::span<const uint8_t> bytes = cl::find_file(files, "progs.dat", store);
    if (lab.arg("rules") == "own") {
      if (!sv::own_mod("campaign", progs, error)) {
        lab.fail("se-original: " + error, "Read the reason above. Skill: shooter.");
        return;
      }
    } else if (bytes.empty()) {
      if (!cl::baseline_progs(progs, error)) {  // Quake II: its rules need no program
        lab.fail("se-original: " + error, "Read the reason above. Skill: shooter.");
        return;
      }
    } else if (!ge::quakec::load_progs(bytes.data(), bytes.size(), progs, error,
                                       ge::quakec::every_form())) {
      lab.fail("se-original: the pack's progs.dat: " + error,
               "Pass a game folder whose packs hold a progs.dat. Skill: quakec.");
      return;
    }
  }
  const std::string map_name = fixture ? "halls" : lab.arg("map");
  cl::ListenOptions lo = shooters_edge::net::listen_options();
  lo.files = &files;
  lo.console = {"deathmatch 0", "coop 0", "skill " + std::to_string(skill)};
  cl::Listen l;
  std::unique_ptr<cl::LoadedMap> map = cl::load_named_map(files, map_name, error);
  if (!map || !cl::listen_start(l, progs, std::move(map), lo, error)) {
    lab.fail("se-original: " + error,
             "Check --map names a map in the game's packs. Skill: shooter.");
    return;
  }
  sv::Q2Server* q2 = l.rules != nullptr ? sv::q2_of(*l.rules) : nullptr;
  // The game's clock and the player made a god no monster notices, as the original run is.
  const auto now = [&] { return q2 != nullptr ? q2->level_time : l.server->sv.time; };
  const auto guard = [&] {
    if (q2 != nullptr) {
      q2->players[0].god = true;
      q2->players[0].notarget = true;
    } else if (l.server != nullptr && l.server->sv.num_edicts > 1) {
      l.server->sv.edicts[1].flags |= kGod | kNotarget;
    }
  };
  // The pose the original's picture was taken from (its state's origin and angles), else
  // `--pos` and `--angles`.
  float pos[3] = {0, 0, 0}, ang[3] = {0, 0, 0};
  bool posed = false;
  if (state) {
    posed = state->contains("state.origin.0");
    for (int k = 0; k < 3; ++k) {
      pos[k] = static_cast<float>(num_at(*state, "state.origin." + std::to_string(k)));
      ang[k] = static_cast<float>(num_at(*state, "state.angles." + std::to_string(k)));
    }
  }
  if (!lab.arg("pos").empty())
    posed = std::sscanf(lab.arg("pos").c_str(), "%f %f %f", &pos[0], &pos[1], &pos[2]) == 3;
  if (!lab.arg("angles").empty())
    std::sscanf(lab.arg("angles").c_str(), "%f %f %f", &ang[0], &ang[1], &ang[2]);
  // `--enter`: the original's player came into the world that long after the map's start (its
  // client was still connecting while the level ran); until then ours is held far outside the
  // map, where he touches no door's trigger.
  const double enter = lab.arg_num("enter");
  constexpr float kAway = 30000;  // units above the pose: outside any map
  bool away = false;
  const auto stand = [&] {
    l.view.x = ang[0];  // the aim, held (a frame may ease the pitch back toward level)
    l.view.y = ang[1];
    if (!posed) return;
    if (q2 != nullptr) {
      for (int k = 0; k < 3; ++k) {
        const float at = pos[k] + (away && k == 2 ? kAway : 0.0f);
        q2->players[0].move.origin[k] = static_cast<int32_t>(ge::core::num::round(at * 8));
        q2->players[0].move.velocity[k] = 0;
      }
    } else if (l.server != nullptr && l.server->sv.num_edicts > 1) {
      // Where the original's client saw him: its wire carries a place in eighths of a unit, cut
      // toward 0, and its eye stands on that (the state's origin is its server's).
      for (float& p : pos) p = std::trunc(p * 8) / 8;
      l.server->sv.edicts[1].origin = {pos[0], pos[1], pos[2]};
      l.server->sv.edicts[1].velocity = {};
      l.server->sv.edicts[1].v_angle = {ang[0], ang[1], ang[2]};  // the eye's view, as drawn
      // And the program's own copies, which the view reads.
      const char* kAxes[3] = {"_x", "_y", "_z"};
      for (int k = 0; k < 3; ++k) {
        cl::set_field_named(l, 1, (std::string("origin") + kAxes[k]).c_str(), pos[k]);
        cl::set_field_named(l, 1, (std::string("velocity") + kAxes[k]).c_str(), 0);
        cl::set_field_named(l, 1, (std::string("v_angle") + kAxes[k]).c_str(), ang[k]);
      }
    }
  };
  l.view.x = ang[0];
  l.view.y = ang[1];

  // The world run to each time after the map's start, sampled there.
  const double start = now();
  std::vector<Sample> ours;
  cl::ViewState shown;
  double t = 0;
  sh::MoveCmd cmd;
  cmd.msec = 13;
  // The effects run with the world, every tic, so a blast or a flash the map set off on the way
  // is as old at the shot as it would be in the window (stepped only at the end, every event of
  // the run would be drawn new: base1's start blasts at 2 s lit the shot at 3 s whole).
  cl::FxState fx_state = cl::fx_state_for(nullptr);
  cl::FxFrame fx;
  for (double at : times) {
    while (now() - start + 1e-9 < at) {
      guard();
      away = now() - start < enter;
      stand();
      cmd.angles = {l.view.x, l.view.y, 0};
      cl::listen_frame(l, cmd);
      t += kTic;
      cl::frame_view(l, shown, 1, t, kTic);
      cl::step_fx(l, shown, fx_state, t, kTic, fx);
    }
    ours.push_back(sample_ours(l, filter, now() - start));
  }
  for (size_t i = 0; i < ours.size(); ++i)
    lab.attach(
        "ours.ents." + std::to_string(i) + ".json",
        [&] {
          const std::string text = dump_json(map_name, skill, ours[i]);
          return std::vector<uint8_t>(text.begin(), text.end());
        }(),
        fixture ? gl::Det::deterministic : gl::Det::measured);
  lab.metric("ours.entities", static_cast<double>(ours.front().ents.size()), "count");
  lab.metric("ours.time_start", start, "s", gl::Det::measured);

  // THE COMPARISON, entity by entity.
  if (!theirs.empty()) {
    const std::vector<int> pairs = pair_up(theirs.front(), ours.front());
    const double tolerance = lab.arg_num("tolerance");
    gl::LabTable table;
    table.title = "The original's entities beside ours (place x y z at each time)";
    table.columns = {"class", "orig #", "ours #"};
    for (size_t i = 0; i < times.size(); ++i) {
      table.columns.push_back("orig @" + to_fixed(times[i], 2));
      table.columns.push_back("ours @" + to_fixed(times[i], 2));
    }
    for (const char* c : {"moved orig", "moved ours", "health", "ground", "verdict"})
      table.columns.emplace_back(c);
    int matched = 0, differs = 0, walking = 0;
    double worst = 0;
    std::vector<std::string> names;
    std::vector<double> moved_theirs, moved_ours;
    std::vector<bool> marked;
    for (size_t i = 0; i < theirs.front().ents.size(); ++i) {
      const Ent& first = theirs.front().ents[i];
      const Ent* mine0 = pairs[i] >= 0 ? &ours.front().ents[size_t(pairs[i])] : nullptr;
      std::vector<std::string> cells = {first.classname, std::to_string(first.num),
                                        mine0 ? std::to_string(mine0->num) : "-"};
      bool off = mine0 == nullptr;
      bool apart = false;  // a place differs by more than the tolerance at some time
      const Ent* their_last = nullptr;
      const Ent* our_last = nullptr;
      for (size_t s = 0; s < times.size(); ++s) {
        const Ent* a = by_num(theirs[s], first.num);
        const Ent* b = mine0 ? by_num(ours[s], mine0->num) : nullptr;
        cells.push_back(place(a));
        cells.push_back(place(b));
        if ((a == nullptr) != (b == nullptr)) off = true;  // gone on one side only
        if (a && b) {
          const double d = gap(*a, *b);
          worst = std::max(worst, d);
          apart = apart || d > tolerance;
        }
        their_last = a ? a : their_last;
        our_last = b ? b : our_last;
      }
      const double mt = their_last ? gap(first, *their_last) : 0;
      const double mo = (mine0 && our_last) ? gap(*mine0, *our_last) : 0;
      cells.push_back(to_fixed(mt, 1));
      cells.push_back(to_fixed(mo, 1));
      cells.push_back(to_fixed(their_last ? their_last->health : 0, 0) + " / " +
                      (our_last ? to_fixed(our_last->health, 0) : "-"));
      const bool g_off = their_last && our_last && their_last->onground != our_last->onground;
      const bool h_off = their_last && our_last && their_last->health != our_last->health;
      cells.push_back(std::string(their_last && their_last->onground ? "yes" : "no") + " / " +
                      (our_last ? (our_last->onground ? "yes" : "no") : "-"));
      // A monster that walks in both games is not held to the unit: the games step at different
      // rates and its wander draws on each game's own random numbers. One that stands in one game
      // and moves in the other, or stands apart, differs.
      const bool walks = mt > tolerance && mo > tolerance;
      off = off || g_off || h_off || (apart && !walks);
      const bool walker = !off && walks;
      cells.emplace_back(off ? "DIFFERS" : walker ? "walks in both" : "same");
      walking += walker;
      matched += mine0 != nullptr;
      differs += off;
      table.rows.push_back(std::move(cells));
      names.push_back(first.classname + " #" + std::to_string(first.num));
      moved_theirs.push_back(mt);
      moved_ours.push_back(mo);
      marked.push_back(off);
    }
    // Ours that the original does not have.
    std::vector<bool> used(ours.front().ents.size(), false);
    for (int p : pairs)
      if (p >= 0) used[size_t(p)] = true;
    int extra = 0;
    for (size_t k = 0; k < ours.front().ents.size(); ++k) {
      if (used[k]) continue;
      ++extra;
      const Ent& e = ours.front().ents[k];
      std::vector<std::string> cells = {e.classname, "-", std::to_string(e.num)};
      for (size_t s = 0; s < times.size(); ++s) {
        cells.emplace_back("-");
        cells.push_back(place(by_num(ours[s], e.num)));
      }
      for (const char* c : {"-", "-", "-", "-", "ONLY OURS"}) cells.emplace_back(c);
      table.rows.push_back(std::move(cells));
    }
    lab.table(table, gl::Det::measured);
    lab.metric("original.entities", static_cast<double>(theirs.front().ents.size()), "count",
               gl::Det::measured);
    lab.metric("matched", matched, "count", gl::Det::measured);
    lab.metric("differ", differs, "count", gl::Det::measured);
    lab.metric("walking", walking, "count", gl::Det::measured);
    lab.metric("only_ours", extra, "count", gl::Det::measured);
    lab.metric("worst_gap", worst, "units", gl::Det::measured);
    lab.note("original's clock at its first sample: " + to_fixed(theirs.front().time, 3) +
             " s; ours started at " + to_fixed(start, 3) + " s");
    lab.shot({"moves",
              "WHAT MOVED, ORIGINAL AND OURS",
              "Each entity the original dumped (" + (filter.empty() ? "all" : filter) +
                  "), the units it moved from the first time to the last in the original (grey) "
                  "and in ours (blue). A red name differs in place, ground, health or presence.",
              "The bars of each row the same length; no red names unless the difference is "
              "the subject.",
              {{"map", map_name}, {"skill", std::to_string(skill)}, {"times", lab.arg("times")}}},
             moves_chart(names, moved_theirs, moved_ours, marked), gl::Det::measured);
  }

  // THE PICTURE: ours from the original's eye, beside the original's.
  auto device = ge::gpu::create_device({.label = "se-original", .validation = 1});
  if (!device) {
    lab.note("no GPU device: no picture of ours (install Mesa's Vulkan drivers)");
    // The same shot id as the drawn branch, so a row with no adapter keeps the digest.
    lab.shot({their_shot ? "side" : "ours", "NO GPU", "No adapter here.", "", {}},
             gl::create_picture(8, 8, {0, 0, 0, 255}), gl::Det::measured);
    return;
  }
  const uint32_t w = their_shot ? static_cast<uint32_t>(their_shot->width) : 640;
  const uint32_t h = their_shot ? static_cast<uint32_t>(their_shot->height) : 480;
  shooters_edge::look::Picture look;
  ge::console::Console con;
  shooters_edge::look::add_picture_cvars(con, look);
  shooters_edge::menu::add_quality(con);  // `--cvars="r_quality 10"`: a level of the preset
  con.execute("vid_classic 1");
  con.execute(lab.cvars());  // the runner's --cvars: our picture's r_ cvars
  const cl::GameAdapter& adapter = q2 != nullptr ? cl::q2_adapter() : cl::qw_adapter();
  cl::WorldDrawPtr world =
      cl::create_world_draw(*device, files, *l.map, w, h, wgpu::TextureFormat::RGBA8Unorm, look, {},
                            error, {l.server->models, {}, {}}, adapter);
  if (!world) {
    lab.fail("se-original: " + error, "Read the gpu: lines above. Skill: render.");
    return;
  }
  ge::gpu::Target out = ge::gpu::create_target(*device, "se-original.final", w, h);
  away = false;
  for (int i = 0; i < 4; ++i) {  // the eye settles where the player stands (no world time)
    stand();
    t += kTic;
    cl::frame_view(l, shown, 1, t, kTic);
    cl::step_fx(l, shown, fx_state, t, kTic, fx);  // the entities' models, the light styles
  }
  ge::render::FrameView view = cl::frame_view(l, shown, 0, t, 0);
  {
    const cl::PlayerState me = cl::player_state(l);
    lab.note("our player at " + to_fixed(me.origin.x, 1) + " " + to_fixed(me.origin.y, 1) + " " +
             to_fixed(me.origin.z, 1) + ", view " + to_fixed(l.view.x, 1) + " " +
             to_fixed(l.view.y, 1));
  }
  view.shift_y = 0;
  // The light styles and the textures' frames on the game's clock, as the original's client plays
  // them, so a flickering light shows the same letter and a liquid the same ripple in both.
  // Quake's client draws on the server's time; Quake II's draws a server frame (0.1 s) behind the
  // frame it has just been sent, which is where a picture taken at a level time finds it.
  view.time_s = q2 != nullptr ? now() - 0.1 + 0.01 : now();
  // Quake's 3D-card renderer scrolls its sky and ripples its water on the program's clock: the
  // original's tools report it with the frame they pictured (`state.realtime`).
  if (q2 == nullptr && state && num_at(*state, "state.realtime", -1) >= 0)
    cl::wave_clock(*world, num_at(*state, "state.realtime"));
  // `--frames`: what the modern look works out over many frames (a window's rooms, the light).
  for (int before = static_cast<int>(lab.arg_num("frames")) - 1; before > 0; --before) {
    ge::render::FrameView run_in = view;
    run_in.time_s = view.time_s - before / 30.0;
    cl::draw_world(*device, *world, run_in, fx, nullptr, 1.0 / 30, {}, out.view);
  }
  cl::draw_world(*device, *world, view, fx, nullptr, 1.0 / 30, {}, out.view);
  const ge::gpu::Image img = ge::gpu::read_now(*device, out);
  const gl::Picture mine{static_cast<int>(img.width), static_cast<int>(img.height), img.rgba};
  const std::vector<std::pair<std::string, std::string>> inputs = {
      {"map", map_name},
      {"skill", std::to_string(skill)},
      {"pos", to_fixed(pos[0], 0) + " " + to_fixed(pos[1], 0) + " " + to_fixed(pos[2], 0)},
      {"angles", to_fixed(ang[0], 1) + " " + to_fixed(ang[1], 1)},
      {"time", to_fixed(now() - start, 2) + " s"}};
  if (!their_shot) {
    lab.shot({"ours", "OURS FROM THE EYE", "Our frame from the pose, in the classic look.",
              "The map and its monsters drawn.", inputs},
             mine, gl::Det::measured);
    return;
  }
  gl::Picture side =
      gl::create_picture(static_cast<int>(w) * 2 + 8, static_cast<int>(h), {20, 20, 20, 255});
  gl::blit(side, *their_shot, 0, 0);
  gl::blit(side, mine, static_cast<int>(w) + 8, 0);
  gl::draw_text(side, 8, 8, "ORIGINAL", {255, 255, 0, 255}, 2);
  gl::draw_text(side, w + 16, 8, "OURS", {255, 255, 0, 255}, 2);
  lab.shot({"side", "THE ORIGINAL AND OURS FROM ONE EYE",
            "Left: the original game's own frame from its tools. Right: ours from the same eye at "
            "the same game time after the map's start, the classic look, no status bar.",
            "The same walls, light and monsters in the same places; a monster missing, sunk or "
            "moved on one side is the difference to explain.",
            inputs},
           side, gl::Det::measured);

  // THE SCORE: how much of ours is the original's picture. A pixel is within N when every channel
  // is within N levels of the original's; the mean is over every channel of every pixel. The
  // difference picture shows each pixel's largest channel gap four times over, black where the
  // two agree.
  if (their_shot->width != mine.width || their_shot->height != mine.height) {
    lab.note("the original's shot is " + std::to_string(their_shot->width) + "x" +
             std::to_string(their_shot->height) + ", ours " + std::to_string(mine.width) + "x" +
             std::to_string(mine.height) + ": no score");
    return;
  }
  gl::Picture gap = gl::create_picture(mine.width, mine.height, {0, 0, 0, 255});
  const size_t pixels = static_cast<size_t>(mine.width) * static_cast<size_t>(mine.height);
  size_t within4 = 0, within16 = 0;
  double total = 0;
  for (size_t i = 0; i < pixels; ++i) {
    int worst = 0;
    for (size_t c = 0; c < 3; ++c) {
      const int d = std::abs(static_cast<int>(their_shot->rgba[i * 4 + c]) -
                             static_cast<int>(mine.rgba[i * 4 + c]));
      worst = std::max(worst, d);
      total += d;
    }
    within4 += worst <= 4 ? 1 : 0;
    within16 += worst <= 16 ? 1 : 0;
    const auto level = static_cast<uint8_t>(std::min(255, worst * 4));
    for (size_t c = 0; c < 3; ++c) gap.rgba[i * 4 + c] = level;
  }
  const double n = static_cast<double>(pixels);
  lab.metric("picture.within4", 100.0 * static_cast<double>(within4) / n, "%", gl::Det::measured);
  lab.metric("picture.within16", 100.0 * static_cast<double>(within16) / n, "%", gl::Det::measured);
  lab.metric("picture.mean_diff", total / (n * 3), "levels", gl::Det::measured);
  lab.shot(
      {"diff", "HOW FAR OURS IS FROM THE ORIGINAL, PIXEL BY PIXEL",
       "Each pixel's largest channel gap between the two pictures above, four times over: "
       "black where they agree, white where a channel is 64 or more levels apart.",
       "Black over most of the frame; a bright wall or floor is light or texture that differs, "
       "a bright outline a place or an angle that differs.",
       inputs},
      gap, gl::Det::measured);
}

const gl::LabSpec kSpec{
    "se-original",
    gl::LabKind::scenario,
    "game:shooters_edge",
    "games/shooters_edge (listen server, world draw) against the original game's agent tools",
    "classic-compare",
    "Does our game, staged as the original game was (map, skill, eye, game times), show and do "
    "what the original does: the same entities in the same places, and the same picture?",
    {{"game", "",
      "the game folder the original ran on (<base>/id1, <base>/baseq2, or a mission pack's beside "
      "baseq2: <base>/xatrix, <base>/rogue); empty: the fixture halls "
      "on our campaign program (the smoke)"},
     {"map", "e1m1", "with --game: the map"},
     {"rules", "pack",
      "with --game, Quake: pack (the folder's own progs.dat) or own (our campaign rules, which a "
      "remixed campaign plays by)"},
     {"skill", "1", "the skill, 0 to 3"},
     {"times", "0.1,3", "game seconds after the map's start to sample at, ',' between"},
     {"filter", "monster_", "class names starting so are compared (empty: every entity)"},
     {"original", "",
      "the folder scripts/original.sh wrote: ents.<n>.json for each time, state.json, shot.png"},
     {"tolerance", "2", "units a place may differ before the row DIFFERS"},
     {"pos", "", "x y z of the player (else the original's state.json, else the start)"},
     {"angles", "", "pitch yaw roll of the view (else the original's state.json)"},
     {"frames", "1", "frames drawn up to the picture (the modern look's windows and light: 30)"},
     {"enter", "0",
      "Quake II: seconds after the map's start at which the original's player came into the "
      "world (the first dump with --filter=player that holds one); ours is kept out till then"}},
    "--times=0.1,1",
    run,
};
GE_LAB(kSpec);

}  // namespace
