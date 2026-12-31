// Quake III Arena's armour, health, ammunition and power-ups under classic remix (`cr_items q3`,
// M93b): on Quake's rules each lies as Quake III Arena's model and gives Quake III Arena's own
// amount, its armour taken by Quake III Arena's pooled rule (one count every armour adds onto, up
// to 200, at the one share of 0.66); on Quake II's rules, which fire Quake III Arena's weapons
// whole, the rest of what lies on a map is renamed to Quake III Arena's model of the same role.
//
// ge:summary Tests Quake III Arena's armour, health, ammo and power-ups in Quake's and Quake
// ge:summary II's rules
// ge:keywords test remix cr_items q3 armour health ammo power-up pooled-armour item-look rename
// ge:skill shooter testing
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "bsp/read.hpp"
#include "bsp/write.hpp"
#include "check.hpp"
#include "quakec/layout.hpp"
#include "quakec/vm.hpp"
#include "shooter/hull.hpp"
#include "shooters_edge/client/listen/listen.hpp"
#include "shooters_edge/client/remix/remix.hpp"
#include "shooters_edge/games/q1/net/qw_game.hpp"
#include "shooters_edge/games/q1/server/qc_server.hpp"
#include "shooters_edge/games/q2/defs/q2_body.hpp"
#include "shooters_edge/games/q3/defs/q3_body.hpp"
#include "shooters_edge/games/q3/defs/q3_items.hpp"
#include "shooters_edge/profiles/arsenal.hpp"
#include "shooters_edge/profiles/remix_arsenal.hpp"
#include "vfs/pak.hpp"

namespace cl = shooters_edge::client;
namespace pf = shooters_edge::profiles;
namespace sv = shooters_edge::server;
namespace gc = ge::classic;
namespace br = ge::bsp;
namespace sh = ge::shooter;

namespace {

// The row of Quake III Arena's item table whose world model is `model`, or null.
const gc::Q3Item* q3_item_drawn_as(std::string_view model) {
  for (const gc::Q3Item& item : gc::q3_items())
    if (item.models[0] == model) return &item;
  return nullptr;
}

// A floor walled round (a Quake II map, as the remix reads it), the start with the jacket, the
// combat armour, a medium health and a box of shells on it: Quake's green and yellow armour, its
// small health and its shells once the remix has read it.
std::vector<uint8_t> hall() {
  br::BrushWorld world;
  world.models.resize(1);
  const auto box = [&](float x0, float y0, float z0, float x1, float y1, float z1) {
    const float lo[3] = {x0, y0, z0}, hi[3] = {x1, y1, z1};
    world.models[0].push_back(br::box_brush(lo, hi, sh::kSqSolid, "world/wall"));
  };
  box(-512, -512, -16, 512, 512, 0);
  box(-528, -512, -16, -512, 512, 256);
  box(512, -512, -16, 528, 512, 256);
  box(-528, 512, -16, 528, 528, 256);
  box(-528, -528, -16, 528, -512, 256);
  const auto entity = [](std::initializer_list<std::pair<std::string, std::string>> pairs) {
    br::Entity e;
    for (const auto& p : pairs) e.pairs.push_back(p);
    return e;
  };
  world.entities.push_back(
      entity({{"classname", "info_player_deathmatch"}, {"origin", "0 0 24"}, {"angle", "90"}}));
  world.entities.push_back(entity({{"classname", "item_armor_jacket"}, {"origin", "0 0 16"}}));
  world.entities.push_back(entity({{"classname", "item_armor_combat"}, {"origin", "0 0 16"}}));
  world.entities.push_back(entity({{"classname", "item_health"}, {"origin", "0 0 16"}}));
  world.entities.push_back(entity({{"classname", "ammo_shells"}, {"origin", "0 0 16"}}));
  std::vector<uint8_t> bsp;
  std::string error;
  CHECK_MSG(br::write_brush_world(world, &bsp, &error), error);
  return bsp;
}

std::vector<uint8_t> pack(const std::vector<std::pair<std::string, std::vector<uint8_t>>>& files) {
  std::vector<uint8_t> out;
  std::string error;
  CHECK_MSG(ge::vfs::write_pak(files, &out, &error), error);
  return out;
}

const ge::quakec::Progs& baseline() {
  static const ge::quakec::Progs progs = [] {
    ge::quakec::Progs out;
    std::string why;
    CHECK_MSG(cl::baseline_progs(out, why), why);
    return out;
  }();
  return progs;
}

// Quake's rules on the hall wearing Quake III Arena's things, started into `l`.
bool start(cl::Listen& l) {
  cl::RemixState state;
  state.on = true;
  state.other = "q2";  // the hall is a map of Quake II's; the things worn are Quake III Arena's
  const pf::RemixArsenal* worn = pf::remix_arsenal("q1", "q3");
  CHECK(worn != nullptr);
  if (worn == nullptr) return false;
  cl::SearchPath mine;
  cl::RemixFiles remix;
  remix.played = "q1";
  remix.state = state;
  std::string error;
  CHECK(cl::add_archive(remix.files, "pak0.pak", pack({{"maps/hall.bsp", hall()}}), error));
  std::unique_ptr<cl::LoadedMap> map = cl::load_remixed_map(mine, "hall", &remix, error);
  CHECK_MSG(map != nullptr, error);
  if (!map) return false;
  cl::ListenOptions opt = shooters_edge::net::listen_options();
  opt.arsenal = pf::arsenal_lines(worn->arsenal);
  CHECK_MSG(cl::listen_start(l, baseline(), std::move(map), opt, error), error);
  return l.server != nullptr && sv::qc_of(*l.rules) != nullptr;
}

// Entity `e`'s field `name` (the program's own, by name; 1 the player, 0 the world).
float& field(cl::Listen& l, const char* name, int e = 1) {
  sv::QcServer* qc = sv::qc_of(*l.rules);
  const ge::quakec::Def* d = ge::quakec::find_field(baseline(), name);
  CHECK_MSG(d != nullptr, name);
  return *reinterpret_cast<float*>(
      ge::quakec::entity_field(qc->q.vm, e, d != nullptr ? d->offset : 0));
}

}  // namespace

// Quake's arsenal in Quake III Arena's things: each armour, box, health and artifact lies as a
// model of Quake III Arena's item table, and every amount given is that item's own.
TEST(quakes_items_wear_quake_threes_models_and_amounts) {
  const pf::RemixArsenal* worn = pf::remix_arsenal("q1", "q3");
  CHECK(worn != nullptr);
  if (worn == nullptr) return;
  CHECK(worn->arsenal.armour.size() == 3);
  for (const pf::ArmourRow& a : worn->arsenal.armour) {
    const gc::Q3Item* item = q3_item_drawn_as(a.model);
    CHECK_MSG(item != nullptr && item->quantity == a.amount, std::string(a.model));
    CHECK(a.absorb == gc::kQ3ArmourTakes && a.most == -200 && a.lift == pf::kQ3Lift);
  }
  // A weapon floats as high over the floor as its other items do.
  for (const pf::WeaponRow& w : worn->arsenal.weapons) CHECK(w.lift == pf::kQ3Lift);
  int powers = 0;
  for (const pf::ItemLook& look : worn->arsenal.looks) {
    const gc::Q3Item* item = q3_item_drawn_as(look.model);
    CHECK_MSG(item != nullptr, std::string(look.model));
    if (item == nullptr) continue;
    if (item->kind == gc::kQ3ItemPowerup) {
      powers++;
      CHECK(look.amount == 0 && look.lift == pf::kQ3PowerLift);  // Quake's own 30 s
    } else {
      CHECK_MSG(look.amount == item->quantity, std::string(look.setting));
    }
    CHECK_MSG(item->pickup_sound == "sound/" + std::string(look.sound), std::string(look.sound));
  }
  CHECK_MSG(powers == 4, std::to_string(powers));
  // The armour row carries the pooled rule as a negative most, then the lift.
  CHECK(pf::armour_text(worn->arsenal.armour[2]) ==
        "0.66 100 0 models/powerups/armor/armor_red.md3 misc/ar2_pkup.wav -200 15");
}

// On the server the green and the yellow armour at the start pool as Quake III Arena's do (50 and
// 50 into one 100 at 0.66), the box of shells holds Quake III Arena's 50 bullets, and the small
// health gives its 25; the armour stands 15 units over the floor, its box lowered as far.
TEST(quakes_rules_take_quake_threes_armour_by_its_pooled_rule) {
  cl::Listen l;
  if (!start(l)) return;
  int lifted = 0;
  for (int e = 1; e < l.server->sv.num_edicts; e++) {
    const sh::Edict& ed = l.server->sv.edicts[size_t(e)];
    if (ed.free ||
        cl::string_field_named(l, e, "model").find("powerups/armor/") == std::string::npos)
      continue;
    lifted++;
    CHECK_MSG(ed.mins.z == -15 && ed.origin.z > 15 - 0.1f && ed.origin.z < 15 + 0.1f,
              std::to_string(ed.origin.z));
  }
  CHECK_MSG(lifted == 2, std::to_string(lifted));
  for (int i = 0; i < 120; i++) cl::listen_frame(l, {});  // spawned on the armour: taken
  CHECK_MSG(field(l, "armorvalue") == 100, std::to_string(field(l, "armorvalue")));
  CHECK(field(l, "armortype") > 0.65f && field(l, "armortype") < 0.67f);
  const float shells = field(l, "ammo_shells");  // the spawn's 25 and Quake III Arena's 50
  CHECK_MSG(shells == 75, std::to_string(shells));
  l.server->sv.edicts[1].health = 50;  // the engine's own copy, which the program reads
  for (int i = 0; i < 40; i++) cl::listen_frame(l, {});
  CHECK_MSG(l.server->sv.edicts[1].health == 75, std::to_string(l.server->sv.edicts[1].health));
}

// Quake II's rules firing Quake III Arena's weapons rename the rest of what lies on a map to Quake
// III Arena's models; Quake's rules wearing Quake II's keep Quake II's artifacts at Quake's height.
TEST(quake_twos_rules_wear_quake_threes_items_by_role) {
  const pf::RemixArms* arms = pf::remix_arms("q2", "q3");
  CHECK(arms != nullptr);
  if (arms == nullptr) return;
  CHECK(arms->looks.size() >= 14);
  for (const pf::Look& look : arms->looks) {
    CHECK_MSG(q3_item_drawn_as(look.to) != nullptr, std::string(look.to));
    CHECK(look.offset[2] == 0);  // both games measure an item from 15 units over the floor
  }
  const pf::Look* body = pf::look_of(arms->looks, "models/items/armor/body/tris.md2");
  CHECK(body != nullptr && body->to == "models/powerups/armor/armor_red.md3");
  // Quake III Arena's rules wearing Quake's weapons rename nothing.
  const pf::RemixArms* back = pf::remix_arms("q3", "q1");
  CHECK(back != nullptr && back->looks.empty());
  const pf::RemixArsenal* q2 = pf::remix_arsenal("q1", "q2");
  CHECK(q2 != nullptr);
  if (q2 == nullptr) return;
  int powers = 0;
  for (const pf::ItemLook& look : q2->arsenal.looks)
    if (std::string_view(look.setting).starts_with("arsenal_power")) {
      powers++;
      CHECK(look.lift == pf::kQ2Lift - 24);
    }
  CHECK_MSG(powers == 3, std::to_string(powers));
}
