// Our own weapons, ammunition, armour and health in Quake's rules (classic remix's `cr_items se`,
// profiles/own_remix.hpp): under the arena's rules and Quake's own alike each weapon fires at our
// pace, spends and hits by our numbers, each item gives ours up to our limits, everything keeps
// the game's model names, and a server without the lines plays as it always has.
//
// ge:summary Tests cr_items se in Quake's rules: pace, damage, amounts and limits of our things
// ge:keywords test remix cr_items se own-remix own-arsenal arsenal_by_row quake-rules refire
// ge:keywords health-amount pooled-armour ammo-amount carry-limit
// ge:skill shooter testing
#include <bit>
#include <cmath>
#include <memory>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "bsp/read.hpp"
#include "bsp/write.hpp"
#include "check.hpp"
#include "quakec/layout.hpp"
#include "quakec/vm.hpp"
#include "shooter/pmove.hpp"
#include "shooter/server.hpp"
#include "shooters_edge/classic/own_arsenal.hpp"
#include "shooters_edge/classic/weapon_predict.hpp"
#include "shooters_edge/client/listen/listen.hpp"
#include "shooters_edge/client/remix/remix.hpp"
#include "shooters_edge/client/remix/remix_names.hpp"
#include "shooters_edge/games/q1/server/commands.hpp"
#include "shooters_edge/games/q1/server/qc_server.hpp"
#include "shooters_edge/profiles/own_remix.hpp"

namespace cl = shooters_edge::client;
namespace pf = shooters_edge::profiles;
namespace sv = shooters_edge::server;
namespace gc = ge::classic;
namespace br = ge::bsp;
namespace sh = ge::shooter;
namespace pg = ge::quakec;

namespace {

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

std::unique_ptr<Stage> stage(bool quake_rules, bool ours = true) {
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
  for (const std::string& line :
       ours ? pf::own_remix_lines(*pf::own_remix("q1")) : pf::arsenal_lines(pf::kQ1Arsenal))
    CHECK_MSG(sv::server_command(*d->s, line), line);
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

const gc::OwnArm& arm(int slot) { return gc::kOwnArms[static_cast<size_t>(slot - 1)]; }

int ammo_field(const Stage& d, gc::OwnAmmoKind kind) {
  switch (kind) {
    case gc::OwnAmmoKind::shells:
      return d.f().ammo_shells;
    case gc::OwnAmmoKind::nails:
      return d.f().ammo_nails;
    case gc::OwnAmmoKind::rockets:
      return d.f().ammo_rockets;
    default:
      return d.f().ammo_cells;
  }
}

// Takes slot `key` in hand, its clock run out.
void take(Stage& d, int key) {
  for (int i = 0; i < 20; i++) tick(d, 0, key);
  rest(d, 120);
}

}  // namespace

// A client's prediction beside the server: the same commands from the same start, held and let go,
// with plenty and running dry, give the same weapon and ammunition at every step.
TEST(a_client_predicts_our_weapons_as_the_server_fires_them) {
  std::unique_ptr<Stage> d = stage(true);
  if (!d) return;
  const int fields[4] = {d->f().ammo_shells, d->f().ammo_nails, d->f().ammo_rockets,
                         d->f().ammo_cells};
  for (int slot = 1; slot <= 8; slot++) {
    for (const int rounds : {100, 3}) {
      for (const int a : fields) d->num(0, a) = 100;
      take(*d, slot);
      const int field =
          arm(slot).ammo == gc::OwnAmmoKind::none ? -1 : ammo_field(*d, arm(slot).ammo);
      if (field >= 0) d->num(0, field) = static_cast<float>(rounds);
      d->body(1).health = 10000;
      gc::WeaponState s;
      s.known = true;
      s.weapon = static_cast<int>(d->num(0, d->f().weapon));
      s.clock = static_cast<float>(d->s->sv.time);
      s.attack_finished = 0;
      for (int i = 0; i < 4; i++) s.ammo[i] = static_cast<int>(d->num(0, fields[i]));
      const gc::WeaponWorld w{static_cast<int>(d->num(0, d->f().items)), "", gc::WeaponRules::own};
      int apart = 0, shots = 0;
      for (int i = 0; i < 300; i++) {
        d->body(0).health = 1000;
        const bool held = i % 130 < 100;  // 1.3 s held, 0.4 s let go
        tick(*d, held ? sh::kButtonAttack : 0);
        gc::WeaponCmd c;
        c.msec = 13;
        c.attack = held;
        gc::WeaponEvent ev[8];
        const int n = gc::weapon_command(s, c, w, ev, 8);
        for (int k = 0; k < n; k++)
          shots += ev[k].sound != gc::WeaponSound::lightning_start &&
                   ev[k].sound != gc::WeaponSound::none;
        bool same = s.weapon == static_cast<int>(d->num(0, d->f().weapon));
        for (int k = 0; k < 4; k++)
          same = same && s.ammo[k] == static_cast<int>(d->num(0, fields[k]));
        apart += !same;
      }
      const std::string at = std::to_string(slot) + " rounds " + std::to_string(rounds);
      CHECK_MSG(shots >= 3, "slot " + at);
      CHECK_MSG(apart <= 6, "slot " + at + ": apart " + std::to_string(apart) + " of 300 steps");
    }
  }
}

// Held for three seconds under either rules, each weapon spends what our clock and cost make.
TEST(our_weapons_fire_at_our_pace_under_both_rules) {
  for (const bool quake : {false, true}) {
    std::unique_ptr<Stage> d = stage(quake);
    if (!d) return;
    for (int slot = 2; slot <= 8; slot++) {
      take(*d, slot);
      const gc::OwnArm& a = arm(slot);
      const int field = ammo_field(*d, a.ammo);
      d->num(0, field) = 200;
      d->body(0).health = 1000;
      d->body(1).health = 10000;
      const double began = d->s->sv.time;
      while (d->s->sv.time - began < 3 - 1e-6) tick(*d, sh::kButtonAttack);
      const double shots = static_cast<double>(200 - d->num(0, field)) / a.cost;
      const double due = 3 / static_cast<double>(a.refire_s);
      CHECK_MSG(shots >= due - 1.01 && shots <= due + 1.01,
                std::string(a.name) + (quake ? " (Quake's rules)" : "") + " fired " +
                    std::to_string(shots) + " times, due " + std::to_string(due));
      rest(*d, 240);
    }
  }
}

// One shot at Ben, close: our points, whichever the rules.
TEST(our_weapons_hit_by_our_numbers_under_both_rules) {
  for (const bool quake : {false, true}) {
    std::unique_ptr<Stage> d = stage(quake);
    if (!d) return;
    for (int slot = 1; slot <= 8; slot++) {
      if (arm(slot).shot == gc::OwnShot::grenade) continue;  // a blast alone: by the way off
      const gc::OwnArm& a = arm(slot);
      d->at[1] = {0, 300, 24};
      take(*d, slot);
      d->at[1] = {-15, 0, 24};
      rest(*d, 2);
      d->num(1, d->f().armorvalue) = 0;
      d->num(1, d->f().armortype) = 0;
      d->body(1).health = 1000;
      tick(*d, sh::kButtonAttack);
      const float at_once = 1000 - d->body(1).health;
      if (a.shot == gc::OwnShot::edge) CHECK_MSG(at_once == 0, "the axe lands after its swing");
      rest(*d, 40);
      const float took = 1000 - d->body(1).health;
      const float full = a.damage * static_cast<float>(a.count);
      CHECK_MSG(took > full - 1 && took < full + 1,
                std::string(a.name) + (quake ? " (Quake's rules)" : "") + " took " +
                    std::to_string(took) + ", due " + std::to_string(full));
      rest(*d, 60);
    }
  }
}

// Each item gives our amount, up to our limit; the armours add up; a box stops at our most.
TEST(our_items_give_our_amounts_up_to_our_limits) {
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
    const auto health = [&] { return std::lround(d->body(0).health); };
    d->body(0).health = 50;
    on(0);
    CHECK_MSG(health() == 50 + gc::own_health("health_small")->points,
              std::to_string(health()) + by);
    on(1);
    CHECK_MSG(health() == 90, std::to_string(health()) + by);
    on(2);
    CHECK_MSG(health() == 190, std::to_string(health()) + by);
    d->num(0, d->f().armorvalue) = 0;
    const auto worn = [&] { return std::lround(d->num(0, d->f().armorvalue)); };
    on(3);
    CHECK_MSG(worn() == 50, std::to_string(worn()) + by);
    on(4);
    CHECK_MSG(worn() == 150, std::to_string(worn()) + by);
    on(5);
    CHECK_MSG(worn() == gc::kOwnArmourMost, std::to_string(worn()) + by);
    CHECK(std::abs(d->num(0, d->f().armortype) - gc::kOwnArmourShare) < 1e-6f);
    for (const gc::OwnAmmoRow& k : gc::kOwnAmmo) d->num(0, ammo_field(*d, k.kind)) = 0;
    const auto box = [&](size_t thing, gc::OwnAmmoKind kind, float had, long want) {
      d->num(0, ammo_field(*d, kind)) = had;
      on(thing);
      const long got = std::lround(d->num(0, ammo_field(*d, kind)));
      CHECK_MSG(got == want, std::string(kThings[thing].classname) + " left " +
                                 std::to_string(got) + ", due " + std::to_string(want) + by);
    };
    box(6, gc::OwnAmmoKind::shells, 10, 22);
    box(7, gc::OwnAmmoKind::shells, 50, 60);
    box(8, gc::OwnAmmoKind::rockets, 1, 6);
    box(9, gc::OwnAmmoKind::cells, 0, 24);
    box(10, gc::OwnAmmoKind::nails, 190, 200);
    d->num(0, d->f().items) = 1;
    box(11, gc::OwnAmmoKind::rockets, 2, 7);
    box(12, gc::OwnAmmoKind::cells, 0, 20);
  }
}

// Any client can join: what the server lists is the game's own, ours or not.
TEST(our_things_keep_the_games_names) {
  for (const bool quake : {false, true}) {
    std::unique_ptr<Stage> mine = stage(quake), theirs = stage(quake, false);
    if (!mine || !theirs) return;
    CHECK(mine->s->sv.num_edicts == theirs->s->sv.num_edicts);
    for (int e = 1; e < theirs->s->sv.num_edicts; e++) {
      const auto model = [&](Stage& d) {
        return std::string(pg::vm_string(d.s->q.vm, *pg::entity_field(d.s->q.vm, e, d.f().model)));
      };
      CHECK_MSG(model(*mine) == model(*theirs), model(*mine) + " for " + model(*theirs));
    }
  }
}

// The setting: ours alone needs no second game, and the rows it brings are ours; a game with no
// places for ours yet plays as itself.
TEST(cr_items_se_needs_no_second_game) {
  cl::RemixSettings s;
  s.enabled = true;
  s.items = gc::kOwnThings;
  CHECK(cl::asks_ours(s) && !cl::asks_others(s));
  cl::RemixFiles r;
  cl::remix_dress(r, s, "q1");
  CHECK(!r.state.on && r.ours == pf::own_remix("q1") && r.worn == nullptr);
  std::vector<std::string> worn = pf::own_remix_lines(*pf::own_remix("q1"));
  for (std::string& name : cl::worn_name_lines(r)) worn.push_back(std::move(name));
  CHECK(cl::worn_lines(r, {}) == worn && worn.back().starts_with("localinfo "));
  const std::vector<std::string> told = cl::remix_info_lines(r);
  const auto tells = [&](std::string_view line) {
    for (const std::string& l : told)
      if (l == line) return true;
    return false;
  };
  CHECK(tells("serverinfo cr_enabled 1") && tells("serverinfo cr_items se"));
  CHECK_MSG(cl::worn_line(r).find("Shooter's Edge's") != std::string::npos, cl::worn_line(r));
  s.monsters = "q2";
  CHECK(cl::asks_others(s));
  s.enabled = false;
  CHECK(!cl::asks_ours(s));
  cl::remix_dress(r, s, "q1");
  CHECK(r.ours == nullptr && cl::remix_info_lines(r).empty());
  CHECK(pf::own_remix("doom") == nullptr);  // rules with no place for ours
}
