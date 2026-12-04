// LAB `se-remix-q3-arms`: QUAKE III ARENA'S WEAPONS FIRED WHOLE BY QUAKE II'S RULES (classic
// remix's `cr_items q3`, q2/server/q2_arena_arms.hpp). Each of the nine is held for three seconds
// by a player on Quake II's rules wearing them (`sv_wear q3`), a target standing ahead, and
// measured: the time between its shots against the weapon's own clock, the ammunition, the damage
// the target took. Then how its shots land, which is the hit set's (genres/shooter/hit_rules.hpp)
// and goes with the weapons: a rail past a player at each distance aside (Quake III Arena's box is
// 30 wide, Quake II's 32), and a rocket's blast at each distance from him, beside Quake II's own
// rocket's on the same server.
//
// ge:summary Lab: Quake III Arena's nine weapons on Quake II's rules, their clocks and their hits
// ge:keywords lab se-remix-q3-arms cr_items sv_wear q3-arms arena-weapons remix-weapons period
// ge:keywords real-weapons hit-set blast-points rail-aside
// ge:skill shooter labs
// ge:test tests/shooters_edge_remix_q3_arms_test.cpp
#include <algorithm>
#include <memory>
#include <string>
#include <vector>

#include "brush/read.hpp"
#include "brush/write.hpp"
#include "lab/chart.hpp"
#include "lab/lab.hpp"
#include "lab/raster.hpp"
#include "shooters_edge/q2/server/q2_arena_arms.hpp"
#include "shooters_edge/q2/server/q2_combat.hpp"
#include "shooters_edge/q2/server/q2_fight.hpp"
#include "shooters_edge/q2/server/q2_fight_kit.hpp"
#include "shooters_edge/q2/server/q2_server.hpp"
#include "shooters_edge/q3/defs/q3_arms.hpp"

namespace {

namespace gl = ge::lab;
namespace sv = shooters_edge::server;
namespace br = ge::brush;
namespace sh = ge::shooter;
namespace gc = ge::classic;

constexpr double kHeld = 3.0;   // s each weapon is held
constexpr float kFull = 10000;  // the target's health, kept up each frame

// Each weapon: the item that gives it (nullptr: a spawn's) and how far the target stands.
struct Case {
  const char* item;
  float range;
};
constexpr Case kCases[9] = {
    {nullptr, 40},
    {nullptr, 200},
    {"weapon_shotgun", 200},
    {"weapon_grenadelauncher", 300},
    {"weapon_rocketlauncher", 300},
    {"weapon_chaingun", 200},
    {"weapon_railgun", 200},
    {"weapon_hyperblaster", 200},
    {"weapon_bfg", 300},
};

const gl::Rgba kPaper{246, 244, 238, 255};
const gl::Rgba kInk{30, 30, 34, 255};
const gl::Rgba kOwn{150, 82, 40, 255};
const gl::Rgba kNow{196, 128, 60, 255};

std::shared_ptr<const br::Map> hall() {
  br::BrushWorld w;
  w.models.resize(1);
  const float lo[3] = {-1024, -1024, -16}, hi[3] = {1024, 1024, 0};
  w.models[0].push_back(br::box_brush(lo, hi, sh::kSqSolid, "world/floor"));
  br::Entity start;
  start.pairs = {{"classname", "info_player_deathmatch"}, {"origin", "0 0 24"}, {"angle", "0"}};
  w.entities.push_back(start);
  std::vector<uint8_t> bytes;
  std::string error;
  auto map = std::make_shared<br::Map>();
  if (!br::write_brush_world(w, &bytes, &error) || !br::read_bsp(bytes, map.get(), &error))
    return nullptr;
  return map;
}

// Ana at `at[0]` and Ben at `at[1]`, put back before every frame.
struct Stage {
  sv::RulesRunner r;
  int players = 0;
  uint32_t sequence = 0;
  sh::Vec3f at[2] = {{-300, 0, 24}, {600, 0, 24}};
  sv::Q2Server& s() const { return *sv::q2_of(r); }
  sv::Q2Player& p(int i) const { return s().players[i]; }
};

void put(sv::Q2Player& p, sh::Vec3f at) {
  p.move.origin[0] = static_cast<int16_t>(at.x * 8);
  p.move.origin[1] = static_cast<int16_t>(at.y * 8);
  p.move.origin[2] = static_cast<int16_t>(at.z * 8);
  for (auto& v : p.move.velocity) v = 0;
  for (int16_t& v : p.move.delta_angles) v = 0;
  p.forced = false;
}

void tick(Stage& d, uint8_t buttons, int impulse = 0) {
  for (int c = 0; c < d.players; c++) put(d.p(c), d.at[c]);
  sh::Packet packets[2];
  ++d.sequence;
  for (int c = 0; c < d.players; c++) {
    packets[c].client = c;
    packets[c].sequence = d.sequence;
    sh::MoveCmd cmd;
    cmd.msec = 13;
    if (c == 0) {
      cmd.buttons = buttons;
      cmd.impulse = static_cast<uint8_t>(impulse);
    }
    packets[c].cmds[0] = packets[c].cmds[1] = packets[c].cmds[2] = cmd;
  }
  d.r.frame(packets, d.players);
}

std::unique_ptr<Stage> stage(std::string& error) {
  auto d = std::make_unique<Stage>();
  d->r = sv::q2_runner(sv::make_q2_server({}));
  d->r.console("deathmatch 1");
  d->r.console("set sv_wear q3");
  sv::MapSpec spec;
  spec.name = "hall";
  spec.brushes = hall();
  if (spec.brushes == nullptr || !d->r.start(spec, error)) return nullptr;
  d->r.connect(0, "Ana", false, false);
  d->players = 1;
  tick(*d, 0);  // off the one start before the next arrives
  d->r.connect(1, "Ben", false, false);
  d->players = 2;
  for (int i = 0; i < 160; i++) tick(*d, 0);
  return d;
}

struct Measured {
  int pulls = 0;  // the steps that fired
  double first = -1, last = -1;
  int spent = 0;
  float damage = 0;
  // The time between shots: a step that fires more than once (by the ammunition) shares it out.
  double period() const {
    if (pulls < 2) return 0;
    const double step = (last - first) / (pulls - 1);
    return spent > pulls ? step * pulls / spent : step;
  }
};

// Holds weapon `w` for kHeld s at a target `c.range` ahead.
Measured measure(const Case& c, int w, std::string& error) {
  Measured m;
  auto d = stage(error);
  if (d == nullptr) return m;
  d->at[1] = {d->at[0].x + c.range, 0, 24};
  sv::Q2Player& p = d->p(0);
  if (c.item != nullptr) sv::sq_pick_up(sv::sq_item(c.item), p.body, true, 0, 0);
  for (int a = 1; a < sv::kSqAmmoKinds; a++) p.body.ammo[a] = 200;
  for (int i = 0; i < 80; i++) tick(*d, 0, w - sv::kSqArenaFirst + 1);
  const sv::SqWeaponRow& row = sv::kSqWeapons[size_t(w)];
  if (p.hand.weapon != w) {
    error = std::string("the hand holds ") + sv::kSqWeapons[size_t(p.hand.weapon)].name + ", not " +
            row.name;
    return m;
  }
  const int had = p.body.ammo[int(row.ammo)];
  const double began = d->s().level_time;
  int64_t seen = d->s().out.events_total;
  while (d->s().level_time - began < kHeld - 1e-6) {
    d->p(1).health = kFull;
    tick(*d, sh::kButtonAttack);
    m.damage += kFull - std::max(0.0f, d->p(1).health);
    const double t = d->s().level_time - began;
    const std::vector<sv::NetEvent>& events = d->s().out.events;
    const auto fresh = static_cast<size_t>(
        std::min<int64_t>(d->s().out.events_total - seen, static_cast<int64_t>(events.size())));
    seen = d->s().out.events_total;
    bool fired = false;
    for (size_t e = events.size() - fresh; e < events.size(); e++)
      fired = fired || (events[e].kind == sv::EventKind::sound && events[e].ent == 1 &&
                        events[e].text == row.sound);
    if (!fired) continue;
    if (m.pulls++ == 0) m.first = t;
    m.last = t;
  }
  // The missiles still on their way land.
  for (int i = 0; i < 40; i++) {
    d->p(1).health = kFull;
    tick(*d, 0);
    m.damage += kFull - std::max(0.0f, d->p(1).health);
  }
  if (row.ammo != sv::SqAmmo::none) m.spent = had - p.body.ammo[int(row.ammo)];
  return m;
}

std::string fixed(double v, int places) {
  char buf[32];
  std::snprintf(buf, sizeof buf, "%.*f", places, v);
  return buf;
}

void clocks(gl::Lab& lab) {
  constexpr int kRow = 44, kLeft = 200, kScale = 400;  // pixels for 1 s between shots
  constexpr int kWidth = kLeft + kScale * 3 / 2 + 120;
  gl::Picture pic = gl::create_picture(kWidth, (9 + 1) * kRow + 30, kPaper);
  gl::draw_text(pic, 8, 16, "TIME BETWEEN SHOTS (s), EACH WEAPON HELD 3 s", kInk);
  gl::draw_text(pic, kLeft, 34, "Quake III Arena's own clock", kOwn);
  gl::draw_text(pic, kLeft + 260, 34, "fired by Quake II's rules", kNow);
  std::vector<std::vector<std::string>> rows;
  int matched = 0;
  for (int i = 0; i < 9; i++) {
    const int w = sv::kSqArenaFirst + i;
    const gc::Q3Arm& arm = gc::q3_arm(gc::kQ3Gauntlet + i);
    const double own = arm.refire_ms * 0.001;
    std::string error;
    const Measured now = measure(kCases[i], w, error);
    if (!error.empty()) lab.note(std::string(arm.name) + ": " + error);
    const bool same = now.pulls > 1 && now.period() > own - 0.011 && now.period() < own + 0.011;
    matched += same;
    rows.push_back({std::string(arm.name), fixed(own, 2), fixed(now.period(), 2),
                    std::to_string(now.pulls), std::to_string(now.spent), fixed(now.damage, 0)});
    lab.metric(std::string(arm.name) + ".period", now.period(), "s");
    lab.metric(std::string(arm.name) + ".damage", now.damage, "points");
    const int y = (i + 1) * kRow + 14;
    if (i % 2 == 0) gl::fill_rect(pic, 0, y, kWidth, kRow, {236, 233, 224, 255});
    gl::draw_text(pic, 8, y + 18, std::string(arm.name), kInk);
    const auto bar = [&](int k, double s, gl::Rgba col) {
      const int len = static_cast<int>(s * kScale);
      gl::fill_rect(pic, kLeft, y + 6 + k * 16, std::max(len, 1), 12, col);
      gl::draw_text(pic, kLeft + len + 6, y + 9 + k * 16, s > 0 ? fixed(s, 2) : "none", col);
    };
    bar(0, own, kOwn);
    bar(1, now.period(), kNow);
  }
  lab.shot({"q3-arms-periods",
            "QUAKE III ARENA'S WEAPONS ON QUAKE II'S RULES",
            "Each of Quake III Arena's nine weapons held for three seconds on Quake II's rules "
            "wearing them: the time between its shots by the weapon's own clock, and as Quake "
            "II's rules fire it.",
            "the two bars match for every weapon; the lightning gun's 0.05 s is two beams in each "
            "step of the hand",
            {}},
           pic);
  lab.metric("weapons-at-their-own-clock", matched, "weapons");
  lab.table({"Quake III Arena's weapons fired by Quake II's rules (sv_wear q3), 3 s held",
             {"weapon", "its clock (s)", "measured (s)", "steps that fired", "ammo spent",
              "damage to the target"},
             rows});
}

// How the shots land: the rail past Ben at each distance aside, and a rocket's blast at each
// distance from him, Quake III Arena's beside Quake II's own on the same server.
void hits(gl::Lab& lab) {
  std::string error;
  std::vector<std::vector<std::string>> aside_rows;
  for (const float aside : {13.5f, 14.5f, 15.5f, 16.5f}) {
    auto d = stage(error);
    if (d == nullptr) return lab.note(error);
    sv::sq_pick_up(sv::sq_item("weapon_railgun"), d->p(0).body, true, 0, 0);
    for (int i = 0; i < 80; i++) tick(*d, 0, 7);
    d->at[1] = {-100, aside, 24};
    for (int i = 0; i < 20; i++) tick(*d, 0);
    d->p(1).health = kFull;
    for (int i = 0; i < 4; i++) tick(*d, sh::kButtonAttack);
    const float took = kFull - d->p(1).health;
    // Quake II's own line past him at the same place, by its own box.
    const sv::Line own = sv::fight_line(d->s(), {-300, 0, 46}, {300, 0, 46}, 1u);
    aside_rows.push_back({fixed(aside, 1), fixed(took, 0), std::string(took > 0 ? "hit" : "miss"),
                          std::string(own.player == 1 ? "hit" : "miss")});
    lab.metric("rail.aside" + fixed(aside, 1), took, "points");
  }
  lab.table({"A RAIL PAST A PLAYER, BY HOW FAR ASIDE HE STANDS (units)",
             {"aside", "damage", "Quake III Arena's rail (box 30 wide)",
              "Quake II's own line (box 32 wide)"},
             aside_rows});

  auto d = stage(error);
  if (d == nullptr) return lab.note(error);
  d->at[1] = {0, 0, 24};
  for (int i = 0; i < 20; i++) tick(*d, 0);
  gl::LineChart chart;
  chart.spikes = false;
  chart.frame = {"A ROCKET'S BLAST ON QUAKE II'S SERVER, BY THE WEAPON'S HIT SET",
                 "damage 100, radius 120; the distance is from the side of his box",
                 "distance (u)",
                 "points taken",
                 960,
                 420};
  gl::Trace arena{"Quake III Arena's rocket (sv_wear q3)", {}, {}};
  gl::Trace own{"Quake II's own rocket", {}, {}};
  std::vector<std::vector<std::string>> blast_rows;
  for (int away = 0; away <= 130; away += 10) {
    const sh::Vec3f at{16.0f + float(away), 0, 24};
    float took[2];
    int k = 0;
    for (const sv::SqWeapon w : {sv::SqWeapon::q3_rocket_launcher, sv::SqWeapon::rocket_launcher}) {
      tick(*d, 0);
      d->p(1).health = kFull;
      sv::fight_blast(d->s(), at, 0, 100, 120, int(w));
      took[k++] = kFull - d->p(1).health;
    }
    arena.x.push_back(away), arena.y.push_back(took[0]);
    own.x.push_back(away), own.y.push_back(took[1]);
    blast_rows.push_back({std::to_string(away), fixed(took[0], 0), fixed(took[1], 0)});
    lab.metric("blast.q3.at" + std::to_string(away), took[0], "points");
    lab.metric("blast.q2.at" + std::to_string(away), took[1], "points");
  }
  chart.traces = {arena, own};
  const gl::Chart ch = gl::line_chart(chart);
  lab.shot({"q3-arms-blast",
            ch.title,
            "A blast of 100 with a radius of 120 on Quake II's server, at each distance from a "
            "player's box: fired as Quake III Arena's rocket and as Quake II's own.",
            "Quake III Arena's falls by the share of the radius left, to nothing at 120; Quake "
            "II's own takes half the distance to his middle off",
            {{"damage", "100"}, {"radius", "120"}}},
           gl::to_picture(ch.plot));
  lab.table({"A ROCKET'S BLAST BY DISTANCE FROM THE PLAYER'S BOX (points taken)",
             {"distance (u)", "Quake III Arena's rocket", "Quake II's own rocket"},
             blast_rows});
}

void run(gl::Lab& lab) {
  clocks(lab);
  hits(lab);
}

const gl::LabSpec kSpec{
    "se-remix-q3-arms",
    gl::LabKind::sim,
    "game:shooters_edge",
    "games/shooters_edge/q2/server/q2_arena_arms: Quake III Arena's weapons fired whole by Quake "
    "II's rules",
    "shooter",
    "Does each of Quake III Arena's weapons fire on Quake II's rules at its own clock, and do its "
    "shots and blasts land on a player by its own hit set?",
    {},
    "",
    run,
};
GE_LAB(kSpec);

}  // namespace
