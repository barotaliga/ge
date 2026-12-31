// Another game's weapons, ammunition, armour and health lent by its module (classic remix's
// `cr_items rtcw` in Quake, profiles/lent_remix.hpp over classic/lent_things.hpp), on the labs'
// sample: each stands in its place in Quake's slots, a thing the module does not lend leaves
// Quake's own there, each weapon fires at the lent pace, spends and hits by the lent numbers under
// the arena's rules and Quake's own, and each item gives the lent amount up to the lent limit.
//
// ge:summary Tests lent weapons and items in Quake's slots and rules (cr_items rtcw)
// ge:keywords test lent-remix lent_remix lent-things cr_items rtcw arsenal_by_row slot-mapping
// ge:skill shooter classic testing
#include <algorithm>
#include <bit>
#include <cmath>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "bsp/read.hpp"
#include "bsp/write.hpp"
#include "check.hpp"
#include "quakec/layout.hpp"
#include "quakec/vm.hpp"
#include "shooter/pmove.hpp"
#include "shooter/server.hpp"
#include "shooters_edge/classic/lent_things.hpp"
#include "shooters_edge/classic/told_shot.hpp"
#include "shooters_edge/client/listen/listen.hpp"
#include "shooters_edge/client/remix/remix.hpp"
#include "shooters_edge/games/q1/server/commands.hpp"
#include "shooters_edge/games/q1/server/qc_server.hpp"
#include "shooters_edge/labs/lent_sample.hpp"
#include "shooters_edge/profiles/lent_remix.hpp"

namespace cl = shooters_edge::client;
namespace pf = shooters_edge::profiles;
namespace sv = shooters_edge::server;
namespace gc = ge::classic;
namespace br = ge::bsp;
namespace sh = ge::shooter;
namespace pg = ge::quakec;

namespace {

const pf::LentRemix& sample() {
  static const std::unique_ptr<pf::LentRemix> made =
      pf::lent_remix(*pf::lent_places("q1", "rtcw"), shooters_edge::labs::kLentSample);
  return *made;
}

std::vector<std::string> sample_lines() {
  cl::RemixFiles r;
  r.worn = &sample().row;
  return cl::worn_lines(r, {});
}

struct Thing {
  const char* classname;
  int spawnflags;
  sh::Vec3f at;
};
// What lies in the hall, far apart, each where a player standing on it takes it.
constexpr Thing kThings[] = {
    {"item_health", 1, {-800, -800, 24}},     {"item_health", 0, {-600, -800, 24}},
    {"item_health", 2, {-400, -800, 24}},     {"item_armor1", 0, {-200, -800, 24}},
    {"item_armor2", 0, {0, -800, 24}},        {"item_armorInv", 0, {200, -800, 24}},
    {"item_shells", 0, {400, -800, 24}},      {"item_shells", 1, {600, -800, 24}},
    {"item_rockets", 0, {800, -800, 24}},     {"item_cells", 1, {-800, 800, 24}},
    {"item_spikes", 0, {-600, 800, 24}},      {"weapon_rocketlauncher", 0, {-400, 800, 24}},
    {"weapon_lightning", 0, {-200, 800, 24}},
};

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
  for (const Thing& t : kThings) {
    br::Entity e;
    e.pairs = {{"classname", t.classname},
               {"spawnflags", std::to_string(t.spawnflags)},
               {"origin", std::to_string(static_cast<int>(t.at.x)) + " " +
                              std::to_string(static_cast<int>(t.at.y)) + " 24"}};
    w.entities.push_back(e);
  }
  std::vector<uint8_t> bytes;
  std::string error;
  auto map = std::make_shared<br::Map>();
  CHECK_MSG(br::write_brush_world(w, &bytes, &error) && br::read_bsp(bytes, map.get(), &error),
            error);
  return map;
}

// The hall with Ana and Ben in it, each put back at his place before every frame.
struct Stage {
  sv::MapSpec spec;  // kept: the server traces through its brushes
  std::unique_ptr<sv::QcServer> s;
  uint32_t sequence = 0;
  int players = 0;
  sh::Vec3f at[2] = {{-60, 0, 24}, {0, 300, 24}};
  const pg::LayoutFields& f() const { return s->q.layout->f; }
  float& num(int slot, int field) {
    return *std::bit_cast<float*>(pg::entity_field(s->q.vm, 1 + slot, field));
  }
  sh::Edict& body(int slot) { return s->sv.edicts[1 + static_cast<size_t>(slot)]; }
};

void tick(Stage& d, uint8_t buttons = 0, int impulse = 0) {
  sh::Packet packets[2];
  ++d.sequence;
  for (int c = 0; c < d.players; c++) {
    sh::set_origin(d.s->sv, 1 + c, d.at[c]);
    d.body(c).velocity = {};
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

void rest(Stage& d, int frames) {
  for (int i = 0; i < frames; i++) tick(d);
}

std::unique_ptr<Stage> stage(bool quake_rules) {
  static const pg::Progs progs = [] {
    pg::Progs out;
    std::string why;
    CHECK_MSG(cl::baseline_progs(out, why), why);
    return out;
  }();
  static const std::shared_ptr<const br::Map> map = hall();
  auto d = std::make_unique<Stage>();
  std::string error;
  sv::QcServerOptions o;
  o.loop.max_edicts = 1024;
  d->s = sv::make_qc_server(progs, o, error);
  CHECK_MSG(d->s != nullptr, error);
  if (!d->s) return nullptr;
  CHECK(sv::server_command(*d->s, "deathmatch 1"));
  if (quake_rules) CHECK(sv::server_command(*d->s, "localinfo rules q1"));
  for (const std::string& line : sample_lines()) CHECK_MSG(sv::server_command(*d->s, line), line);
  d->spec.name = "hall";
  d->spec.brushes = map;
  d->spec.entities = map->entity_text;
  CHECK_MSG(sv::load_map(*d->s, d->spec, error), error);
  sv::connect(*d->s, 0, "Ana", false, false);
  d->players = 1;
  tick(*d);  // off the one start before the next arrives
  sv::connect(*d->s, 1, "Ben", false, false);
  d->players = 2;
  rest(*d, 120);
  d->num(0, d->f().items) = static_cast<float>(static_cast<int>(d->num(0, d->f().items)) | 255);
  for (const int a :
       {d->f().ammo_shells, d->f().ammo_nails, d->f().ammo_rockets, d->f().ammo_cells})
    d->num(0, a) = 200;
  return d;
}

const gc::LentArm& arm(int slot) {
  return shooters_edge::labs::kSampleArms[static_cast<size_t>(slot - 1)];
}

int ammo_field(const Stage& d, pf::Ammo kind) {
  const int fields[] = {d.f().ammo_shells, d.f().ammo_nails, d.f().ammo_rockets, d.f().ammo_cells};
  return fields[static_cast<size_t>(kind) - 1];
}

// Takes slot `key` in hand, its clock run out.
void take(Stage& d, int key) {
  for (int i = 0; i < 20; i++) tick(d, 0, key);
  rest(d, 200);
}

const pf::WeaponRow* row_of(const pf::LentRemix& r, int slot) {
  for (const pf::WeaponRow& w : r.weapons)
    if (w.slot == slot) return &w;
  return nullptr;
}

}  // namespace

TEST(each_lent_thing_stands_in_its_place) {
  const pf::LentRemix& r = sample();
  CHECK(r.row.played == "q1" && r.row.items == "rtcw" && r.row.by_row);
  CHECK(r.weapons.size() == 8 && r.armour.size() == 3 && r.looks.size() == 7);
  for (int slot = 1; slot <= 8; slot++) {
    const pf::WeaponRow* w = row_of(r, slot);
    CHECK(w != nullptr && w->view == arm(slot).held && w->damage == arm(slot).damage);
    CHECK(r.held[static_cast<size_t>(slot - 1)] == arm(slot).held);
  }
  // The two guns of one ammunition share its limit; the first two lie on no map of Quake's.
  CHECK(row_of(r, 2)->ammo_most == 210 && row_of(r, 3)->ammo_most == 210);
  CHECK(row_of(r, 2)->pickup == "-" && row_of(r, 3)->pickup == arm(3).lies);
  CHECK(row_of(r, 8)->fire == pf::Fire::beam && row_of(r, 8)->ammo == pf::Ammo::cells);
  CHECK(pf::lent_places("q1", "q2") == nullptr && pf::lent_places("q2", "rtcw") == nullptr);
}

// A module that lends three things: Quake keeps its own in every other place.
TEST(a_thing_not_lent_leaves_the_played_games_own) {
  gc::LentThings few = shooters_edge::labs::kLentSample;
  few.arms = few.arms.subspan(2, 1);
  few.ammo = few.ammo.subspan(0, 1);
  few.armour = {};
  few.health = few.health.subspan(2, 1);
  const auto r = pf::lent_remix(*pf::lent_places("q1", "rtcw"), few);
  CHECK(r->weapons.size() == 1 && r->weapons[0].slot == 3);
  CHECK(r->armour.empty() && r->looks.size() == 2);
  CHECK(r->held[2] == few.arms[0].held && r->held[7] == gc::kQ1ArmViews[7]);
}

// The setting turns on nothing by itself, and a game whose module lends nothing leaves the played
// game as it is.
TEST(lent_things_need_a_module_that_lends) {
  CHECK(cl::lent_arsenal("q1", "q2") == nullptr);
  CHECK(cl::lent_arsenal("q1", "nothing") == nullptr);
  bool asks = false;
  for (const std::string& l : sample_lines()) asks = asks || l == "set arsenal_by_row 1";
  CHECK(asks);
}

// Held for three seconds under either rules, each weapon spends what the lent clock and cost make
// (a twentieth less for one faster than four server frames: a shot waits for a frame).
TEST(lent_weapons_fire_at_their_pace_under_both_rules) {
  for (const bool quake : {false, true}) {
    std::unique_ptr<Stage> d = stage(quake);
    if (!d) return;
    for (int slot = 2; slot <= 8; slot++) {
      take(*d, slot);
      const gc::LentArm& a = arm(slot);
      const int field = ammo_field(*d, row_of(sample(), slot)->ammo);
      d->num(0, field) = 200;
      d->body(0).health = 1000;
      d->body(1).health = 10000;
      const double began = d->s->sv.time;
      while (d->s->sv.time - began < 3 - 1e-6) tick(*d, sh::kButtonAttack);
      const double shots = static_cast<double>(200 - d->num(0, field)) / a.cost;
      const double due = 3 / static_cast<double>(a.refire_s);
      CHECK_MSG(shots >= due - std::max(1.01, due * 0.05) && shots <= due + 1.01,
                std::string(a.name) + (quake ? " (Quake's rules)" : "") + " fired " +
                    std::to_string(shots) + " times, due " + std::to_string(due));
      rest(*d, 300);
    }
  }
}

// One shot at Ben, close: the lent points, whichever the rules.
TEST(lent_weapons_hit_by_their_numbers_under_both_rules) {
  for (const bool quake : {false, true}) {
    std::unique_ptr<Stage> d = stage(quake);
    if (!d) return;
    for (int slot = 1; slot <= 8; slot++) {
      const gc::LentArm& a = arm(slot);
      if (a.shot == gc::LentShot::grenade) continue;  // a blast alone: by the way off
      d->at[1] = {0, 300, 24};
      take(*d, slot);
      d->at[1] = {-15, 0, 24};
      rest(*d, 2);
      d->num(1, d->f().armorvalue) = 0;
      d->num(1, d->f().armortype) = 0;
      d->body(0).health = 1000;
      d->body(1).health = 1000;
      tick(*d, sh::kButtonAttack);
      rest(*d, 60);
      const float took = 1000 - d->body(1).health;
      CHECK_MSG(took > a.damage - 1 && took < a.damage + 1,
                std::string(a.name) + (quake ? " (Quake's rules)" : "") + " took " +
                    std::to_string(took) + ", due " + std::to_string(a.damage));
      rest(*d, 60);
    }
  }
}

// Every hit tells the lent weapon by its own number, facing off what it struck, under both rules;
// one the lender gives no number is told as Quake's own.
TEST(lent_weapons_tell_their_own_hits_under_both_rules) {
  for (const bool quake : {false, true}) {
    std::unique_ptr<Stage> d = stage(quake);
    if (!d) return;
    const auto told = [&](int slot, float ben, gc::ShotEnd end) {
      const std::string name = gc::told_name("rtcw", end, arm(slot).told);
      d->at[1] = {-15, ben, 24};
      take(*d, slot);
      d->body(0).health = d->body(1).health = 1000;
      int found = 0, back = 0;
      for (int i = 0; i < 300; i++) {
        d->s->out.events.clear();
        tick(*d, i < 1 ? sh::kButtonAttack : 0);
        for (const sv::NetEvent& e : d->s->out.events) {
          if (gc::told_shot(e.text).end == gc::ShotEnd::none) continue;
          CHECK_MSG(e.text == name, e.text);
          found++;
          back += e.values[0] < -0.9f ? 1 : 0;
        }
      }
      CHECK_MSG(found > 0, name);
      if (ben != 0 && arm(slot).shot != gc::LentShot::grenade)  // the far wall faces back along x
        CHECK_MSG(back > 0, name + " faces another way");
    };
    told(1, 0, gc::ShotEnd::flesh);
    told(2, 0, gc::ShotEnd::flesh);
    told(2, 300, gc::ShotEnd::wall);
    told(4, 300, gc::ShotEnd::wall);
    told(6, 300, gc::ShotEnd::burst);
    told(7, 300, gc::ShotEnd::burst);
  }
}

// Each item gives the lent amount, up to the lent limit; the armours add up.
TEST(lent_items_give_their_amounts_up_to_their_limits) {
  for (const bool quake : {false, true}) {
    std::unique_ptr<Stage> d = stage(quake);
    if (!d) return;
    const std::string by = quake ? " (Quake's rules)" : "";
    const auto on = [&](size_t thing) {  // Ana stands on it, then walks off
      d->at[0] = kThings[thing].at;
      d->at[0].x += 16;
      d->at[0].y += 16;
      rest(*d, 3);
      d->at[0] = {-60, 0, 24};
      tick(*d);
    };
    const auto left = [&](size_t thing, long got, long want) {
      CHECK_MSG(got == want, std::string(kThings[thing].classname) + " left " +
                                 std::to_string(got) + ", due " + std::to_string(want) + by);
    };
    const auto health = [&](size_t thing, float had, long want) {
      d->body(0).health = had;
      on(thing);
      left(thing, std::lround(d->body(0).health), want);
    };
    health(0, 40, 52);
    health(1, 40, 62);
    health(2, 60, 100);
    const auto armour = [&](size_t thing, float had, long want) {
      d->num(0, d->f().armorvalue) = had;
      on(thing);
      left(thing, std::lround(d->num(0, d->f().armorvalue)), want);
    };
    armour(3, 0, 20);
    armour(4, 10, 80);
    armour(5, 40, 90);
    const auto box = [&](size_t thing, pf::Ammo kind, float had, long want) {
      d->num(0, ammo_field(*d, kind)) = had;
      on(thing);
      left(thing, std::lround(d->num(0, ammo_field(*d, kind))), want);
    };
    for (const pf::Ammo k : {pf::Ammo::shells, pf::Ammo::nails, pf::Ammo::rockets, pf::Ammo::cells})
      d->num(0, ammo_field(*d, k)) = 0;  // the hall's 200 is past the lent limits
    box(6, pf::Ammo::shells, 10, 42);
    box(10, pf::Ammo::nails, 200, 220);
    box(8, pf::Ammo::rockets, 1, 5);
    d->num(0, d->f().items) = 1;
    box(12, pf::Ammo::cells, 0, 25);
  }
}
