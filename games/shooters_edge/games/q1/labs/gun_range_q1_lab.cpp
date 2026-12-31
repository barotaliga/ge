// LAB `gun-range-q1`: do Quake's guns fire as Quake's do? Quake's own deathmatch rules (`localinfo
// rules q1`, Quake's weapon rows) run on the shooter's gun range (shooter/gun_range.hpp): each gun
// is held on a wall 1900 units off and then on a body, and its rounds, rate, muzzle, spread and
// damage are laid beside the game's own, which were read off the game firing (the rate, the muzzle
// and the spread) and off its rules (the damage).
//
// ge:summary Lab: Quake's guns on the range: rounds, rate, spread and damage beside the game's own
// ge:keywords lab gun-range q1 quake weapons spread rate-of-fire shotgun nailgun compare-original
// ge:skill shooter labs
// ge:test tests/shooter_gun_range_test.cpp
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "lab/lab.hpp"
#include "shooter/brush_hull.hpp"
#include "shooter/gun_range.hpp"
#include "shooter/labs/gun_range_report.hpp"
#include "shooters_edge/games/q1/server/commands.hpp"
#include "shooters_edge/games/q1/server/qc_server.hpp"
#include "shooters_edge/profiles/arsenal.hpp"
#include "shooters_edge/server/baseline_mod.hpp"
#include "shooters_edge/sim/arena.hpp"

namespace {

namespace gl = ge::lab;
namespace pg = ge::quakec;
namespace sh = ge::shooter;
namespace sv = shooters_edge::server;
namespace pf = shooters_edge::profiles;

constexpr float kBarrel = 4000.0f / sh::kRangeWall;  // the nailgun's barrels, 4 units each way
constexpr float kLob = sh::kRangeWall / 3 - 22;      // a grenade's 200 up for 600 ahead
constexpr float kGravity = 800;

// The game's own. A spread of s either way falls evenly over a square: s / √3 from its middle.
const std::vector<sh::RangeGun> kGuns = {
    {"Axe", {9, 1, 0.5f, 0, 0, 0, 0, 0, 0, 20, 20}, "measured"},
    {"Shotgun", {54, 6, 0.5f, 0, -7.8f, 40, 40, 23.1f, 23.1f, 24, 24}, "measured"},
    {"Super Shotgun", {98, 14, 0.7f, 0, -7.8f, 140, 80, 80.8f, 46.2f, 56, 56}, "measured"},
    {"Nailgun", {46, 1, 0.1f, 0, -6, kBarrel, 0, kBarrel, 0, 9, 9}, "measured"},
    {"Super Nailgun", {46, 1, 0.1f, 0, -6, 0, 0, 0, 0, 18, 18}, "measured"},
    {"Grenade Launcher", {8, 1, 0.6f, 0, kLob, 0, 0, 0, 0, 90, 120}, "measured"},
    {"Rocket Launcher", {6, 1, 0.8f, 0, -6, 0, 0, 0, 0, 100, 120}, "measured"},
    {"Lightning Gun", {46, 1, 0.1f, 0, 0, 0, 0, 0, 0, 30, 30}, "measured"},
};
constexpr int kAxe = 0, kGrenades = 5, kLightning = 7;

struct Range {
  pg::Progs progs;
  sh::ModelData map;
  std::unique_ptr<sv::QcServer> s;
  int items = 0, health = 0, attack_finished = 0;
  int ammo[4] = {};  // shells, nails, rockets, cells
  uint32_t sequence = 0;
  bool body = false;
  int gun = 0;

  float read(int e, int field) { return pg::as_float(pg::entity_field(s->q.vm, e, field)[0]); }
  void write(int e, int field, float v) { pg::entity_field(s->q.vm, e, field)[0] = pg::as_word(v); }
};

constexpr int kShooter = 1, kTarget = 2;  // the players' entities
constexpr float kStock = 200, kHealth = 100, kBodyHealth = 2000;

bool open(Range& r, std::string& error) {
  if (!sv::baseline_mod(r.progs, error)) return false;
  sv::QcServerOptions o;
  o.loop.max_edicts = 512;
  r.s = sv::make_qc_server(r.progs, o, error);
  if (r.s == nullptr) return false;
  sv::server_command(*r.s, "localinfo rules q1");
  sv::server_command(*r.s, "deathmatch 1");
  for (const std::string& line : pf::arsenal_lines(pf::kQ1Arsenal)) sv::server_command(*r.s, line);
  std::vector<sh::Brush> brushes;
  for (const sh::RangeBox& b : sh::kRangeBoxes)
    brushes.push_back(shooters_edge::sim::box_brush(b.lo, b.hi));
  r.map = sh::build_brush_model(brushes);
  sv::MapSpec map;
  map.name = "range";
  map.models = {r.map.model()};
  map.entities = R"({ "classname" "worldspawn" }
{ "classname" "info_player_start" "origin" "0 0 24" }
{ "classname" "info_player_deathmatch" "origin" "0 0 24" }
{ "classname" "info_player_deathmatch" "origin" "-200 0 24" })";
  if (!sv::load_map(*r.s, map, error)) return false;
  sv::connect(*r.s, 0, "Ana", false, true);
  sv::connect(*r.s, 1, "Ben", false, true);
  const auto field = [&r](const char* name) {
    const pg::Def* d = pg::find_field(r.progs, name);
    return d == nullptr ? 0 : static_cast<int>(d->offset);
  };
  r.items = field("items");
  r.health = field("health");
  r.attack_finished = field("attack_finished");
  const char* const kinds[4] = {"ammo_shells", "ammo_nails", "ammo_rockets", "ammo_cells"};
  for (int k = 0; k < 4; k++) r.ammo[k] = field(kinds[k]);
  return true;
}

// The player on his mark with every gun stocked, the body out of the way or in it, both whole.
void place(Range& r) {
  sv::QcServer& s = *r.s;
  sh::set_origin(s.sv, kShooter, sh::kRangeMark);
  sh::set_origin(s.sv, kTarget, r.body ? sh::kRangeBody : sh::kRangeAway);
  for (const int e : {kShooter, kTarget}) s.sv.edicts[static_cast<size_t>(e)].velocity = {};
  shooters_edge::sim::enter_qc(s.q, s.sv);
  r.write(kShooter, r.health, kHealth);
  r.write(kTarget, r.health, kBodyHealth);
  for (const int field : r.ammo) r.write(kShooter, field, kStock);
  shooters_edge::sim::leave_qc(s.q);
}

// One server frame of 14 ms: the shooter with the trigger as told, the body still.
void frame(Range& r, bool held, uint8_t impulse = 0) {
  sh::Packet packets[2];
  r.sequence++;
  for (int c = 0; c < 2; c++) {
    packets[c].client = c;
    packets[c].sequence = r.sequence;
    for (sh::MoveCmd& m : packets[c].cmds) {
      m = {};
      m.msec = 14;
      if (c == 0 && held) m.buttons = sh::kButtonAttack;
      if (c == 0) m.impulse = impulse;
    }
  }
  sv::qc_frame(*r.s, packets, 2);
}

float spent(Range& r) {
  float left = 0;
  for (const int field : r.ammo) left += r.read(kShooter, field);
  return kStock * 4 - left;
}

int16_t at16(const std::vector<uint8_t>& b, size_t i) {
  return static_cast<int16_t>(b[i] | (b[i + 1] << 8));
}

void step(Range& r, bool held, sh::RangeStep& out) {
  place(r);
  sv::QcServer& s = *r.s;
  const int64_t before = s.out.events_total;
  const float ready = r.read(kShooter, r.attack_finished);
  frame(r, held);
  out.time = s.sv.time;
  out.damage = kBodyHealth - r.read(kTarget, r.health);
  // Neither the axe nor the lightning reaches the wall: a swing is told by the wait it sets, a
  // bolt by the cell it takes.
  if ((r.gun == kAxe && r.read(kShooter, r.attack_finished) != ready) ||
      (r.gun == kLightning && spent(r) > 0))
    out.rounds.push_back({{}, {}, 1, false});
  // The puffs on the wall: the message, its kind, how many pellets it stands for, the place.
  const auto& events = s.out.events;
  const int64_t first = s.out.events_total - static_cast<int64_t>(events.size());
  for (size_t k = static_cast<size_t>(before > first ? before - first : 0); k < events.size();
       k++) {
    const std::vector<uint8_t>& b = events[k].bytes;
    constexpr uint8_t kMessage = 23, kGunshot = 2;
    if (events[k].kind != sv::EventKind::multicast || b.size() < 9 || b[0] != kMessage ||
        b[1] != kGunshot)
      continue;
    const sh::Vec3f at = {static_cast<float>(at16(b, 3)) / 8, static_cast<float>(at16(b, 5)) / 8,
                          static_cast<float>(at16(b, 7)) / 8};
    if (r.gun != kAxe && r.gun != kLightning) out.rounds.push_back({at, {}, b[2]});
  }
  // A missile in flight past the ledge is read once, by its line, and taken away.
  if (r.body) return;
  for (int e = kTarget + 1; e < s.sv.num_edicts; e++) {
    sh::Edict& m = s.sv.edicts[static_cast<size_t>(e)];
    if (m.free || m.owner != kShooter || m.velocity == sh::Vec3f{}) continue;
    // A grenade has fallen since it was thrown from the player's middle: its throw is read back.
    const float flown = r.gun == kGrenades ? (m.origin.x - sh::kRangeMark.x) / m.velocity.x : 0;
    sh::RangeRound round{m.origin, m.velocity};
    round.at = sh::mad(round.at, -flown, m.velocity);
    round.way.z += kGravity * flown;
    out.rounds.push_back(round);
    sh::free_edict(s.sv, e);
  }
}

bool arm(Range& r, int gun, bool body) {
  r.gun = gun;
  r.body = body;
  constexpr float kEveryGun = 4096 + 1 + 2 + 4 + 8 + 16 + 32 + 64;  // the axe, then key 2 to 8
  place(r);
  shooters_edge::sim::enter_qc(r.s->q, r.s->sv);
  r.write(kShooter, r.items, kEveryGun);
  shooters_edge::sim::leave_qc(r.s->q);
  frame(r, false, static_cast<uint8_t>(gun + 1));
  for (int i = 0; i < 150; i++) {  // 2 s: the last gun's shots landed, the hand still
    place(r);
    frame(r, false);
  }
  return true;
}

void run(gl::Lab& lab) {
  Range r;
  std::string error;
  if (!open(r, error)) {
    lab.fail("Quake's rules did not start on the range: " + error,
             "Run tests/shooters_edge_arena_quake_test.cpp first; skill: quakec.");
    return;
  }
  sh::RangeHost host;
  host.arm = [&r](int gun, bool body) { return arm(r, gun, body); };
  host.step = [&r](bool held, sh::RangeStep& out) { step(r, held, out); };
  host.eye = sh::kRangeMark + sh::Vec3f{0, 0, 22};
  host.wall = sh::kRangeWall;
  host.step_time = 0.014;
  sh::labs::range_report(lab, "QUAKE", kGuns, host,
                         "Read quake_weapon_frame in games/shooters_edge/games/q1/server/"
                         "rules_common_weapons.cpp and games/q1/defs/q1_arms.hpp; skill: shooter.");
}

const gl::LabSpec kSpec = {
    "gun-range-q1",
    gl::LabKind::sim,
    "game:shooters_edge",
    "Quake's deathmatch weapons as its rules fire them (games/shooters_edge/games/q1/server)",
    "shooter",
    "Do Quake's guns fire as many rounds, as fast, as wide and as hard as the game's own?",
    sh::labs::range_flags(),
    "",
    run};
GE_LAB(kSpec);

}  // namespace
