// LAB `se-remix-q3-q1-arms`: QUAKE'S WEAPONS FIRED IN QUAKE III ARENA'S SLOTS (classic remix's
// `cr_items q1` there, the server's `sv_wear q1`, q3/server/q3_worn_arms.hpp). Each slot is held
// for three seconds on Quake III Arena's server wearing them and measured: the time between its
// shots against Quake's own clock for the weapon in it. Then how its shots land, which is the
// hit set's (genres/shooter/hit_rules.hpp) and goes with the weapons: a nail past a player at
// each distance aside, beside the game's own plasma ball on the same line (Quake's box is 32
// wide, Quake III Arena's 30), and a rocket's own hit: the points it lands and the speed it
// throws him at, beside Quake III Arena's own rocket's.
//
// ge:summary Lab: Quake's weapons in Quake III Arena's slots, their clocks and their hits
// ge:keywords lab se-remix-q3-q1-arms cr_items sv_wear quake-weapons worn-arms remix-weapons
// ge:keywords period real-weapons hit-set nail-aside blow-push
// ge:skill shooter labs
// ge:test tests/shooters_edge_remix_q3_q1_arms_test.cpp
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

// Quake's names for the weapons in its slots, 1 up.
constexpr const char* kQuakeNames[] = {"",
                                       "Axe",
                                       "Shotgun",
                                       "Super Shotgun",
                                       "Nailgun",
                                       "Super Nailgun",
                                       "Grenade Launcher",
                                       "Rocket Launcher",
                                       "Lightning Gun"};

void clocks(gl::Lab& lab) {
  const sv::Q3Wear& wear = sv::kQ3WearsQuake;
  Stage d("q1");
  if (!d.ok) return lab.note("the hall did not start");
  d.at[1] = {-250, 300, 24};                           // Bo out of the line
  constexpr int kRow = 44, kLeft = 330, kScale = 400;  // pixels for 1 s between shots
  constexpr int kWidth = kLeft + kScale + 140;
  int listed = 0;
  for (int w = gc::kQ3Gauntlet; w <= gc::kQ3Bfg; ++w) listed += wear.arm[w] != nullptr;
  gl::Picture pic = gl::create_picture(kWidth, (listed + 1) * kRow + 30, kPaper);
  gl::draw_text(pic, 8, 16, "TIME BETWEEN SHOTS (s), EACH SLOT HELD 3 s", kInk);
  gl::draw_text(pic, kLeft, 34, "Quake's own clock", kOwn);
  gl::draw_text(pic, kLeft + 200, 34, "in Quake III Arena's slot", kNow);
  std::vector<std::vector<std::string>> rows;
  int matched = 0, drawn = 0;
  for (int w = gc::kQ3Gauntlet; w <= gc::kQ3Bfg; ++w) {
    const pf::WeaponRow* arm = wear.arm[w];
    if (arm == nullptr) continue;
    const std::string name = kQuakeNames[arm->slot];
    const std::string slot(gc::q3_arm(w).name);
    const double own = arm->refire;
    d.take(w);
    // The shots by the rounds going: the time from the first to the last over the gaps between.
    const int32_t had = d.g().clients[0].ps.ammo[w];
    const int32_t began = d.now();
    int32_t left = had, first = -1, last = -1;
    int shots = 0;
    while (d.now() - began < 3000) {
      d.tick(sh::kButtonAttack, w);
      const int32_t now_left = d.g().clients[0].ps.ammo[w];
      if (now_left == left) continue;
      left = now_left;
      last = d.now();
      if (shots++ == 0) first = last;
    }
    const int spent = had - left;
    const double period = shots > 1 ? (last - first) * 0.001 / (shots - 1) : 0;
    const bool same = arm->cost == 0 || (period > own - 0.06 && period < own + 0.06);
    matched += same;
    rows.push_back({slot, name, fixed(own, 2), arm->cost > 0 ? fixed(period, 2) : "not counted",
                    std::to_string(arm->cost), std::to_string(spent)});
    lab.metric(name + ".period", period, "s");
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
      gl::draw_text(pic, kLeft + len + 6, y + 9 + k * 16, s > 0 ? fixed(s, 2) : "not counted", col);
    };
    bar(0, own, kOwn);
    bar(1, period, kNow);
  }
  lab.shot({"q3-q1-arms-periods",
            "QUAKE'S WEAPONS IN QUAKE III ARENA'S SLOTS",
            "Each of Quake's eight weapons in the slot it takes on Quake III Arena's server, held "
            "for three seconds: the time between its shots by Quake's own clock, and as the "
            "server fires it (from the first shot to the last, over the gaps between them).",
            "the two bars match for every weapon that spends rounds; the axe spends none",
            {}},
           pic);
  lab.metric("weapons-at-their-own-clock", matched, "weapons");
  lab.table(
      {"Quake's weapons in Quake III Arena's slots (sv_wear q1), 3 s held",
       {"slot", "Quake's weapon", "its clock (s)", "measured (s)", "rounds a shot", "rounds spent"},
       rows});
}

// One pull of `weapon` at Bo standing `aside` of Anna's line, 200 ahead: the points he lost and
// the most speed it left him.
float pull(const char* wear, int weapon, float aside, float* pushed = nullptr) {
  Stage d(wear);
  if (!d.ok) return -1;
  d.at[1] = {-50, -250 + aside, 24};
  d.take(weapon);
  d.heal();
  d.tick(sh::kButtonAttack, weapon, 1);
  d.pushed = 0;
  d.tick(0, 0, 40);
  if (pushed != nullptr) *pushed = d.pushed;
  return d.lost();
}

void hits(gl::Lab& lab) {
  std::vector<std::vector<std::string>> aside_rows;
  for (const float aside : {13.5f, 14.5f, 15.5f, 16.5f}) {
    const float nail = pull("q1", gc::kQ3Railgun, aside);
    const float plasma = pull("", gc::kQ3PlasmaGun, aside);
    if (nail < 0 || plasma < 0) return lab.note("the hall did not start");
    aside_rows.push_back({fixed(aside, 1), fixed(nail, 0), std::string(nail > 0 ? "hit" : "miss"),
                          std::string(plasma > 0 ? "hit" : "miss")});
    lab.metric("nail.aside" + fixed(aside, 1), nail, "points");
    lab.metric("plasma.aside" + fixed(aside, 1), plasma, "points");
  }
  lab.table({"A NAIL PAST A PLAYER ON QUAKE III ARENA'S SERVER, BY HOW FAR ASIDE HE STANDS (units)",
             {"aside", "the nail's damage", "Quake's super nail (box 32 wide)",
              "the game's own plasma ball (box 30 wide)"},
             aside_rows});

  float push[2] = {0, 0};
  const float took[2] = {pull("q1", gc::kQ3RocketLauncher, 0, &push[0]),
                         pull("", gc::kQ3RocketLauncher, 0, &push[1])};
  if (took[0] < 0 || took[1] < 0) return lab.note("the hall did not start");
  constexpr int kW = 820, kH = 220, kLeft = 300;
  gl::Picture pic = gl::create_picture(kW, kH, kPaper);
  gl::draw_text(pic, 8, 16, "A ROCKET'S OWN HIT ON A PLAYER, ON QUAKE III ARENA'S SERVER", kInk);
  const char* names[2] = {"Quake's rocket (sv_wear q1)", "Quake III Arena's own rocket"};
  for (int k = 0; k < 2; k++) {
    const int y = 44 + k * 84;
    gl::draw_text(pic, 8, y + 20, names[k], kInk);
    gl::fill_rect(pic, kLeft, y, static_cast<int>(took[k] * 2), 16, kOwn);
    gl::draw_text(pic, kLeft + static_cast<int>(took[k] * 2) + 6, y + 4,
                  fixed(took[k], 0) + " points", kOwn);
    gl::fill_rect(pic, kLeft, y + 26, static_cast<int>(push[k] * 0.4f), 16, kNow);
    gl::draw_text(pic, kLeft + static_cast<int>(push[k] * 0.4f) + 6, y + 30,
                  fixed(push[k], 0) + " u/s thrown", kNow);
    lab.metric(std::string(k == 0 ? "q1" : "q3") + ".rocket.points", took[k], "points");
    lab.metric(std::string(k == 0 ? "q1" : "q3") + ".rocket.push", push[k], "u/s");
  }
  lab.shot({"q3-q1-arms-rocket",
            "A ROCKET'S OWN HIT ON QUAKE III ARENA'S SERVER, BY THE WEAPON'S HIT SET",
            "One rocket into a standing player 200 units ahead on Quake III Arena's server: the "
            "points it lands and the most speed it leaves him along its flight, as Quake's rocket "
            "and as the game's own.",
            "Quake's lands 100 to 120 and throws him at 8 a point; the game's own lands 100 and "
            "throws him at 5 a point",
            {}},
           pic);
  lab.table({"A ROCKET'S OWN HIT ON QUAKE III ARENA'S SERVER",
             {"weapon", "points", "speed thrown (u/s)"},
             {{names[0], fixed(took[0], 0), fixed(push[0], 0)},
              {names[1], fixed(took[1], 0), fixed(push[1], 0)}}});
}

void run(gl::Lab& lab) {
  clocks(lab);
  hits(lab);
}

const gl::LabSpec kSpec{
    "se-remix-q3-q1-arms",
    gl::LabKind::sim,
    "game:shooters_edge",
    "games/shooters_edge/q3/server/q3_worn_arms: Quake's weapons fired in Quake III Arena's slots",
    "shooter",
    "Does each of Quake's weapons fire in Quake III Arena's slot at its own clock, and do its "
    "shots land on a player by Quake's hit set?",
    {},
    "",
    run,
};
GE_LAB(kSpec);

}  // namespace
