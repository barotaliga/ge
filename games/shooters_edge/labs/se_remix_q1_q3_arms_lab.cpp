// LAB `se-remix-q1-q3-arms`: QUAKE III ARENA'S WEAPONS FIRED WHOLE BY QUAKE'S RULES (classic
// remix's `cr_items q3` in Quake, rules/common_q3_arms.cpp). Each of the eight slots is held for
// three seconds by a player on the classic rules wearing them, and measured: the time between its
// shots (by the ammunition spent) against the weapon's own clock. Then how its shots land, which
// is the hit set's (genres/shooter/hit_rules.hpp) and goes with the weapons: a rail past a player
// at each distance aside, beside the same line by Quake's own set (Quake III Arena's box is 30
// wide, Quake's 32), and a rocket's own hit: the points it lands and the speed
// it throws him at, beside Quake's own rocket's.
//
// ge:summary Lab: Quake III Arena's weapons on Quake's rules, their clocks and their hits
// ge:keywords lab se-remix-q1-q3-arms cr_items q3-arms arena-weapons remix-weapons period
// ge:keywords real-weapons hit-set rail-aside blow-push classic-rules
// ge:skill shooter labs
// ge:test tests/shooters_edge_remix_q1_q3_arms_test.cpp
#include <bit>
#include <cmath>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "brush/read.hpp"
#include "brush/write.hpp"
#include "lab/lab.hpp"
#include "lab/raster.hpp"
#include "progs/layout.hpp"
#include "progs/vm.hpp"
#include "shooter/hit_rules.hpp"
#include "shooter/pmove.hpp"
#include "shooter/server.hpp"
#include "shooters_edge/client/listen.hpp"
#include "shooters_edge/profiles/arsenal.hpp"
#include "shooters_edge/profiles/remix_arsenal.hpp"
#include "shooters_edge/q3/defs/q3_arms.hpp"
#include "shooters_edge/server/commands.hpp"
#include "shooters_edge/server/qc_server.hpp"

namespace {

namespace gl = ge::lab;
namespace cl = shooters_edge::client;
namespace pf = shooters_edge::profiles;
namespace sv = shooters_edge::server;
namespace gc = ge::classic;
namespace br = ge::brush;
namespace sh = ge::shooter;
namespace pg = ge::progs;

const gl::Rgba kPaper{246, 244, 238, 255};
const gl::Rgba kInk{30, 30, 34, 255};
const gl::Rgba kOwn{150, 82, 40, 255};
const gl::Rgba kNow{196, 128, 60, 255};

std::shared_ptr<const br::Map> hall() {
  br::BrushWorld w;
  w.models.resize(1);
  const auto box = [&](float x0, float y0, float z0, float x1, float y1, float z1) {
    const float lo[3] = {x0, y0, z0}, hi[3] = {x1, y1, z1};
    w.models[0].push_back(br::box_brush(lo, hi, sh::kSqSolid, "world/wall"));
  };
  box(-1024, -1024, -16, 1024, 1024, 0);
  box(1024, -1024, -16, 1040, 1024, 512);
  br::Entity world;
  world.pairs = {{"classname", "worldspawn"}};
  w.entities.push_back(world);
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

// The classic rules on the hall wearing Quake III Arena's weapons, Ana and Ben in it: each put
// back at his place before every frame.
struct Stage {
  sv::MapSpec spec;  // kept: the server traces through its brushes
  std::unique_ptr<sv::QcServer> s;
  uint32_t sequence = 0;
  int players = 0;
  float pushed = 0;  // the most of Ben's speed along +x a frame left him
  sh::Vec3f at[2] = {{-300, 0, 24}, {100, 0, 24}};
  const pg::LayoutFields& f() const { return s->q.layout->f; }
  float& num(int slot, int field) {
    return *std::bit_cast<float*>(pg::entity_field(s->q.vm, 1 + slot, field));
  }
  sh::Edict& body(int slot) { return s->sv.edicts[1 + static_cast<size_t>(slot)]; }
};

void tick(Stage& d, uint8_t buttons, int impulse = 0) {
  sh::Packet packets[2];
  ++d.sequence;
  for (int c = 0; c < d.players; c++) {
    sh::set_origin(d.s->sv, 1 + c, d.at[c]);
    sh::Vec3f& v = d.body(c).velocity;
    if (c == 1 && v.x > d.pushed) d.pushed = v.x;
    v = {};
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
  sv::qc_frame(*d.s, packets, d.players);
}

// `wear`: the game whose weapons the rules wear ("q1": their own).
std::unique_ptr<Stage> stage(const char* wear, std::string& error) {
  static pg::Progs progs;
  static const bool have = cl::baseline_progs(progs, error);
  if (!have) return nullptr;
  auto d = std::make_unique<Stage>();
  sv::QcServerOptions o;
  o.loop.max_edicts = 1024;
  d->s = sv::make_qc_server(progs, o, error);
  if (!d->s) return nullptr;
  sv::server_command(*d->s, "deathmatch 1");
  if (const pf::RemixArsenal* worn = pf::remix_arsenal("q1", wear))
    for (const std::string& line : pf::arsenal_lines(worn->arsenal))
      sv::server_command(*d->s, line);
  d->spec.name = "hall";
  d->spec.brushes = hall();
  if (d->spec.brushes == nullptr) return nullptr;
  d->spec.entities = d->spec.brushes->entity_text;
  if (!sv::load_map(*d->s, d->spec, error)) return nullptr;
  sv::connect(*d->s, 0, "Ana", false, false);
  d->players = 1;
  tick(*d, 0);  // off the one start before the next arrives
  sv::connect(*d->s, 1, "Ben", false, false);
  d->players = 2;
  for (int i = 0; i < 120; i++) tick(*d, 0);
  // Every weapon in hand's reach, and ammunition for each.
  d->num(0, d->f().items) = static_cast<float>(static_cast<int>(d->num(0, d->f().items)) | 255);
  for (const int a :
       {d->f().ammo_shells, d->f().ammo_nails, d->f().ammo_rockets, d->f().ammo_cells})
    d->num(0, a) = 150;
  return d;
}

// Ana brings slot `key` to her hand.
void take(Stage& d, int key) {
  for (int i = 0; i < 20; i++) tick(d, 0, key);
}

// Holds attack for `seconds`: the ammunition (field `ammo`) spent.
int hold(Stage& d, int ammo, double seconds) {
  const float had = d.num(0, ammo);
  const double began = d.s->sv.time;
  while (d.s->sv.time - began < seconds - 1e-6) tick(d, sh::kButtonAttack);
  return static_cast<int>(std::lround(had - d.num(0, ammo)));
}

std::string fixed(double v, int places) {
  char buf[32];
  std::snprintf(buf, sizeof buf, "%.*f", places, v);
  return buf;
}

// A slot's ammunition field on the rules' player (below 0: it spends none).
int ammo_field(const Stage& d, pf::Ammo a) {
  const pg::LayoutFields& f = d.f();
  const std::pair<pf::Ammo, int> kinds[] = {{pf::Ammo::shells, f.ammo_shells},
                                            {pf::Ammo::nails, f.ammo_nails},
                                            {pf::Ammo::rockets, f.ammo_rockets},
                                            {pf::Ammo::cells, f.ammo_cells}};
  for (const auto& [kind, field] : kinds)
    if (kind == a) return field;
  return -1;
}

void clocks(gl::Lab& lab) {
  const pf::RemixArsenal* worn = pf::remix_arsenal("q1", "q3");
  if (worn == nullptr) return lab.note("no q1/q3 arsenal");
  std::string error;
  auto d = stage("q3", error);
  if (d == nullptr) return lab.note(error);
  d->at[1] = {-300, 600, 24};  // Ben out of the line
  const size_t count = worn->arsenal.weapons.size();
  constexpr int kRow = 44, kLeft = 200, kScale = 400;  // pixels for 1 s between shots
  constexpr int kWidth = kLeft + kScale * 3 / 2 + 120;
  gl::Picture pic = gl::create_picture(kWidth, (static_cast<int>(count) + 1) * kRow + 30, kPaper);
  gl::draw_text(pic, 8, 16, "TIME BETWEEN SHOTS (s), EACH WEAPON HELD 3 s", kInk);
  gl::draw_text(pic, kLeft, 34, "Quake III Arena's own clock", kOwn);
  gl::draw_text(pic, kLeft + 260, 34, "fired by Quake's rules", kNow);
  std::vector<std::vector<std::string>> rows;
  int matched = 0, drawn = 0;
  for (size_t i = 0; i < count; i++) {
    const pf::WeaponRow& w = worn->arsenal.weapons[i];
    const int weapon =
        gc::kQ3Gauntlet + static_cast<int>(w.fire) - static_cast<int>(pf::kFireQ3First);
    const gc::Q3Arm& arm = gc::q3_arm(weapon);
    const double own = arm.refire_ms * 0.001;
    const int field = ammo_field(*d, w.ammo);
    double period = 0;
    int spent = 0;
    if (field >= 0) {
      take(*d, static_cast<int>(i) + 1);
      for (int k = 0; k < 160; k++) tick(*d, 0);  // the last weapon's clock run out
      d->num(0, field) = 150;
      spent = hold(*d, field, 3.0);
      period = spent > 0 ? 3.0 / spent : 0;
    }
    // A clock of 3 s over whole shots: within a shot of the weapon's own count.
    const double shots = 3.0 / own;
    const bool same =
        field < 0 || (spent >= std::floor(shots) - 1 && spent <= std::ceil(shots) + 1);
    matched += same;
    rows.push_back({"slot " + std::to_string(i + 1), std::string(arm.name), fixed(own, 2),
                    field < 0 ? std::string("no ammunition to count") : fixed(period, 2),
                    std::to_string(spent)});
    lab.metric(std::string(arm.name) + ".period", period, "s");
    const int y = (drawn++ + 1) * kRow + 14;
    if (i % 2 == 0) gl::fill_rect(pic, 0, y, kWidth, kRow, {236, 233, 224, 255});
    gl::draw_text(pic, 8, y + 18, std::to_string(i + 1) + " " + std::string(arm.name), kInk);
    const auto bar = [&](int k, double s, gl::Rgba col) {
      const int len = static_cast<int>(s * kScale);
      gl::fill_rect(pic, kLeft, y + 6 + k * 16, std::max(len, 1), 12, col);
      gl::draw_text(pic, kLeft + len + 6, y + 9 + k * 16, s > 0 ? fixed(s, 2) : "not counted", col);
    };
    bar(0, own, kOwn);
    bar(1, period, kNow);
  }
  lab.shot(
      {"q1-q3-arms-periods",
       "QUAKE III ARENA'S WEAPONS ON QUAKE'S RULES",
       "Each of Quake's eight slots holding Quake III Arena's weapon, held for three seconds "
       "on Quake's rules: the time between its shots by the weapon's own clock, and as the "
       "rules fire it (three seconds over the ammunition spent).",
       "the two bars match for every weapon that spends ammunition (four shots in three seconds "
       "read 0.75 for a clock of 0.8); the gauntlet spends none",
       {}},
      pic);
  lab.metric("weapons-at-their-own-clock", matched, "weapons");
  lab.table({"Quake III Arena's weapons fired by Quake's rules (cr_items q3), 3 s held",
             {"slot", "weapon", "its clock (s)", "measured (s)", "ammo spent"},
             rows});
}

// The damage one pull of slot `key` lands on Ben standing `aside` of Ana's line, 400 ahead.
float pull(const char* wear, int key, float aside, std::string& error, float* pushed = nullptr) {
  auto d = stage(wear, error);
  if (d == nullptr) return -1;
  d->at[1] = {100, aside, 24};
  take(*d, key);
  for (int i = 0; i < 20; i++) tick(*d, 0);
  d->body(1).health = 10000;
  tick(*d, sh::kButtonAttack);
  d->pushed = 0;
  for (int i = 0; i < 60; i++) tick(*d, 0);
  if (pushed != nullptr) *pushed = d->pushed;
  return 10000 - d->body(1).health;
}

void hits(gl::Lab& lab) {
  std::string error;
  std::vector<std::vector<std::string>> aside_rows;
  for (const float aside : {13.5f, 14.5f, 15.5f, 16.5f}) {
    const float rail = pull("q3", 5, aside, error);
    if (rail < 0) return lab.note(error);
    // The same line against Quake's own box about him, by Quake's set.
    const bool own = sh::shot_meets(sh::kQ1Hits, {-300, 0, 46}, {700, 0, 46},
                                    sh::shot_box(sh::kQ1Hits, {100, aside, 24}, false, 32))
                         .hit();
    aside_rows.push_back({fixed(aside, 1), fixed(rail, 0), std::string(rail > 0 ? "hit" : "miss"),
                          std::string(own ? "hit" : "miss")});
    lab.metric("rail.aside" + fixed(aside, 1), rail, "points");
  }
  lab.table({"A RAIL PAST A PLAYER ON QUAKE'S RULES, BY HOW FAR ASIDE HE STANDS (units)",
             {"aside", "the rail's damage", "Quake III Arena's rail (box 30 wide)",
              "a line by Quake's own set (box 32 wide)"},
             aside_rows});

  float push[2] = {0, 0};
  const float took[2] = {pull("q3", 7, 0, error, &push[0]), pull("q1", 7, 0, error, &push[1])};
  if (took[0] < 0 || took[1] < 0) return lab.note(error);
  constexpr int kW = 760, kH = 220, kLeft = 280;
  gl::Picture pic = gl::create_picture(kW, kH, kPaper);
  gl::draw_text(pic, 8, 16, "A ROCKET'S OWN HIT ON A PLAYER, ON QUAKE'S RULES", kInk);
  const char* names[2] = {"Quake III Arena's rocket (cr_items q3)", "Quake's own rocket"};
  for (int k = 0; k < 2; k++) {
    const int y = 44 + k * 84;
    gl::draw_text(pic, 8, y + 20, names[k], kInk);
    gl::fill_rect(pic, kLeft, y, static_cast<int>(took[k] * 2), 16, kOwn);
    gl::draw_text(pic, kLeft + static_cast<int>(took[k] * 2) + 6, y + 4,
                  fixed(took[k], 0) + " points", kOwn);
    gl::fill_rect(pic, kLeft, y + 26, static_cast<int>(push[k] * 0.4f), 16, kNow);
    gl::draw_text(pic, kLeft + static_cast<int>(push[k] * 0.4f) + 6, y + 30,
                  fixed(push[k], 0) + " u/s thrown", kNow);
    lab.metric(std::string(k == 0 ? "q3" : "q1") + ".rocket.points", took[k], "points");
    lab.metric(std::string(k == 0 ? "q3" : "q1") + ".rocket.push", push[k], "u/s");
  }
  lab.shot({"q1-q3-arms-rocket",
            "A ROCKET'S OWN HIT ON QUAKE'S RULES, BY THE WEAPON'S HIT SET",
            "One rocket into a standing player 400 units ahead on Quake's rules: the points it "
            "lands and the most speed it leaves him along its flight, as Quake III Arena's rocket "
            "and as Quake's own.",
            "Quake III Arena's lands 100 and throws him at 5 a point, 500 units a second; Quake's "
            "own lands 100 too and throws him harder",
            {}},
           pic);
  lab.table({"A ROCKET'S OWN HIT ON QUAKE'S RULES",
             {"weapon", "points", "speed thrown (u/s)"},
             {{names[0], fixed(took[0], 0), fixed(push[0], 0)},
              {names[1], fixed(took[1], 0), fixed(push[1], 0)}}});
}

void run(gl::Lab& lab) {
  clocks(lab);
  hits(lab);
}

const gl::LabSpec kSpec{
    "se-remix-q1-q3-arms",
    gl::LabKind::sim,
    "game:shooters_edge",
    "games/shooters_edge/rules/common_q3_arms: Quake III Arena's weapons fired whole by Quake's "
    "rules",
    "shooter",
    "Does each of Quake III Arena's weapons fire on Quake's rules at its own clock, and do its "
    "shots land on a player by its own hit set?",
    {},
    "",
    run,
};
GE_LAB(kSpec);

}  // namespace
