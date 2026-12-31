// Quake III Arena's weapons in the classic rules (classic remix's `cr_items q3`, M65t): a slot
// whose row fires `q3_*` is Quake III Arena's weapon whole. The rows name its weapons in Quake's
// slots; the program's strings hold every sample and obituary word they need; on the server each
// weapon fires at its own clock; a rail meets a player in Quake III Arena's box (30 wide) and
// goes by one it would only meet in the rules' 32; and a rocket pushes by its hit set.
//
// ge:summary Tests Quake III Arena's weapons fired whole by the classic rules under classic remix
// ge:keywords test remix cr_items q3-arms real-weapons weapon-clock rail shot-box hit-set
// ge:keywords q3-arm-strings blow-push
// ge:skill shooter testing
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
#include "shooter/hit_rules.hpp"
#include "shooter/pmove.hpp"
#include "shooter/server.hpp"
#include "shooters_edge/client/listen/listen.hpp"
#include "shooters_edge/games/q1/server/commands.hpp"
#include "shooters_edge/games/q1/server/qc_server.hpp"
#include "shooters_edge/games/q3/defs/q3_arm_strings.hpp"
#include "shooters_edge/games/q3/defs/q3_arms.hpp"
#include "shooters_edge/profiles/arsenal.hpp"
#include "shooters_edge/profiles/remix_arsenal.hpp"

namespace cl = shooters_edge::client;
namespace pf = shooters_edge::profiles;
namespace sv = shooters_edge::server;
namespace gc = ge::classic;
namespace br = ge::bsp;
namespace sh = ge::shooter;
namespace pg = ge::quakec;

namespace {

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
  CHECK_MSG(br::write_brush_world(w, &bytes, &error) && br::read_bsp(bytes, map.get(), &error),
            error);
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

std::unique_ptr<Stage> stage() {
  static const pg::Progs progs = [] {
    pg::Progs out;
    std::string why;
    CHECK_MSG(cl::baseline_progs(out, why), why);
    return out;
  }();
  auto d = std::make_unique<Stage>();
  std::string error;
  sv::QcServerOptions o;
  o.loop.max_edicts = 1024;
  d->s = sv::make_qc_server(progs, o, error);
  CHECK_MSG(d->s != nullptr, error);
  if (!d->s) return nullptr;
  const pf::RemixArsenal* worn = pf::remix_arsenal("q1", "q3");
  CHECK(worn != nullptr);
  if (worn == nullptr) return nullptr;
  CHECK(sv::server_command(*d->s, "deathmatch 1"));
  for (const std::string& line : pf::arsenal_lines(worn->arsenal))
    CHECK_MSG(sv::server_command(*d->s, line), line);
  d->spec.name = "hall";
  d->spec.brushes = hall();
  d->spec.entities = d->spec.brushes->entity_text;
  CHECK_MSG(sv::load_map(*d->s, d->spec, error), error);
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

}  // namespace

// Each of Quake's slots holds Quake III Arena's weapon whole: its fire word, its clock, one of
// its ammunition a shot; and the pairing brings Quake III Arena's hit set.
TEST(the_classic_slots_hold_q3_weapons_whole) {
  const pf::RemixArsenal* worn = pf::remix_arsenal("q1", "q3");
  CHECK(worn != nullptr);
  if (worn == nullptr) return;
  CHECK(worn->arsenal.weapons.size() == std::size(pf::kQ1Weapons));
  for (const pf::WeaponRow& w : worn->arsenal.weapons)
    CHECK(pf::fire_is_q3(w.fire) && !pf::fire_is_q2(w.fire));
  for (int a = gc::kQ3Gauntlet; a <= gc::kQ3Bfg; a++)
    CHECK(pf::kFireWords[static_cast<int>(pf::kFireQ3First) + a - gc::kQ3Gauntlet] ==
          gc::kQ3ArmFireWords[a]);
  const pf::WeaponRow& gauntlet = worn->arsenal.weapons[0];
  CHECK(gauntlet.fire == pf::Fire::q3_gauntlet && gauntlet.cost == 0);
  const pf::WeaponRow& shotgun = worn->arsenal.weapons[2];
  CHECK(shotgun.fire == pf::Fire::q3_shotgun && shotgun.cost == 1 && shotgun.refire == 1.0f &&
        shotgun.pickup_ammo == 10);
  const pf::WeaponRow& rail = worn->arsenal.weapons[4];
  CHECK(rail.fire == pf::Fire::q3_railgun && rail.ammo == pf::Ammo::cells && rail.refire == 1.5f);
  CHECK(pf::remix_hits("q1", "q3") == &sh::kQ3Hits);
  CHECK(pf::fire_is_q2(pf::Fire::q2_bfg) && !pf::fire_is_q3(pf::Fire::q2_bfg));
}

// The rules' strings hold every sample and obituary word, once each.
TEST(the_rules_strings_hold_q3_weapons_names_once) {
  CHECK(gc::kQ3ArmStringCount > 20 && gc::kQ3ArmStringCount <= gc::q3s::kMost);
  for (const char* s : {"weapons/railgun/railgf1a.wav", "weapons/noammo.wav", "was railed by",
                        "'s rocket", gc::kQ3RailLine})
    CHECK_MSG(gc::q3_arm_string(s) >= 0, s);
  CHECK(gc::q3_arm_string("progs/player.mdl") == -1);
  for (int i = 0; i < gc::kQ3ArmStringCount; i++)
    for (int k = i + 1; k < gc::kQ3ArmStringCount; k++)
      CHECK(std::string_view(gc::kQ3ArmStrings[static_cast<size_t>(i)]) !=
            gc::kQ3ArmStrings[static_cast<size_t>(k)]);
}

// Held for three seconds, each weapon fires at its own clock: the machinegun thirty bullets, the
// shotgun three shells (never Quake's six), the rail two, the lightning gun sixty cells.
TEST(q3_weapons_fire_at_their_own_clocks_on_the_classic_rules) {
  std::unique_ptr<Stage> d = stage();
  if (!d) return;
  d->at[1] = {-300, 600, 24};  // Ben out of the line
  struct Case {
    int key;
    int ammo;
    int least, most;
  };
  const Case cases[] = {{2, d->f().ammo_shells, 30, 31}, {3, d->f().ammo_shells, 3, 3},
                        {5, d->f().ammo_cells, 2, 2},    {8, d->f().ammo_cells, 59, 61},
                        {4, d->f().ammo_nails, 30, 31},  {7, d->f().ammo_rockets, 4, 4}};
  for (const Case& c : cases) {
    take(*d, c.key);
    for (int i = 0; i < 160; i++) tick(*d, 0);  // the last weapon's clock run out
    const int spent = hold(*d, c.ammo, 3.0);
    CHECK_MSG(spent >= c.least && spent <= c.most,
              "slot " + std::to_string(c.key) + " spent " + std::to_string(spent));
  }
}

// A rail past a player 15.5 units aside goes by (Quake III Arena's box is 15 a side) where the
// rules' own 16 would stop it; at 14.5 it lands its 100.
TEST(a_q3_rail_meets_a_player_in_its_own_box_on_the_classic_rules) {
  for (const float aside : {15.5f, 14.5f}) {
    std::unique_ptr<Stage> d = stage();
    if (!d) return;
    d->at[1] = {100, aside, 24};
    take(*d, 5);
    for (int i = 0; i < 20; i++) tick(*d, 0);
    d->body(1).health = 1000;
    for (int i = 0; i < 4; i++) tick(*d, sh::kButtonAttack);
    const float took = 1000 - d->body(1).health;
    CHECK_MSG(took == (aside > 15 ? 0.0f : 100.0f),
              "aside " + std::to_string(aside) + " took " + std::to_string(took));
  }
}

// A rocket's own hit lands 100 and pushes by Quake III Arena's 5 a point (500 a second), where
// the rules' own rocket pushes 8 a point.
TEST(a_q3_rocket_pushes_by_its_hit_set_on_the_classic_rules) {
  std::unique_ptr<Stage> d = stage();
  if (!d) return;
  take(*d, 7);
  for (int i = 0; i < 20; i++) tick(*d, 0);
  d->body(1).health = 1000;
  tick(*d, sh::kButtonAttack);
  d->pushed = 0;
  for (int i = 0; i < 60; i++) tick(*d, 0);
  const float most = d->pushed;
  const float took = 1000 - d->body(1).health;
  CHECK_MSG(took == 100, "took " + std::to_string(took));
  CHECK_MSG(most > 440 && most <= 500.5f, "pushed " + std::to_string(most));
}

// Every shot tells where it ended by its own name, its weapon in it, facing off what it struck: a
// window draws a hole by the word, never by guessing whose shot it was.
TEST(q3_weapons_tell_their_own_hits_on_the_classic_rules) {
  std::unique_ptr<Stage> d = stage();
  if (!d) return;
  const auto told = [&](int key, float ben, std::string_view name) {
    d->at[1] = {100, ben, 24};
    take(*d, key);
    for (int i = 0; i < 160; i++) tick(*d, 0);
    d->body(1).health = 1000;
    int found = 0, back = 0;
    for (int i = 0; i < 160; i++) {
      d->s->out.events.clear();
      tick(*d, i < 4 ? sh::kButtonAttack : 0);
      for (const sv::NetEvent& e : d->s->out.events) {
        const gc::ToldShot shot = gc::told_shot(e.text);
        if (shot.end == gc::ShotEnd::none) continue;
        CHECK_MSG(e.text == name, e.text);
        if (e.values[0] < -0.9f) back++;
        found++;
      }
    }
    CHECK_MSG(found > 0, std::string(name));
    // The hall's far wall faces back along x; a pellet or two may meet the floor before it.
    if (ben != 0)
      CHECK_MSG(2 * back > found, std::string(name) + " facing " + std::to_string(back));
  };
  told(2, 600, "q3_wall2");
  told(2, 0, "q3_flesh2");
  told(3, 600, "q3_wall3");
  told(5, 0, "q3_flesh7");
  told(8, 0, "q3_flesh6");
  told(7, 600, "q3_burst5");
  told(4, 600, "q3_spark8");
}
