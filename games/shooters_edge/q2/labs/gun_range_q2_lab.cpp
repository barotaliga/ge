// LAB `gun-range-q2`: do Quake II's guns fire as Quake II's do? Its deathmatch rules run on the
// shooter's gun range (shooter/gun_range.hpp): each gun is held on a wall 1900 units off and then
// on a body, and its rounds, rate, muzzle, spread and damage are laid beside the game's own, read
// off the game firing. The aim is level and due east, whole degrees, where the game's cut of a
// bullet's way to whole degrees changes nothing; `--aim=2.6,4.7` shows the cut (its bullets
// and pellets land up to a degree off, the rest straight), `--aimfix=1` lifts it.
//
// ge:summary Lab: Quake II's guns on the range: rounds, rate, spread, damage beside the game's own
// ge:keywords lab gun-range q2 weapons spread rate-of-fire chaingun hyperblaster compare-original
// ge:skill shooter labs
// ge:test tests/shooter_gun_range_test.cpp
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <memory>
#include <string>
#include <vector>

#include "brush/map.hpp"
#include "core/libm/libm.hpp"
#include "core/math.hpp"
#include "lab/lab.hpp"
#include "shooter/gun_range.hpp"
#include "shooter/labs/gun_range_report.hpp"
#include "shooters_edge/q2/server/q2_fight.hpp"
#include "shooters_edge/q2/server/q2_server.hpp"

namespace {

namespace gl = ge::lab;
namespace sh = ge::shooter;
namespace sv = shooters_edge::server;

constexpr float kFour = 4000.0f / sh::kRangeWall;  // 4 units at the wall, thousandths
// A grenade's 200 up for 600 ahead, from 8 before the eye and 8 below it.
constexpr float kLob = (sh::kRangeWall - 8) / 3 - 8;

// The game's own, the shots leaving 8 to the right of the eye and 8 below it. A spread of s units
// either way at the line's end 8192 off falls evenly: s / √3 from its middle. The machinegun and
// the chaingun fire at 300 and 500; the shotgun 500 and 500; the super shotgun two halves of 1000
// and 500 turned 5 degrees each way. The machinegun's own kick shakes its aim up to 0.7 degrees
// either way, which the cut takes away at a whole degree (`cut_shake`); the chaingun's muzzle and
// the hyperblaster's wander by 4 units.
const std::vector<sh::RangeGun> kGuns = {
    {"Blaster", {9, 1, 0.5f, 8, -8, 0, 0, 0, 0, 15, 15}, "measured"},
    {"Shotgun", {48, 12, 1.2f, 8, -8, 61, 61, 35.2f, 35.2f, 48, 48}, "measured"},
    {"Super Shotgun", {80, 20, 1.2f, 8, -8, 212, 62, 112.5f, 35.5f, 120, 120}, "measured"},
    {"Machinegun", {44, 1, 0.1f, 8, -8, 48.8f, 61, 22.3f, 35.2f, 8, 8}, "measured"},
    {"Chaingun", {119, 2.88f, 0.1f, 7, -8, 38.7f, 63.1f, 21.2f, 35.3f, 6, 18}, "measured"},
    {"Grenade Launcher", {4, 1, 1.2f, 8, kLob, 16.7f, 16.7f, 9.6f, 9.6f, 100, 120}, "measured"},
    {"Rocket Launcher", {5, 1, 0.9f, 8, -8, 0, 0, 0, 0, 100, 120}, "measured"},
    {"HyperBlaster", {44, 1, 0.1f, 8, -8, 0, kFour, 0, kFour * 0.7071f, 15, 15}, "measured"},
    {"Railgun", {3, 1, 1.6f, 7, -8, 0, 0, 0, 0, 100, 100}, "measured"},
    {"BFG10K", {2, 1, 2.5f, 8, -8, 0, 0, 0, 0, 0, 0}, "measured"},
};

constexpr double kShake = 0.7;  // degrees the machinegun's kick turns its bullets, either way

// The machinegun's row: its shake is cut to whole degrees with the aim, so at a whole degree its
// bullets fly straight and between two they part between them. The game held at 0 lands 37 to 38
// thousandths off at most, at 134.7 its middle 6.5 right.
void cut_shake(sh::RangeNumbers& g, float yaw) {
  constexpr int kDraws = 2000;
  const auto per = [](double degrees) {
    return ge::core::libm::tan(degrees * ge::core::kPi / 180) * 1000;
  };
  std::vector<double> off;
  double mean = 0, var = 0, most = 0;
  for (int i = 0; i < kDraws; i++) {
    const double turned = static_cast<double>(yaw) + kShake * ((i + 0.5) * 2 / kDraws - 1);
    off.push_back(per(static_cast<double>(yaw) - std::trunc(turned)));
    mean += off.back() / kDraws;
  }
  for (const double o : off) {
    var += (o - mean) * (o - mean) / kDraws;
    most = std::max(most, std::fabs(o - mean));
  }
  constexpr double kWide = 300.0 / 8192 * 1000;  // its spread alone
  g.right += static_cast<float>(mean * static_cast<double>(sh::kRangeWall) / 1000);
  g.wide_right = static_cast<float>(kWide + most);
  g.rms_right = static_cast<float>(std::sqrt(kWide * kWide / 3 + var));
}

// The game's own at an aim of `aim` (pitch down, yaw): its bullets and pellets fly as
// from the whole degree below, so their middle lies the fractions to the right and up. Read off the
// game at (2.6, 134.7): 90 to 100 right and 73 to 92 up at 8192, where the fractions say 100
// and 86. A grenade keeps its aim (ten thrown at 134.7: 134.6 in the mean).
std::vector<sh::RangeGun> guns_aimed(sh::Vec3f aim, bool aimfix) {
  std::vector<sh::RangeGun> guns = kGuns;
  const auto off = [](float degrees) {
    const double part = static_cast<double>(degrees) - std::trunc(static_cast<double>(degrees));
    return static_cast<float>(ge::core::libm::tan(part * ge::core::kPi / 180) *
                              static_cast<double>(sh::kRangeWall));
  };
  for (sh::RangeGun& g : guns) {
    // The ones that spread, thrown grenades apart.
    const bool cut = g.original.rms_right > 0 && g.name != "Grenade Launcher";
    if (aimfix) {  // every line onto the eye's own point; a grenade's lob stays
      g.original.right = 0;
      if (g.name == "HyperBlaster") g.original.wide_up = g.original.rms_up = 0;  // its ring too
      g.original.up = g.name == "Grenade Launcher" ? g.original.up + 8 : 0;
    } else if (cut) {
      if (g.name == "Machinegun")
        cut_shake(g.original, aim.y);
      else
        g.original.right += off(aim.y);
      g.original.up += off(aim.x);
    }
  }
  return guns;
}

std::vector<gl::LabFlag> flags() {
  std::vector<gl::LabFlag> f = sh::labs::range_flags();
  f.push_back({"aim", "0,0", "the player's view, pitch down and yaw in degrees, within 5 of 0,0"});
  f.push_back({"aimfix", "0", "the server's `aimfix`: 1 fires onto the crosshair's point"});
  return f;
}

struct Range {
  sv::RulesRunner r;
  std::shared_ptr<const ge::brush::Map> map;
  uint32_t sequence = 0;
  bool body = false;
  int gun = 0;
  sh::Vec3f aim;  // his view: pitch (down), yaw

  sv::Q2Server& s() const { return *sv::q2_of(r); }
};

constexpr float kBodyHealth = 5000;
constexpr sh::Vec3f kEye = {0, 0, sh::kRangeMark.z + 22};

void put(sv::Q2Player& p, sh::Vec3f at) {
  for (int k = 0; k < 3; k++) {
    p.move.origin[k] = static_cast<int32_t>(at[k] * 8);
    p.move.velocity[k] = 0;
  }
}

// The player on his mark, his gun stocked, the body out of the way or in it, both whole.
void place(Range& r) {
  sv::Q2Player& shooter = r.s().players[0];
  sv::Q2Player& target = r.s().players[1];
  put(shooter, sh::kRangeMark);
  put(target, r.body ? sh::kRangeBody : sh::kRangeAway);
  shooter.health = 100;
  target.health = kBodyHealth;
  const sv::SqWeaponRow& row = sv::kSqWeapons[r.gun];
  if (row.per_shot > 0) shooter.body.ammo[static_cast<int>(row.ammo)] = 200;
}

// One host tick of 13 ms; the game's own frame is 100.
void frame(Range& r, bool held) {
  sh::Packet packets[2];
  r.sequence++;
  for (int c = 0; c < 2; c++) {
    packets[c].client = c;
    packets[c].sequence = r.sequence;
    for (sh::MoveCmd& m : packets[c].cmds) {
      m.msec = 13;
      if (c == 0) m.angles = r.aim;
      if (c == 0 && held) m.buttons = sh::kButtonAttack;
    }
  }
  r.r.frame(packets, 2);
}

void step(Range& r, bool held, sh::RangeStep& out) {
  place(r);
  sv::Q2Server& s = r.s();
  const int64_t before = s.out.events_total;
  frame(r, held);
  out.time = s.level_time;
  out.damage = kBodyHealth - s.players[1].health;
  const auto& events = s.out.events;
  const int64_t first = s.out.events_total - static_cast<int64_t>(events.size());
  for (size_t k = static_cast<size_t>(before > first ? before - first : 0); k < events.size();
       k++) {
    const sv::NetEvent& ev = events[k];
    if (ev.kind == sv::EventKind::point_effect &&
        (ev.text == "te_gunshot" || ev.text == "te_shotgun"))
      out.rounds.push_back({ev.origin, ev.origin - kEye});
    if (ev.kind == sv::EventKind::trail_effect && ev.text == "te_railtrail") {
      const sh::Vec3f at{ev.values[0], ev.values[1], ev.values[2]};
      out.rounds.push_back({at, at - kEye});
    }
  }
  // A missile in flight is read once, by its line, and taken away.
  if (r.body) return;
  for (sv::Q2Missile& m : s.missiles) {
    if (!m.live) continue;
    out.rounds.push_back({m.origin, m.velocity});
    m.live = false;
  }
}

bool arm(Range& r, int gun, bool body) {
  r.gun = gun;
  r.body = body;
  const sv::SqWeaponRow& row = sv::kSqWeapons[gun];
  if (row.item != nullptr) r.s().players[0].body.counts[sv::sq_item(row.item)] = 1;
  place(r);
  r.r.client_command(0, std::string("use ") + row.name);
  for (int i = 0; i < 400; i++) {  // 5 s: the last gun put away, this one up and idle
    place(r);
    frame(r, false);
  }
  const sv::SqHand& hand = r.s().players[0].hand;
  return hand.weapon == gun && hand.state == sv::SqHandState::ready;
}

bool open(Range& r, std::string& error) {
  r.map = sh::range_map(&error);
  if (r.map == nullptr) return false;
  r.r = sv::q2_runner(sv::make_q2_server({}));
  r.r.console("deathmatch 1");
  sv::MapSpec spec;
  spec.name = "range";
  spec.brushes = r.map;
  if (!r.r.start(spec, error)) return false;
  r.r.connect(0, "Ana", false, false);
  frame(r, false);
  put(r.s().players[0], {-100, 40, 24.125f});  // off both starts: a spawn on a player kills him
  r.r.connect(1, "Ben", false, false);
  return true;
}

void run(gl::Lab& lab) {
  Range r;
  std::string error;
  if (!open(r, error)) {
    lab.fail("Quake II's rules did not start on the range: " + error,
             "Run tests/shooters_edge_q2_fight_rules_test.cpp first; skill: shooter.");
    return;
  }
  r.r.console("aimfix " + lab.arg("aimfix"));
  const std::string aim = lab.arg("aim");
  const size_t comma = aim.find(',');
  if (comma == std::string::npos) {
    lab.fail("--aim=" + aim + " is not a pitch and a yaw",
             "Give it as --aim=<pitch down>,<yaw>, degrees: --aim=2.6,4.7; skill: labs");
    return;
  }
  r.aim = {std::strtof(aim.c_str(), nullptr), std::strtof(aim.c_str() + comma + 1, nullptr), 0};
  sh::RangeHost host;
  host.arm = [&r](int gun, bool body) { return arm(r, gun, body); };
  host.step = [&r](bool held, sh::RangeStep& out) { step(r, held, out); };
  host.eye = kEye;
  host.angles = r.aim;
  host.wall = sh::kRangeWall;
  host.step_time = 0.013;
  sh::labs::range_report(lab, "QUAKE II", guns_aimed(r.aim, lab.arg("aimfix") != "0"), host,
                         "Read kQ2Arms in games/shooters_edge/q2/defs/q2_arms.hpp and fire in "
                         "q2/server/q2_fight_shots.cpp; skill: shooter.");
}

const gl::LabSpec kSpec = {
    "gun-range-q2",
    gl::LabKind::sim,
    "game:shooters_edge",
    "Quake II's deathmatch weapons as its rules fire them (games/shooters_edge/q2/server)",
    "shooter",
    "Do Quake II's guns fire as many rounds, as fast, as wide and as hard as the game's own?",
    flags(),
    "",
    run};
GE_LAB(kSpec);

}  // namespace
