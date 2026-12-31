// LAB `gun-range-q3`: do Quake III Arena's guns fire as Quake III Arena's do? Its rules run on the
// shooter's gun range (shooter/gun_range.hpp): each gun is held on a wall 1900 units off and then
// on a body, and its rounds, rate, muzzle, spread and damage are laid beside the game's own, worked
// out from its rules (the waits are whole milliseconds, a spread a plain formula): the game's paks,
// which running it needs, are nobody's to put here.
//
// ge:summary Lab: Quake III Arena's guns on the range: rounds, rate, spread, damage beside its own
// ge:keywords lab gun-range q3 weapons spread rate-of-fire shotgun-pattern compare-original
// ge:skill shooter labs
// ge:test tests/shooter_gun_range_test.cpp
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "bsp/map.hpp"
#include "lab/lab.hpp"
#include "shooter/gun_range.hpp"
#include "shooter/labs/gun_range_report.hpp"
#include "shooters_edge/games/q3/defs/q3_arms.hpp"
#include "shooters_edge/games/q3/defs/q3_defs.hpp"
#include "shooters_edge/games/q3/defs/q3_state.hpp"
#include "shooters_edge/games/q3/server/q3_rules.hpp"
#include "shooters_edge/games/q3/server/q3_server.hpp"

namespace {

namespace gc = ge::classic;
namespace gl = ge::lab;
namespace sh = ge::shooter;
namespace sv = shooters_edge::server;

// The game's own. A bullet flies off by 200 × 16 units at the line's end 131072 off, times a random
// distance along a random way round: a disc, s / √6 off its middle each way. A pellet by 700 × 16
// right and up apart: a square, s / √3. A grenade is thrown a fifth up from 14 ahead
// at 700 units a second, cut to whole units each way: 686 on and 137 up. The gauntlet waits 0.4 s
// and looks for a body on the command after, so commands of 13 ms make it 32 of them.
constexpr float kDisc = 200.0f * 16000 / 131072, kSquare = 700.0f * 16000 / 131072;
constexpr float kLob = (sh::kRangeWall - 14) * 137 / 686;
const std::vector<sh::RangeGun> kGuns = {
    {"Gauntlet", {11, 1, 0.416f, 0, 0, 0, 0, 0, 0, 50, 50}, "rules"},
    {"Machinegun",
     {45, 1, 0.1f, 0, 0, kDisc, kDisc, kDisc * 0.4082f, kDisc * 0.4082f, 7, 7},
     "rules"},
    {"Shotgun",
     {55, 11, 1, 0, 0, kSquare, kSquare, kSquare * 0.5774f, kSquare * 0.5774f, 110, 110},
     "rules"},
    {"Grenade Launcher", {6, 1, 0.8f, 0, kLob, 0, 0, 0, 0, 100, 100}, "rules"},
    {"Rocket Launcher", {6, 1, 0.8f, 0, 0, 0, 0, 0, 0, 100, 100}, "rules"},
    {"Lightning Gun", {90, 1, 0.05f, 0, 0, 0, 0, 0, 0, 8, 8}, "rules"},
    {"Railgun", {3, 1, 1.5f, 0, 0, 0, 0, 0, 0, 100, 100}, "rules"},
    {"Plasma Gun", {45, 1, 0.1f, 0, 0, 0, 0, 0, 0, 20, 20}, "rules"},
    {"BFG10K", {23, 1, 0.2f, 0, 0, 0, 0, 0, 0, 100, 100}, "rules"},
};

struct Range {
  sv::RulesRunner r;
  std::shared_ptr<const ge::bsp::Map> map;
  uint32_t sequence = 0;
  bool body = false;
  int weapon = 0;  // the game's number: the gun's place in the list and one

  sv::Q3Game& g() const { return sv::q3_of(r)->game; }
};

constexpr int32_t kStock = 200, kBodyHealth = 5000;

void put(sv::Q3Game& g, int slot, sh::Vec3f at, int32_t health) {
  gc::Q3PlayerState& ps = g.clients[slot].ps;
  for (int k = 0; k < 3; k++) {
    ps.origin[k] = at[k];
    ps.velocity[k] = 0;
  }
  g.ents[slot].health = ps.stats[gc::kQ3StatHealth] = health;
  ps.stats[gc::kQ3StatArmor] = 0;
  ps.stats[gc::kQ3StatMaxHealth] = health;  // or what is over it ebbs away
}

// The player on his mark, his gun stocked, the body out of the way or in it, both whole.
void place(Range& r) {
  put(r.g(), 0, sh::kRangeMark, 100);
  // The gauntlet swings at a body alone: it has one in reach for its count too.
  const bool near = r.body || r.weapon == gc::kQ3Gauntlet;
  put(r.g(), 1, near ? sh::kRangeBody : sh::kRangeAway, kBodyHealth);
  r.g().clients[0].ps.ammo[r.weapon] = kStock;
}

void frame(Range& r, bool held) {
  sh::Packet packets[2];
  r.sequence++;
  for (int c = 0; c < 2; c++) {
    packets[c].client = c;
    packets[c].sequence = r.sequence;
    for (sh::MoveCmd& m : packets[c].cmds) {
      m.msec = 13;
      if (c == 0 && held) m.buttons = sh::kButtonAttack;
    }
  }
  sv::q3_of(r.r)->hands[0].choice.wanted = static_cast<uint8_t>(r.weapon);
  r.r.frame(packets, 2);
}

// What an event entity tells of a round, once: it stands for a while for the clients to hear.
void read_event(sv::Q3Ent& e, sh::RangeStep& out) {
  const int32_t event = e.s.type - gc::kQ3KindEvents;
  if (event != gc::kQ3EvBulletHitWall && event != gc::kQ3EvRailTrail && event != gc::kQ3EvShotgun)
    return;
  e.s.type = gc::kQ3KindEvents;
  const sh::Vec3f at = gc::q3_vec(e.s.pos.base);
  if (event != gc::kQ3EvShotgun) {
    out.rounds.push_back({at, {}});
    return;
  }
  // A blast tells its seed: every client works the same pellets out from it.
  for (const sh::Vec3f& end : gc::q3_pellet_ends(at, gc::q3_vec(e.s.origin2), e.s.event_parm))
    out.rounds.push_back({at, (end - at) * (1.0f / 1024)});
}

void step(Range& r, bool held, sh::RangeStep& out) {
  place(r);
  frame(r, held);
  sv::Q3Game& g = r.g();
  out.time = static_cast<double>(g.clients[0].ps.command_time) / 1000;
  out.damage = static_cast<float>(kBodyHealth - g.ents[1].health);
  // Neither the gauntlet nor the lightning reaches the wall: a swing is told by its blow, a bolt
  // by the round it takes.
  if ((r.weapon == gc::kQ3Gauntlet && out.damage > 0) ||
      (r.weapon == gc::kQ3LightningGun && g.clients[0].ps.ammo[r.weapon] < kStock))
    out.rounds.push_back({{}, {}, 1, false});
  if (r.body) return;
  for (int32_t n = gc::kQ3MaxClients; n < g.level.entity_count; n++) {
    sv::Q3Ent& e = g.ents[n];
    if (!e.in_use) continue;
    if (e.s.type >= gc::kQ3KindEvents) read_event(e, out);
    if (e.s.type != gc::kQ3KindMissile) continue;
    // A missile in flight is read once, by its line, and taken away.
    out.rounds.push_back({gc::q3_vec(e.s.pos.base), gc::q3_vec(e.s.pos.delta)});
    sv::q3_free(g, e);
  }
}

bool arm(Range& r, int gun, bool body) {
  r.weapon = gun + 1;
  r.body = body;
  r.g().clients[0].ps.stats[gc::kQ3StatWeapons] |= 1 << r.weapon;
  for (int i = 0; i < 300; i++) {  // 4 s: the last gun's shots landed, this one up
    place(r);
    frame(r, false);
  }
  return r.g().clients[0].ps.weapon == r.weapon;
}

bool open(Range& r, std::string& error) {
  r.map = sh::range_map(&error);
  if (r.map == nullptr) return false;
  r.r = sv::q3_runner(sv::make_q3_server({}));
  sv::MapSpec spec;
  spec.name = "range";
  spec.brushes = r.map;
  if (!r.r.start(spec, error)) return false;
  r.r.connect(0, "Ana", false, false);
  r.r.connect(1, "Ben", false, false);
  return true;
}

void run(gl::Lab& lab) {
  Range r;
  std::string error;
  if (!open(r, error)) {
    lab.fail("Quake III Arena's rules did not start on the range: " + error,
             "Run tests/shooters_edge_q3_server_test.cpp first; skill: gen3.");
    return;
  }
  sh::RangeHost host;
  host.arm = [&r](int gun, bool body) { return arm(r, gun, body); };
  host.step = [&r](bool held, sh::RangeStep& out) { step(r, held, out); };
  host.eye = sh::kRangeMark + sh::Vec3f{0, 0, static_cast<float>(gc::kQ3ViewStand)};
  host.wall = sh::kRangeWall;
  host.step_time = 0.013;
  sh::labs::range_report(lab, "QUAKE III ARENA", kGuns, host,
                         "Read kQ3Arms in games/shooters_edge/games/q3/defs/q3_arms.hpp and "
                         "games/q3/server/q3_weapons.cpp; skill: gen3.");
}

const gl::LabSpec kSpec = {
    "gun-range-q3",
    gl::LabKind::sim,
    "game:shooters_edge",
    "Quake III Arena's weapons as its rules fire them (games/shooters_edge/games/q3/server)",
    "shooter",
    "Do Quake III Arena's guns fire as many rounds, as fast, as wide and as hard as the game's "
    "own?",
    sh::labs::range_flags(),
    "",
    run};
GE_LAB(kSpec);

}  // namespace
