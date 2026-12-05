// LAB `se-q3-fight`: QUAKE III ARENA'S RULES ON THEIR RUNNER (q3/server/q3_server.hpp), measured.
//
// - **The weapons**: each one held on a still player for `--seconds` on a floor built here: the
//   rounds it spent, its hits, the damage it dealt and the rate, the first hit, and a chart of the
//   damage over time (the gauntlet from 48 units, the rest from 200).
// - **The rocket jump**: a rocket at the feet; the shooter's height and health through the second
//   after.
// - **A match**: `--players` scripted players in a free for all for `--match-seconds`, on the
//   recorded matches' hall or, with `--pack` and `--map`, on one of the game's own maps read from
//   the player's pack. A scripted player turns to the nearest foe he can see, closes in, strafes
//   and fires; seeing nobody he walks on and turns where he is stopped; dead, he presses to come
//   back. The table is the scoreboard; the pictures are the scores over time and the map from
//   above with every player's path and every death.
// - **A mod's own rules** (`--module`, a mod's pack or its vm/qagame.qvm): the same match played
//   again with the mod's compiled rules in place of ours (q3/server/q3_mod_host.hpp), its
//   scoreboard and pictures named `module-`, and how many players it left otherwise than ours did
//   (`module-match.players-unlike-ours`: 0 when the two rules play the match alike to the bit).
// - **The map's curved walls**: a small box swept through the middle of each curved surface from
//   both sides by the game's own trace rules: of those solid to a player by their material, how
//   many stop it and how many let it through.
//
// Every number is deterministic: the players are scripted from the match itself and their aim
// comes from the engine's own arithmetic.
//
// ge:summary Lab: Quake III Arena's rules on the runner: each weapon's damage, a jump, a match
// ge:keywords lab q3 se-q3-fight fight weapons damage-rate rocket-jump match scripted-players
// ge:keywords scoreboard plan-view paths deaths pk3 real-map free-for-all curved-walls patches
// ge:keywords mod-module qagame module-match
// ge:skill shooter labs
// ge:test tests/shooters_edge_q3_server_test.cpp
#include <algorithm>
#include <bit>
#include <cmath>
#include <cstdio>
#include <memory>
#include <span>
#include <string>
#include <vector>

#include "brush/read.hpp"
#include "brush/trace.hpp"
#include "brush/write.hpp"
#include "core/libm/libm.hpp"
#include "core/num_text.hpp"
#include "core/prng.hpp"
#include "lab/chart.hpp"
#include "lab/lab.hpp"
#include "lab/raster.hpp"
#include "shooter/collision_sets.hpp"
#include "shooters_edge/q3/defs/q3_arms.hpp"
#include "shooters_edge/q3/defs/q3_move.hpp"
#include "shooters_edge/q3/defs/q3_trajectory.hpp"
#include "shooters_edge/q3/server/q3_mod_host.hpp"
#include "shooters_edge/q3/server/q3_scenarios.hpp"
#include "shooters_edge/q3/server/q3_server.hpp"
#include "vfs/zip.hpp"

namespace {

namespace br = ge::brush;
namespace gc = ge::classic;
namespace gl = ge::lab;
namespace sh = ge::shooter;
namespace sv = shooters_edge::server;
namespace libm = ge::core::libm;

constexpr int32_t kLasting = 1000000;  // the target's health: never killed, so every blow counts
constexpr double kTick = 0.013;        // the host's step, s
constexpr float kDegrees = 57.29577951f;

std::string fixed(double v, int places) { return ge::core::num::to_fixed(v, places); }

// The command angle that gives `wanted` as the view: the rules add their delta angles to it.
float named(const gc::Q3PlayerState& ps, int axis, float wanted) {
  return wanted - gc::q3_short_to_angle(ps.delta_angles[axis]);
}

// THE WEAPONS' FLOOR: a slab 4096 long, two starts on it.
std::shared_ptr<const br::Map> floor_map(std::string& error) {
  br::BrushWorld w;
  w.models.resize(1);
  const float lo[3] = {-2048, -512, -32}, hi[3] = {2048, 512, 0};
  w.models[0].push_back(br::box_brush(lo, hi, gc::kQ3Solid));
  std::vector<uint8_t> bytes;
  auto map = std::make_shared<br::Map>();
  if (!br::write_brush_world(w, &bytes, &error) || !br::read_bsp(bytes, map.get(), &error))
    return nullptr;
  return map;
}

constexpr const char* kFloorEntities = R"({
"classname" "worldspawn"
}
{
"classname" "info_player_deathmatch"
"origin" "-400 0 32"
}
{
"classname" "info_player_deathmatch"
"origin" "400 0 32"
}
)";

// Two players on the floor: the first holds what is asked, the second stands.
struct Duel {
  sv::RulesRunner r;
  uint32_t sequence = 0;
  float gap = 200;
  sv::Q3Game& game() const { return sv::q3_of(r)->game; }
  gc::Q3PlayerState& ps(int i) const { return game().clients[i].ps; }
};

void put(Duel& d, int i, float x) {
  gc::Q3PlayerState& ps = d.ps(i);
  ps.origin[0] = x;
  ps.origin[1] = 0;
  ps.velocity[0] = ps.velocity[1] = 0;
}

void tick(Duel& d, uint8_t buttons, float pitch, uint8_t impulse = 0) {
  put(d, 1, d.gap * 0.5f);  // a blow's push is taken back: the distance holds
  sh::Packet packets[2];
  for (int c = 0; c < 2; ++c) {
    packets[c].client = c;
    packets[c].sequence = ++d.sequence;
    sh::MoveCmd cmd;
    cmd.msec = 13;
    cmd.angles = {named(d.ps(c), 0, c == 0 ? pitch : 0.0f),
                  named(d.ps(c), 1, c == 0 ? 0.0f : 180.0f), 0};
    if (c == 0) {
      cmd.buttons = buttons;
      cmd.impulse = impulse;
    }
    packets[c].cmds[0] = packets[c].cmds[1] = packets[c].cmds[2] = cmd;
  }
  d.r.frame(packets, 2);
}

std::unique_ptr<Duel> duel(const std::shared_ptr<const br::Map>& map, float gap,
                           std::string& error) {
  auto d = std::make_unique<Duel>();
  d->r = sv::q3_runner(sv::make_q3_server({}));
  d->gap = gap;
  sv::MapSpec spec;
  spec.name = "floor";
  spec.brushes = map;
  spec.entities = kFloorEntities;
  if (!d->r.start(spec, error)) return nullptr;
  d->r.connect(0, "Ana", false, false);
  d->r.connect(1, "Ben", false, false);
  for (int i = 0; i < 40; ++i) {
    put(*d, 0, -gap * 0.5f);
    tick(*d, 0, 0);
  }
  return d;
}

bool streams(int weapon) { return gc::q3_arm(weapon).refire_ms <= 200; }

void weapons(gl::Lab& lab, const std::shared_ptr<const br::Map>& map) {
  const double seconds = lab.arg_num("seconds");
  const int ticks = static_cast<int>(seconds / kTick);
  gl::LabTable table{
      "each weapon held on a still player",
      {"weapon", "from (units)", "rounds", "hits", "damage", "damage/s", "first hit (s)"},
      {}};
  gl::LineChart single, held;
  single.spikes = held.spikes = false;
  single.frame = {"DAMAGE DEALT, A SHOT A PERIOD", "Quake III Arena's rules on their runner",
                  "t (s)", "damage dealt"};
  held.frame = single.frame;
  held.frame.title = "DAMAGE DEALT, FIRING WHILE HELD";
  for (int w = gc::kQ3Gauntlet; w <= gc::kQ3Bfg; ++w) {
    std::string error;
    const float gap = w == gc::kQ3Gauntlet ? 48.0f : 200.0f;
    std::unique_ptr<Duel> d = duel(map, gap, error);
    if (d == nullptr) {
      lab.fail("the floor did not start: " + error, "next: read the reason above. Skill: shooter.");
      return;
    }
    gc::Q3PlayerState& ps = d->ps(0);
    ps.stats[gc::kQ3StatWeapons] |= 1 << w;
    if (w != gc::kQ3Gauntlet) ps.ammo[w] = 999;
    put(*d, 0, -gap * 0.5f);
    tick(*d, 0, 0, static_cast<uint8_t>(w));
    for (int i = 0; i < 80; ++i) tick(*d, 0, 0);  // lowered, changed, raised
    sv::Q3Ent& target = d->game().ents[1];
    gc::Q3PlayerState& his = d->ps(1);
    his.stats[gc::kQ3StatMaxHealth] = kLasting;  // nothing counts it down
    const int32_t had = ps.ammo[w], hits_before = ps.persistant[gc::kQ3PersHits];
    const std::string name(gc::q3_arm(w).name);
    gl::Trace trace{name, {}, {}};
    double dealt = 0, first = -1;
    for (int i = 0; i < ticks; ++i) {
      target.health = his.stats[gc::kQ3StatHealth] = kLasting;
      tick(*d, sh::kButtonAttack, 0);
      dealt += kLasting - target.health;
      if (first < 0 && dealt > 0) first = (i + 1) * kTick;
      if (i % 8 == 0) {
        trace.x.push_back((i + 1) * kTick);
        trace.y.push_back(dealt);
      }
    }
    const int32_t used = w == gc::kQ3Gauntlet ? 0 : had - ps.ammo[w];
    const int32_t hits = ps.persistant[gc::kQ3PersHits] - hits_before;
    const std::string key = "weapon." + std::to_string(w);
    lab.metric(key + ".rounds", used, "count");
    lab.metric(key + ".hits", hits, "count");
    lab.metric(key + ".damage", dealt, "points");
    lab.metric(key + ".first-hit", first, "s");
    table.rows.push_back({name, fixed(gap, 0), w == gc::kQ3Gauntlet ? "-" : std::to_string(used),
                          std::to_string(hits), fixed(dealt, 0), fixed(dealt / seconds, 1),
                          first < 0 ? "none" : fixed(first, 2)});
    if (dealt <= 0)
      lab.fail("the " + name + " dealt nothing in " + fixed(seconds, 0) + " s",
               "next: read its row of q3_fire in q3/server/q3_weapons.cpp. Skill: shooter.");
    (streams(w) ? held : single).traces.push_back(std::move(trace));
  }
  lab.table(table);
  lab.shot({"damage-single",
            single.frame.title,
            "The weapons that fire a shot a period, each held on a still player (the gauntlet "
            "from 48 units, the rest from 200): the damage dealt so far.",
            "a step at each weapon's period; the shotgun's pellets losing some to their spread; "
            "the grenade's and the rocket's steps a flight after the shot",
            {{"seconds", fixed(seconds, 0)}}},
           gl::to_picture(gl::line_chart(single).plot));
  lab.shot({"damage-held",
            held.frame.title,
            "The weapons that keep firing while attack is held, on a still player 200 units "
            "away: the damage dealt so far.",
            "straight lines, the machinegun's the flattest; the BFG's far above the rest in "
            "steps of a hundred",
            {{"seconds", fixed(seconds, 0)}}},
           gl::to_picture(gl::line_chart(held).plot));
}

void rocket_jump(gl::Lab& lab, const std::shared_ptr<const br::Map>& map) {
  std::string error;
  std::unique_ptr<Duel> d = duel(map, 1600, error);
  if (d == nullptr) return;
  gc::Q3PlayerState& ps = d->ps(0);
  ps.stats[gc::kQ3StatWeapons] |= 1 << gc::kQ3RocketLauncher;
  ps.ammo[gc::kQ3RocketLauncher] = 5;
  tick(*d, 0, 89, gc::kQ3RocketLauncher);
  for (int i = 0; i < 80; ++i) tick(*d, 0, 89);
  const float floor_z = ps.origin[2];
  gl::LineChart jump;
  jump.spikes = false;
  jump.frame = {"A ROCKET AT THE FEET: THE ROCKET JUMP",
                "the shooter's own blast hurts him half as much as another's", "t (s)", "units"};
  gl::Trace height{"height above the floor", {}, {}}, health{"health", {}, {}};
  float top = 0;
  for (int i = 0; i < 100; ++i) {
    tick(*d, i < 4 ? sh::kButtonAttack : 0, 89);
    top = std::max(top, ps.origin[2] - floor_z);
    height.x.push_back((i + 1) * kTick);
    height.y.push_back(ps.origin[2] - floor_z);
    health.x.push_back((i + 1) * kTick);
    health.y.push_back(ps.stats[gc::kQ3StatHealth]);
  }
  lab.metric("rocket-jump.height", top, "units");
  lab.metric("rocket-jump.health", ps.stats[gc::kQ3StatHealth], "points");
  if (top < 40)
    lab.fail("the rocket jump rose only " + fixed(top, 1) + " units",
             "next: read the blast's push in q3/server/q3_combat.cpp. Skill: shooter.");
  jump.traces = {height, health};
  lab.shot({"rocket-jump",
            jump.frame.title,
            "A rocket fired straight down: the shooter's height above the floor and his health "
            "through the next 1.3 s.",
            "up well over a step's height, and the health down by about half a rocket's blast",
            {{"top", fixed(top, 0)}}},
           gl::to_picture(gl::line_chart(jump).plot));
}

// THE MATCH.

bool read_whole(const std::string& path, std::vector<uint8_t>& out) {
  std::FILE* f = std::fopen(path.c_str(), "rb");
  if (f == nullptr) return false;
  uint8_t chunk[65536];
  for (size_t n; (n = std::fread(chunk, 1, sizeof chunk, f)) > 0;)
    out.insert(out.end(), chunk, chunk + n);
  std::fclose(f);
  return true;
}

// A mod's own compiled rules for a second match (`--module`): a .qvm file, or the vm/qagame.qvm
// a pack holds. Empty when none is asked; false when the one asked does not read.
bool module_of(gl::Lab& lab, std::vector<uint8_t>& out) {
  const std::string path = lab.arg("module");
  if (path.empty()) return true;
  std::vector<uint8_t> file;
  std::string error;
  ge::vfs::Zip zip;
  if (!read_whole(path, file)) {
    lab.fail("the module " + path + " does not read",
             "next: pass --module=<a mod's pack or its vm/qagame.qvm>");
    return false;
  }
  if (path.ends_with(".qvm")) {
    out = std::move(file);
    return true;
  }
  if (ge::vfs::read_zip(file, &zip, &error))
    for (const ge::vfs::ZipEntry& entry : zip.entries)
      if (entry.name == "vm/qagame.qvm") return ge::vfs::zip_unpack(file, entry, &out, &error);
  lab.fail("the pack " + path + " holds no vm/qagame.qvm" +
               (error.empty() ? std::string() : ": " + error),
           "next: pass --module=<a mod's pack or its vm/qagame.qvm>");
  return false;
}

// The map the match is played on: one of the game's own from the player's pack, or the hall.
bool match_map(gl::Lab& lab, sv::MapSpec& spec) {
  std::string error;
  const std::string pack_path = lab.arg("pack"), name = lab.arg("map");
  if (pack_path.empty()) {
    const std::shared_ptr<sv::Q3ScenarioHall> hall = sv::q3_scenario_hall(&error);
    if (hall == nullptr) {
      lab.fail("the hall did not build: " + error, "next: read the reason above. Skill: brush.");
      return false;
    }
    spec.name = "hall";
    spec.entities = std::string(sv::q3_scenario_entities());
    spec.brushes = std::shared_ptr<const br::Map>(hall, &hall->map);
    return true;
  }
  std::vector<uint8_t> pack, bytes;
  ge::vfs::Zip zip;
  if (!read_whole(pack_path, pack) || !ge::vfs::read_zip(pack, &zip, &error)) {
    lab.fail(
        "the pack " + pack_path + " does not read" + (error.empty() ? std::string() : ": " + error),
        "next: pass --pack=<the game's pak0.pk3>");
    return false;
  }
  const std::string entry_name = "maps/" + name + ".bsp";
  for (const ge::vfs::ZipEntry& entry : zip.entries) {
    if (entry.name != entry_name) continue;
    auto map = std::make_shared<br::Map>();
    if (!ge::vfs::zip_unpack(pack, entry, &bytes, &error) ||
        !br::read_bsp(bytes, map.get(), &error)) {
      std::string what = entry_name;
      what += " does not read: ";
      what += error;
      lab.fail(what, "next: check the pack against its checksum. Skill: brush.");
      return false;
    }
    spec.name = name;
    spec.brushes = map;
    return true;
  }
  lab.fail("the pack holds no " + entry_name,
           "next: pass --map=<a map of that pack, such as q3dm17>");
  return false;
}

// THE WORLD'S CURVED WALLS, probed as a move meets them: a small box swept 40 units through the
// middle of each curved surface along its normal, from either side, by the rules the match is
// played on. A surface whose material is solid to a player must stop the box (stopped); one that
// lets it through both ways is a fault (passed). A stop more than 16 units off the drawn curve is
// also counted (far): a brush set in front of the curve, or a wide bend, whose solid follows it
// loosely. A curve nothing stops at, with no room on either side of it, lies outside the map
// (outside). The rest are open by their material and are only counted.
void curves(gl::Lab& lab, const br::Map& map) {
  br::BrushTracer tracer(map, sh::q3_collision().trace_rules);
  constexpr float kReach = 40, kNear = 16, kHalf = 2;
  const float lo[3] = {-kHalf, -kHalf, -kHalf}, hi[3] = {kHalf, kHalf, kHalf};
  const br::Model& world = map.models[0];
  int count = 0, stopped = 0, far = 0, passed = 0, open = 0, outside = 0;
  for (const br::PatchGrid& grid : map.patch_grids) {
    if (grid.surface - world.first_surface >= world.surface_count) continue;  // a mover's
    if (grid.cols < 2 || grid.rows < 2) continue;
    ++count;
    if (!(map.textures[map.surfaces[grid.surface].texture].contents & gc::kQ3MaskPlayerSolid)) {
      ++open;
      continue;
    }
    // The middle of the grid's middle cell: inside the surface, never on its edge.
    const uint32_t col = (grid.cols - 1u) / 2, row = (grid.rows - 1u) / 2;
    float at[3] = {}, out[3] = {};
    for (const uint32_t corner : {0u, 1u, uint32_t{grid.cols}, grid.cols + 1u}) {
      const br::Vertex& v = map.vertices[grid.mesh_vertex + row * grid.cols + col + corner];
      for (int k = 0; k < 3; ++k) {
        at[k] += v.pos[k] * 0.25f;
        out[k] += v.nrm[k];
      }
    }
    const float length = std::sqrt(out[0] * out[0] + out[1] * out[1] + out[2] * out[2]);
    if (!(length > 0)) {
      --count;
      continue;
    }
    for (float& o : out) o /= length;
    float nearest = -1;    // how far from the surface the nearer of the two sweeps stopped
    bool reached = false;  // a sweep starts where a player can be
    for (const float side : {1.0f, -1.0f}) {
      float from[3], to[3];
      for (int k = 0; k < 3; ++k) {
        from[k] = at[k] + out[k] * kReach * side;
        to[k] = at[k] - out[k] * kReach * side;
      }
      reached = reached || map.leaves[br::leaf_at(map, from)].cluster >= 0;
      const br::Trace t = tracer.trace(from, to, lo, hi, gc::kQ3MaskPlayerSolid);
      if (t.fraction >= 1) continue;
      const float left = kReach * (1 - 2 * t.fraction);  // short of the surface
      const float gap = left < 0 ? -left : left;
      if (nearest < 0 || gap < nearest) nearest = gap;
    }
    if (nearest < 0) {
      ++(reached ? passed : outside);
      continue;
    }
    ++stopped;
    if (nearest > kNear) ++far;
  }
  lab.metric("curves.count", count, "count");
  lab.metric("curves.open", open, "count");
  lab.metric("curves.stopped", stopped, "count");
  lab.metric("curves.far", far, "count");
  lab.metric("curves.passed", passed, "count");
  lab.metric("curves.outside", outside, "count");
  if (passed > 0)
    lab.fail(std::to_string(passed) + " of the map's curved walls let a move through",
             "next: sweep them with `ge map trace` and read genres/brush/trace.hpp. Skill: brush.");
}

// What a scripted player keeps between steps.
struct Seat {
  float heading = 0;  // where he walks while he sees nobody, degrees
  int stopped = 0;    // steps he has stood still while walking
  int hop = 0;        // steps he still jumps for
  int rest = 0;       // steps he still holds his fire for: a new life starts with no button down
  bool alive = false;
  std::vector<float> path;    // x, y pairs, one every eighth step, NaN where he was dead
  std::vector<float> deaths;  // x, y pairs
};

struct Match {
  sv::RulesRunner r;
  sv::MapSpec spec;
  int players = 0;
  std::vector<Seat> seats;
  ge::core::Rng rng = ge::core::make_rng(46);
  uint32_t sequence = 0;
  int step = 0;
};

sh::MoveCmd hands(Match& m, int i) {
  const sv::Q3Game& g = sv::q3_of(m.r)->game;
  const gc::Q3PlayerState& ps = g.clients[i].ps;
  Seat& seat = m.seats[static_cast<size_t>(i)];
  sh::MoveCmd cmd;
  cmd.msec = 13;
  float pitch = 0, yaw = seat.heading;
  if (ps.stats[gc::kQ3StatHealth] <= 0) {  // a new press brings him back
    cmd.buttons = (m.step & 8) ? sh::kButtonAttack : 0;
    seat.rest = 8;
  } else {
    sh::Vec3f eye = gc::q3_vec(ps.origin);
    eye.z += static_cast<float>(ps.view_height);
    int foe = -1;
    float nearest = 1e30f;
    sh::Vec3f to;
    for (int j = 0; j < m.players; ++j) {
      const sv::Q3Client& other = g.clients[j];
      if (j == i || other.pers.connected != sv::Q3Connected::yes ||
          other.ps.stats[gc::kQ3StatHealth] <= 0)
        continue;
      const sh::Vec3f at = gc::q3_vec(other.ps.origin), d = at - eye;
      const float far = d.x * d.x + d.y * d.y + d.z * d.z;
      if (far >= nearest) continue;
      if (sv::q3_trace(g.space, g.ents, eye, {}, {}, at, i, gc::kQ3MaskSolid).fraction < 1)
        continue;
      foe = j;
      nearest = far;
      to = d;
    }
    if (foe >= 0) {
      const double flat = std::sqrt(double(to.x) * to.x + double(to.y) * to.y);
      yaw = static_cast<float>(libm::atan2(to.y, to.x)) * kDegrees;
      pitch = static_cast<float>(-libm::atan2(to.z, flat)) * kDegrees;
      if (seat.rest > 0)
        --seat.rest;
      else
        cmd.buttons = sh::kButtonAttack;
      // The best thing he owns that has rounds, for the distance: never the hook.
      const int far_first[] = {gc::kQ3RocketLauncher, gc::kQ3Railgun, gc::kQ3LightningGun,
                               gc::kQ3PlasmaGun,      gc::kQ3Shotgun, gc::kQ3Machinegun};
      const int near_first[] = {gc::kQ3LightningGun, gc::kQ3PlasmaGun,      gc::kQ3Shotgun,
                                gc::kQ3Machinegun,   gc::kQ3RocketLauncher, gc::kQ3Railgun};
      cmd.impulse = gc::kQ3Gauntlet;
      for (const int w : flat > 200 ? far_first : near_first)
        if ((ps.stats[gc::kQ3StatWeapons] & (1 << w)) && ps.ammo[w] != 0) {
          cmd.impulse = static_cast<uint8_t>(w);
          break;
        }
      cmd.forward = flat > 320 ? 400 : flat < 140 ? -400 : 0;
      cmd.side = ((m.step / 70 + i) & 1) ? 400 : -400;
      seat.heading = yaw;
      seat.stopped = 0;
    } else {
      const double pace = std::sqrt(double(ps.velocity[0]) * ps.velocity[0] +
                                    double(ps.velocity[1]) * ps.velocity[1]);
      seat.stopped = pace < 60 ? seat.stopped + 1 : 0;
      if (seat.stopped > 25) {  // stopped by something: another way, with a hop
        seat.heading += 70 + 220 * static_cast<float>(ge::core::next(m.rng));
        seat.stopped = 0;
        seat.hop = 12;
      }
      yaw = seat.heading;
      cmd.forward = 400;
      if (seat.hop > 0) {
        --seat.hop;
        cmd.buttons = sh::kButtonJump;
      }
    }
  }
  cmd.angles = {named(ps, 0, pitch), named(ps, 1, yaw), 0};
  return cmd;
}

bool start_match(gl::Lab& lab, Match& m) {
  std::string error;
  if (!m.r.start(m.spec, error)) {
    lab.fail("the match's map did not start: " + error,
             "next: read the reason above. Skill: shooter.");
    return false;
  }
  return true;
}

// The map from above: every face that looks up, lighter the higher it lies, a dark line where
// the height drops; then each player's path and deaths.
struct Plan {
  gl::Picture picture;
  double lo[2] = {}, hi[2] = {}, scale = 1;
  int pad = 24;
  double px(double x) const { return pad + (x - lo[0]) * scale; }
  double py(double y) const { return pad + (hi[1] - y) * scale; }
};

Plan plan_of(const br::Map& map) {
  Plan p;
  const br::Model& world = map.models[0];
  for (int k = 0; k < 2; ++k) {
    p.lo[k] = world.mins[k];
    p.hi[k] = world.maxs[k];
  }
  const double wide = std::max(p.hi[0] - p.lo[0], p.hi[1] - p.lo[1]);
  p.scale = wide > 0 ? 900.0 / wide : 1;
  const int w = static_cast<int>((p.hi[0] - p.lo[0]) * p.scale) + 2 * p.pad;
  const int h = static_cast<int>((p.hi[1] - p.lo[1]) * p.scale) + 2 * p.pad;
  const float none = -1e9f;
  std::vector<float> top(static_cast<size_t>(w) * static_cast<size_t>(h), none);
  for (uint32_t s = world.first_surface; s < world.first_surface + world.surface_count; ++s) {
    const br::Surface& surface = map.surfaces[s];
    if (surface.kind == br::SurfaceKind::sky) continue;
    for (uint32_t t = surface.first; t + 2 < surface.first + surface.count; t += 3) {
      const float* a = map.vertices[map.indices[t]].pos;
      const float* b = map.vertices[map.indices[t + 1]].pos;
      const float* c = map.vertices[map.indices[t + 2]].pos;
      const double ax = p.px(a[0]), ay = p.py(a[1]), bx = p.px(b[0]), by = p.py(b[1]),
                   cx = p.px(c[0]), cy = p.py(c[1]);
      const double area = (bx - ax) * (cy - ay) - (cx - ax) * (by - ay);
      if (std::fabs(area) < 1e-6) continue;  // edge on from above
      // Only faces that look up: a floor's normal, not a ceiling's.
      const double nz = double(b[0] - a[0]) * (c[1] - a[1]) - double(c[0] - a[0]) * (b[1] - a[1]);
      const double ux = b[0] - a[0], uy = b[1] - a[1], uz = b[2] - a[2];
      const double vx = c[0] - a[0], vy = c[1] - a[1], vz = c[2] - a[2];
      const double nx = uy * vz - uz * vy, ny = uz * vx - ux * vz;
      const double len = std::sqrt(nx * nx + ny * ny + nz * nz);
      if (len <= 0 || std::fabs(nz) / len < 0.5) continue;
      const int x0 = std::max(0, static_cast<int>(std::floor(std::min({ax, bx, cx}))));
      const int x1 = std::min(w - 1, static_cast<int>(std::ceil(std::max({ax, bx, cx}))));
      const int y0 = std::max(0, static_cast<int>(std::floor(std::min({ay, by, cy}))));
      const int y1 = std::min(h - 1, static_cast<int>(std::ceil(std::max({ay, by, cy}))));
      for (int y = y0; y <= y1; ++y)
        for (int x = x0; x <= x1; ++x) {
          const double qx = x + 0.5, qy = y + 0.5;
          const double wa = ((bx - qx) * (cy - qy) - (cx - qx) * (by - qy)) / area;
          const double wb = ((cx - qx) * (ay - qy) - (ax - qx) * (cy - qy)) / area;
          const double wc = 1 - wa - wb;
          if (wa < 0 || wb < 0 || wc < 0) continue;
          const auto z = static_cast<float>(wa * a[2] + wb * b[2] + wc * c[2]);
          float& kept =
              top[static_cast<size_t>(y) * static_cast<size_t>(w) + static_cast<size_t>(x)];
          kept = std::max(kept, z);
        }
    }
  }
  float low = 1e9f, high = -1e9f;
  for (const float z : top)
    if (z > none) {
      low = std::min(low, z);
      high = std::max(high, z);
    }
  p.picture = gl::create_picture(w, h, gl::Rgba{14, 20, 30, 255});
  for (int y = 0; y < h; ++y)
    for (int x = 0; x < w; ++x) {
      const size_t at = static_cast<size_t>(y) * static_cast<size_t>(w) + static_cast<size_t>(x);
      if (top[at] <= none) continue;
      const float share = high > low ? (top[at] - low) / (high - low) : 0.5f;
      float shade = 70 + 120 * share;
      const float beside = x + 1 < w ? top[at + 1] : none;
      const float below = y + 1 < h ? top[at + static_cast<size_t>(w)] : none;
      if (beside <= none || below <= none || std::fabs(beside - top[at]) > 12 ||
          std::fabs(below - top[at]) > 12)
        shade *= 0.45f;  // a drop or a wall's foot
      const auto v = static_cast<uint8_t>(shade);
      gl::set_pixel(p.picture, x, y, gl::Rgba{v, v, static_cast<uint8_t>(shade * 0.92f), 255});
    }
  return p;
}

constexpr gl::Rgba kSeatColours[8] = {
    {240, 96, 80, 255},   {80, 160, 250, 255}, {250, 200, 60, 255}, {120, 220, 130, 255},
    {220, 120, 240, 255}, {90, 220, 220, 255}, {250, 150, 60, 255}, {200, 200, 200, 255}};

// The match on our rules, or, given a mod's compiled rules `module`, on those: every metric and
// picture of the second named with `tag`. What the match ended with, player by player (score,
// deaths, where he stood); empty when it could not be played.
std::vector<float> match(gl::Lab& lab, std::span<const uint8_t> module = {},
                         const std::string& tag = "") {
  Match m;
  if (!match_map(lab, m.spec)) return {};
  m.players = std::clamp(static_cast<int>(lab.arg_num("players")), 2, 8);
  m.seats.resize(static_cast<size_t>(m.players));
  m.r = sv::q3_runner(sv::make_q3_server({.seed = 46}));
  const std::string whose = module.empty() ? "" : ", the mod's own rules";
  if (!module.empty()) {
    sv::Q3Server& s = *sv::q3_of(m.r);
    sv::Q3ModHost host;
    host.cvars = &s.cvars;
    std::string error;
    if (!sv::q3_mod_take(s.game, module, host, error)) {
      lab.fail("the mod's rules do not load: " + error,
               "next: pass --module=<a mod's pack or its vm/qagame.qvm>. Skill: progs.");
      return {};
    }
  }
  m.r.console("fraglimit 0");
  m.r.console("timelimit 0");
  if (!start_match(lab, m)) return {};
  if (module.empty()) {
    curves(lab, *m.spec.brushes);
  } else {  // whose rules started the map, in their own words
    gl::LabTable said{"the server's console as the mod's rules started the map", {"line"}, {}};
    for (const std::string& line : m.r->console) said.rows.push_back({line});
    lab.table(said);
  }
  const char* const names[8] = {"Ana", "Ben", "Cyd", "Dov", "Eli", "Fay", "Gus", "Hal"};
  for (int i = 0; i < m.players; ++i) {
    m.r.connect(i, names[i], false, false);
    m.seats[static_cast<size_t>(i)].heading = static_cast<float>(i) * 97;
  }
  const double seconds = lab.arg_num("match-seconds");
  const int steps = static_cast<int>(seconds / kTick);
  std::vector<gl::Trace> scores(static_cast<size_t>(m.players));
  for (int i = 0; i < m.players; ++i) scores[static_cast<size_t>(i)].label = names[i];
  int starts = 1;
  const float nan = std::nanf("");
  for (m.step = 0; m.step < steps; ++m.step) {
    std::vector<sh::Packet> packets(static_cast<size_t>(m.players));
    ++m.sequence;
    for (int i = 0; i < m.players; ++i) {
      sh::Packet& p = packets[static_cast<size_t>(i)];
      p.client = i;
      p.sequence = m.sequence;
      p.cmds[0] = p.cmds[1] = p.cmds[2] = hands(m, i);
    }
    m.r.frame(packets.data(), m.players);
    if (!m.r->stop_reason.empty()) {
      lab.fail("the rules stopped: " + m.r->stop_reason,
               "next: read the reason above. Skill: shooter.");
      return {};
    }
    if (!m.r->pending_map.empty()) {  // the rules asked for the map again
      if (!start_match(lab, m)) return {};
      ++starts;
    }
    const sv::Q3Game& g = sv::q3_of(m.r)->game;
    for (int i = 0; i < m.players; ++i) {
      Seat& seat = m.seats[static_cast<size_t>(i)];
      const gc::Q3PlayerState& ps = g.clients[i].ps;
      const bool alive = ps.stats[gc::kQ3StatHealth] > 0;
      if (seat.alive && !alive) {
        seat.deaths.push_back(ps.origin[0]);
        seat.deaths.push_back(ps.origin[1]);
      }
      seat.alive = alive;
      if (m.step % 8 == 0) {
        seat.path.push_back(alive ? ps.origin[0] : nan);
        seat.path.push_back(alive ? ps.origin[1] : nan);
      }
      if (m.step % 77 == 0) {
        scores[static_cast<size_t>(i)].x.push_back(m.step * kTick);
        scores[static_cast<size_t>(i)].y.push_back(ps.persistant[gc::kQ3PersScore]);
      }
    }
  }
  const sv::Q3Game& g = sv::q3_of(m.r)->game;
  gl::LabTable board{
      "the match's scoreboard after " + fixed(seconds, 0) + " s on " + m.spec.name + whose,
      {"player", "score", "deaths", "hits", "health", "weapons"},
      {}};
  int kills = 0, deaths = 0;
  std::vector<float> ends;
  for (int i = 0; i < m.players; ++i) {
    const gc::Q3PlayerState& ps = g.clients[i].ps;
    const int died = static_cast<int>(m.seats[static_cast<size_t>(i)].deaths.size() / 2);
    int weapons_held = 0;
    for (int w = 1; w < gc::kQ3WeaponCount; ++w)
      weapons_held += (ps.stats[gc::kQ3StatWeapons] >> w) & 1;
    const std::string key = tag + "match.player-" + std::to_string(i + 1);
    lab.metric(key + ".score", ps.persistant[gc::kQ3PersScore], "frags");
    lab.metric(key + ".deaths", died, "count");
    lab.metric(key + ".hits", ps.persistant[gc::kQ3PersHits], "count");
    lab.metric(key + ".x", ps.origin[0], "units");
    lab.metric(key + ".y", ps.origin[1], "units");
    board.rows.push_back({names[i], std::to_string(ps.persistant[gc::kQ3PersScore]),
                          std::to_string(died), std::to_string(ps.persistant[gc::kQ3PersHits]),
                          std::to_string(ps.stats[gc::kQ3StatHealth]),
                          std::to_string(weapons_held)});
    kills += std::max(0, ps.persistant[gc::kQ3PersScore]);
    ends.insert(ends.end(), {static_cast<float>(ps.persistant[gc::kQ3PersScore]),
                             static_cast<float>(died), ps.origin[0], ps.origin[1]});
    deaths += died;
  }
  lab.metric(tag + "match.deaths", deaths, "count");
  lab.metric(tag + "match.starts", starts, "count");
  lab.metric(tag + "match.level-time", g.level.time, "ms");
  lab.table(board);
  if (deaths == 0)
    lab.fail("nobody died in " + fixed(seconds, 0) + " s of the match",
             "next: run with --match-seconds=120 and read the scoreboard. Skill: shooter.");

  gl::LineChart chart;
  chart.spikes = false;
  chart.frame = {"THE MATCH'S SCORES", m.spec.name + ", free for all, scripted players" + whose,
                 "t (s)", "score"};
  chart.traces = scores;
  lab.shot({tag + "match-scores",
            chart.frame.title,
            "Each scripted player's score through the match: a step up for a kill, a step down "
            "for a death of his own making.",
            "every line moving: everyone finds someone to fight",
            {{"map", m.spec.name}, {"players", std::to_string(m.players)}}},
           gl::to_picture(gl::line_chart(chart).plot));

  Plan plan = plan_of(*m.spec.brushes);
  for (int i = 0; i < m.players; ++i) {
    const Seat& seat = m.seats[static_cast<size_t>(i)];
    const gl::Rgba colour = kSeatColours[i];
    for (size_t k = 2; k + 1 < seat.path.size(); k += 2) {
      const float x0 = seat.path[k - 2], y0 = seat.path[k - 1], x1 = seat.path[k],
                  y1 = seat.path[k + 1];
      if (std::isnan(x0) || std::isnan(x1)) continue;
      if (std::fabs(x1 - x0) + std::fabs(y1 - y0) > 200) continue;  // a teleporter, a new spawn
      gl::draw_line(plan.picture, plan.px(x0), plan.py(y0), plan.px(x1), plan.py(y1), colour);
    }
  }
  for (int i = 0; i < m.players; ++i) {
    const Seat& seat = m.seats[static_cast<size_t>(i)];
    for (size_t k = 0; k + 1 < seat.deaths.size(); k += 2) {
      const double x = plan.px(seat.deaths[k]), y = plan.py(seat.deaths[k + 1]);
      gl::fill_disc(plan.picture, x, y, 5, gl::Rgba{0, 0, 0, 255});
      gl::fill_disc(plan.picture, x, y, 3.5, kSeatColours[i]);
    }
    gl::draw_text(plan.picture, 8 + i * 60, 6, names[i], kSeatColours[i], 2);
  }
  const bool drawn = !m.spec.brushes->vertices.empty();
  lab.shot({tag + "match-plan",
            "THE MATCH FROM ABOVE: " + m.spec.name + whose,
            std::string(drawn ? "The map's floors from above, lighter the higher they lie, with "
                              : "This map carries no faces to draw, so on an empty ground: ") +
                "each scripted player's path in his colour and a dot where he died.",
            drawn ? "paths that stay on the floors and stop at the walls; dots where paths of "
                    "two colours meet"
                  : "paths that cross and turn; dots where paths of two colours meet",
            {{"map", m.spec.name},
             {"seconds", fixed(seconds, 0)},
             {"deaths", std::to_string(deaths)},
             {"frags", std::to_string(kills)}}},
           plan.picture);
  return ends;
}

void run(gl::Lab& lab) {
  std::string error;
  const std::shared_ptr<const br::Map> floor = floor_map(error);
  if (floor == nullptr) {
    lab.fail("the floor did not build: " + error, "next: read the reason above. Skill: brush.");
    return;
  }
  weapons(lab, floor);
  rocket_jump(lab, floor);
  const std::vector<float> ours = match(lab);
  std::vector<uint8_t> module;
  if (!module_of(lab, module) || module.empty()) return;
  const std::vector<float> theirs = match(lab, module, "module-");
  // The players the two matches left differently: a score, a death or a place not to the bit.
  int differ = 0;
  for (size_t k = 0; k + 3 < std::min(ours.size(), theirs.size()); k += 4)
    for (size_t i = k; i < k + 4; ++i)
      if (std::bit_cast<uint32_t>(ours[i]) != std::bit_cast<uint32_t>(theirs[i])) {
        ++differ;
        break;
      }
  lab.metric("module-match.players-unlike-ours", differ, "count");
}

const gl::LabSpec kSpec{
    "se-q3-fight",
    gl::LabKind::scenario,
    "game:shooters_edge",
    "Quake III Arena's rules on their runner (q3/server/q3_server.hpp): the weapons, a match",
    "shooter",
    "Does each of Quake III Arena's weapons deal its damage at its period on the runner, does a "
    "rocket at the feet lift its shooter, and do scripted players play a match on a map?",
    {{"seconds", "10", "seconds each weapon is held"},
     {"match-seconds", "120", "seconds of the match"},
     {"players", "4", "scripted players in the match (2 to 8)"},
     {"pack", "", "the game's pack to read the match's map from (a .pk3 file's path)"},
     {"map", "q3dm17", "the map of that pack the match is played on"},
     {"module", "", "a mod's own rules to play the match again on (a pack or its .qvm)"}},
    "--seconds=3 --match-seconds=30",
    run,
};
GE_LAB(kSpec);

}  // namespace
