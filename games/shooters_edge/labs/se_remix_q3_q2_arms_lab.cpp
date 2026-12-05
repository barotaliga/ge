// LAB `se-remix-q3-q2-arms`: QUAKE II'S WEAPONS FIRED IN QUAKE III ARENA'S SLOTS (classic remix's
// `cr_items q2` there, the server's `sv_wear q2`, q3/server/q3_worn_arms.hpp). Each slot is held
// for three seconds on Quake III Arena's server wearing them and measured: the time between its
// shots against Quake II's own clock for the weapon in it, and the rounds it spent (the chaingun
// winds up to three bullets a shot). Then one pull of each line and missile weapon at a player
// 200 units ahead: the points it lands and the speed it throws him at, which is the weapon's own
// knockback by Quake II's 2.5 units a second a point, beside the slot's own weapon.
//
// ge:summary Lab: Quake II's weapons in Quake III Arena's slots, their clocks, hits and pushes
// ge:keywords lab se-remix-q3-q2-arms cr_items sv_wear quake2-weapons worn-arms remix-weapons
// ge:keywords period real-weapons hit-set knockback chaingun
// ge:skill shooter labs
// ge:test tests/shooters_edge_remix_q3_q2_arms_test.cpp
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "brush/map.hpp"
#include "lab/lab.hpp"
#include "lab/raster.hpp"
#include "shooter/hit_rules.hpp"
#include "shooters_edge/profiles/arsenal.hpp"
#include "shooters_edge/q2/defs/q2_arms.hpp"
#include "shooters_edge/q3/server/q3_scenarios.hpp"
#include "shooters_edge/q3/server/q3_server.hpp"
#include "shooters_edge/q3/server/q3_worn_arms.hpp"

namespace {

namespace gl = ge::lab;
namespace gc = ge::classic;
namespace sh = ge::shooter;
namespace pf = shooters_edge::profiles;
namespace sv = shooters_edge::server;

const gl::Rgba kPaper{246, 244, 238, 255};
const gl::Rgba kInk{30, 30, 34, 255};
const gl::Rgba kOwn{150, 82, 40, 255};
const gl::Rgba kNow{196, 128, 60, 255};

sv::MapSpec hall_spec() {
  static const std::shared_ptr<sv::Q3ScenarioHall> hall = [] {
    std::string error;
    std::shared_ptr<sv::Q3ScenarioHall> made = sv::q3_scenario_hall(&error);
    return made;
  }();
  sv::MapSpec spec;
  spec.name = "hall";
  spec.entities = std::string(sv::q3_scenario_entities());
  spec.brushes = std::shared_ptr<const ge::brush::Map>(hall, &hall->map);
  return spec;
}

constexpr float kFull = 10000;

// Anna (0) and Bo (1) in the hall on a server wearing `wear`'s weapons, each put back at his
// place before every frame; Anna looks along +x with every weapon and rounds for each.
struct Stage {
  sv::RulesRunner r;
  uint32_t sequence = 0;
  sh::Vec3f at[2] = {{-250, -250, 24}, {-50, -250, 24}};
  float pushed = 0;  // the most speed along +x a frame left Bo
  bool ok = false;

  explicit Stage(const char* wear) : r(sv::q3_runner(sv::make_q3_server({}))) {
    r.console(std::string("set sv_wear \"") + wear + "\"");
    std::string error;
    ok = r.start(hall_spec(), error);
    r.connect(0, "Anna", false, false);
    r.connect(1, "Bo", false, false);
    tick(0, 0, 8);
    gc::Q3PlayerState& ps = g().clients[0].ps;
    for (int w = gc::kQ3Gauntlet; w <= gc::kQ3Bfg; ++w) {
      ps.stats[gc::kQ3StatWeapons] |= 1 << w;
      ps.ammo[w] = w == gc::kQ3Gauntlet ? -1 : 150;  // the first weapon never runs out
    }
  }
  sv::Q3Game& g() const { return sv::q3_of(r)->game; }
  int32_t now() const { return g().level.time; }
  void put(int n) {
    sv::Q3Game& game = g();
    sv::Q3Ent& e = game.ents[n];
    gc::Q3PlayerState& ps = game.clients[n].ps;
    if (n == 1) pushed = std::max(pushed, ps.velocity[0]);
    sv::q3_unlink(game.space, e);
    gc::q3_put(ps.origin, at[n]);
    ps.velocity[0] = ps.velocity[1] = ps.velocity[2] = 0;
    for (int32_t& turned : ps.delta_angles) turned = 0;  // the view is the command's own
    e.r.origin = at[n];
    sv::q3_link(game.space, e);
  }
  void heal() {
    g().ents[1].health = static_cast<int32_t>(kFull);
    g().clients[1].ps.stats[gc::kQ3StatHealth] = static_cast<int32_t>(kFull);
    g().clients[1].ps.stats[gc::kQ3StatArmor] = 0;
    g().clients[1].ps.stats[gc::kQ3StatMaxHealth] = static_cast<int32_t>(kFull);  // no decay
  }
  float lost() const { return kFull - static_cast<float>(g().ents[1].health); }
  void tick(uint8_t buttons, int weapon, int frames = 1) {
    for (int f = 0; f < frames; ++f) {
      put(0);
      put(1);
      sh::Packet packets[2];
      ++sequence;
      for (int c = 0; c < 2; ++c) {
        packets[c].client = c;
        packets[c].sequence = sequence;
        sh::MoveCmd cmd;
        cmd.msec = 13;
        if (c == 0) {
          cmd.buttons = buttons;
          cmd.impulse = static_cast<uint8_t>(weapon);
        }
        for (sh::MoveCmd& held : packets[c].cmds) held = cmd;
      }
      r.frame(packets, 2);
    }
  }
  // Anna brings `weapon` up and lets its clock run out.
  void take(int weapon) { tick(0, weapon, 120); }
  // Attack held for `ms`: the rounds of `weapon` spent.
  int hold(int weapon, int ms) {
    const int32_t had = g().clients[0].ps.ammo[weapon];
    const int32_t began = now();
    while (now() - began < ms) tick(sh::kButtonAttack, weapon);
    return had - g().clients[0].ps.ammo[weapon];
  }
};

std::string fixed(double v, int places) {
  char buf[32];
  std::snprintf(buf, sizeof buf, "%.*f", places, v);
  return buf;
}

void clocks(gl::Lab& lab) {
  const sv::Q3Wear& wear = sv::kQ3WearsQuake2;
  Stage d("q2");
  if (!d.ok) return lab.note("the hall did not start");
  d.at[1] = {-250, 300, 24};                           // Bo out of the line
  constexpr int kRow = 44, kLeft = 330, kScale = 240;  // pixels for 1 s between shots
  constexpr int kWidth = kLeft + 2 * kScale + 100;
  int listed = 0;
  for (int w = gc::kQ3Gauntlet; w <= gc::kQ3Bfg; ++w) listed += wear.arm[w] != nullptr;
  gl::Picture pic = gl::create_picture(kWidth, (listed + 1) * kRow + 30, kPaper);
  gl::draw_text(pic, 8, 16, "TIME BETWEEN SHOTS (s), EACH SLOT HELD 3 s", kInk);
  gl::draw_text(pic, kLeft, 34, "Quake II's own clock", kOwn);
  gl::draw_text(pic, kLeft + 200, 34, "in Quake III Arena's slot", kNow);
  std::vector<std::vector<std::string>> rows;
  int matched = 0, drawn = 0;
  for (int w = gc::kQ3Gauntlet; w <= gc::kQ3Bfg; ++w) {
    const pf::WeaponRow* arm = wear.arm[w];
    if (arm == nullptr) continue;
    const std::string name = gc::q2_arm(sv::q3_worn_q2_id(*arm)).name;
    const std::string slot(gc::q3_arm(w).name);
    const double own = arm->refire;
    d.take(w);
    // The shots by the fire events: the time from the first to the last over the gaps between.
    const gc::Q3PlayerState& ps = d.g().clients[0].ps;
    const int32_t had = ps.ammo[w];
    const int32_t began = d.now();
    int32_t first = -1, last = -1;
    int shots = 0;
    int32_t shot_count = d.g().clients[0].accuracy_shots;
    while (d.now() - began < 3000) {
      d.tick(sh::kButtonAttack, w);
      const int32_t count_now = d.g().clients[0].accuracy_shots;
      if (count_now == shot_count) continue;
      shot_count = count_now;
      last = d.now();
      if (shots++ == 0) first = last;
    }
    const int spent = had - ps.ammo[w];
    const double period = shots > 1 ? (last - first) * 0.001 / (shots - 1) : 0;
    const bool same = period > own - 0.06 && period < own + 0.06;
    matched += same;
    rows.push_back({slot, name, fixed(own, 2), fixed(period, 2), std::to_string(shots),
                    std::to_string(spent)});
    lab.metric(name + ".period", period, "s");
    lab.metric(name + ".rounds", spent, "rounds");
    const int y = (drawn++ + 1) * kRow + 14;
    if (drawn % 2 == 1) gl::fill_rect(pic, 0, y, kWidth, kRow, {236, 233, 224, 255});
    std::string label = name;
    label += " (in the ";
    label += slot;
    label += "'s)";
    gl::draw_text(pic, 8, y + 18, label, kInk);
    const auto bar = [&](int k, double s, gl::Rgba col) {
      const int len = static_cast<int>(s * kScale);
      gl::fill_rect(pic, kLeft, y + 6 + k * 16, std::max(len, 1), 12, col);
      gl::draw_text(pic, kLeft + len + 6, y + 9 + k * 16, fixed(s, 2), col);
    };
    bar(0, own, kOwn);
    bar(1, period, kNow);
  }
  lab.shot({"q3-q2-arms-periods",
            "QUAKE II'S WEAPONS IN QUAKE III ARENA'S SLOTS",
            "Eight of Quake II's weapons in the slot each takes on Quake III Arena's server, held "
            "for three seconds: the time between its shots by Quake II's own clock (the length "
            "of its fire run), and as the server fires it (from the first shot to the last, over "
            "the gaps between them).",
            "the two bars match for every weapon",
            {}},
           pic);
  lab.metric("weapons-at-their-own-clock", matched, "weapons");
  lab.table(
      {"Quake II's weapons in Quake III Arena's slots (sv_wear q2), 3 s held",
       {"slot", "Quake II's weapon", "its clock (s)", "measured (s)", "shots", "rounds spent"},
       rows});
}

// One pull of `weapon` at Bo 200 ahead on Anna's line: the points he lost and the most speed
// it left him.
float pull(const char* wear, int weapon, float* pushed) {
  Stage d(wear);
  if (!d.ok) return -1;
  d.take(weapon);
  d.heal();
  d.pushed = 0;
  d.tick(sh::kButtonAttack, weapon, 1);
  d.tick(0, 0, 40);
  *pushed = d.pushed;
  return d.lost();
}

void hits(gl::Lab& lab) {
  const sv::Q3Wear& wear = sv::kQ3WearsQuake2;
  const int slots[] = {gc::kQ3Gauntlet, gc::kQ3Machinegun, gc::kQ3RocketLauncher, gc::kQ3Railgun,
                       gc::kQ3PlasmaGun};
  constexpr int kRow = 84, kLeft = 330, kW = 900;
  gl::Picture pic = gl::create_picture(kW, 40 + kRow * 5, kPaper);
  gl::draw_text(pic, 8, 16, "ONE PULL AT A PLAYER 200 UNITS AHEAD: POINTS AND SPEED THROWN", kInk);
  std::vector<std::vector<std::string>> rows;
  int row = 0;
  for (const int w : slots) {
    const gc::Q2Arm& arm = gc::q2_arm(sv::q3_worn_q2_id(*wear.arm[w]));
    float push[2] = {0, 0};
    const float took[2] = {pull("q2", w, &push[0]), pull("", w, &push[1])};
    if (took[0] < 0 || took[1] < 0) return lab.note("the hall did not start");
    const std::string slot(gc::q3_arm(w).name);
    const std::string names[2] = {std::string("Quake II's ") + arm.name, "the slot's own " + slot};
    for (int k = 0; k < 2; k++) {
      const int y = 40 + row * kRow + k * 38;
      gl::draw_text(pic, 8, y + 10, names[k], kInk);
      gl::fill_rect(pic, kLeft, y, std::max(static_cast<int>(took[k] * 2), 1), 12, kOwn);
      gl::draw_text(pic, kLeft + static_cast<int>(took[k] * 2) + 6, y + 2,
                    fixed(took[k], 0) + " points", kOwn);
      gl::fill_rect(pic, kLeft, y + 16, std::max(static_cast<int>(push[k] * 0.8f), 1), 12, kNow);
      gl::draw_text(pic, kLeft + static_cast<int>(push[k] * 0.8f) + 6, y + 18,
                    fixed(push[k], 1) + " u/s thrown", kNow);
    }
    lab.metric(std::string(arm.name) + ".points", took[0], "points");
    lab.metric(std::string(arm.name) + ".push", push[0], "u/s");
    rows.push_back({slot, arm.name, std::to_string(arm.kick), fixed(took[0], 0), fixed(push[0], 1),
                    fixed(took[1], 0), fixed(push[1], 1)});
    ++row;
  }
  lab.shot({"q3-q2-arms-hits",
            "A HIT ON QUAKE III ARENA'S SERVER, BY THE WEAPON'S OWN KNOCKBACK",
            "One pull of each weapon at a standing player 200 units ahead on Quake III Arena's "
            "server: the points it lands and the most speed it leaves him along the shot, as "
            "Quake II's weapon in the slot and as the slot's own.",
            "Quake II's push is 2.5 u/s for each point of the weapon's knockback (the bolts 1, a "
            "bullet 2, the rail 200, a rocket's own hit none); the slot's own is 5 u/s a point "
            "of damage",
            {}},
           pic);
  lab.table({"ONE PULL AT A PLAYER 200 UNITS AHEAD ON QUAKE III ARENA'S SERVER",
             {"slot", "Quake II's weapon", "its knockback", "points", "thrown (u/s)",
              "the slot's own: points", "thrown (u/s)"},
             rows});
}

void run(gl::Lab& lab) {
  clocks(lab);
  hits(lab);
}

const gl::LabSpec kSpec{
    "se-remix-q3-q2-arms",
    gl::LabKind::sim,
    "game:shooters_edge",
    "games/shooters_edge/q3/server/q3_worn_arms: Quake II's weapons fired in Quake III Arena's "
    "slots",
    "shooter",
    "Does each of Quake II's weapons fire in Quake III Arena's slot at its own clock, and does a "
    "hit push by the weapon's own knockback?",
    {},
    "",
    run,
};
GE_LAB(kSpec);

}  // namespace
