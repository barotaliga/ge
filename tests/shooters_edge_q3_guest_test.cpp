// Quake III Arena's bots as guests in another game's match (classic remix's `cr_bots q3`): the
// host's weapons asked for by the host's number keys, the host's map dressed in Quake III Arena's
// items by role, and the host's match mirrored into the guest's: its players where the host has
// them with the host's weapons in the slots that wear them, its items showing while the host's do.
// `cr_bots q3` names them, the server tells it, a dedicated server takes Quake III Arena's install
// as a rule, and the guests refuse to open without one. The brain itself needs the game's bot
// folder (the `se-q3-guest` lab plays it).
//
// ge:summary Tests Quake III Arena's bots as guests: keys, dressed entities, mirror, cr_bots
// ge:keywords q3 cr-bots guest-bots mirror q3_guest q3_dressed_entities weapon-key remix
// ge:keywords bot_guest_open remix_install
// ge:skill bots shooter
#include <map>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "bsp/read.hpp"
#include "bsp/write.hpp"
#include "check.hpp"
#include "shooter/brush_contents.hpp"
#include "shooters_edge/bots/bot_guest.hpp"
#include "shooters_edge/bots/bot_module.hpp"
#include "shooters_edge/client/remix/remix.hpp"
#include "shooters_edge/client/remix/remix_dedicated.hpp"
#include "shooters_edge/games/q3/server/q3_dressed.hpp"
#include "shooters_edge/games/q3/server/q3_game.hpp"
#include "shooters_edge/games/q3/server/q3_guest.hpp"
#include "shooters_edge/games/q3/server/q3_server.hpp"
#include "shooters_edge/games/q3/server/q3_worn_arms.hpp"
#include "shooters_edge/server/game_module.hpp"

namespace {

namespace br = ge::bsp;
namespace gc = ge::classic;
namespace sh = ge::shooter;
namespace sv = shooters_edge::server;
namespace bt = shooters_edge::bots;
namespace cl = shooters_edge::client;

#if SE_BUILT_Q1 && SE_BUILT_Q2  // Quake's and Quake II's weapons
// The brain asks for a weapon by its own slot; the host is asked by its own number key.
TEST(a_guest_asks_for_the_host_games_weapon_by_its_number_key) {
  const sv::Q3Wear* q1 = sv::q3_wear("q1");
  const sv::Q3Wear* q2 = sv::q3_wear("q2");
  CHECK(q1 != nullptr && q2 != nullptr);
  if (q1 == nullptr || q2 == nullptr) return;
  CHECK(sv::q3_guest_weapon_key(*q1, gc::kQ3Gauntlet) == 1);        // the axe
  CHECK(sv::q3_guest_weapon_key(*q1, gc::kQ3RocketLauncher) == 7);  // the rocket launcher
  CHECK(sv::q3_guest_weapon_key(*q1, gc::kQ3LightningGun) == 8);    // the thunderbolt
  CHECK(sv::q3_guest_weapon_key(*q1, gc::kQ3Bfg) == 0);             // none wears it
  CHECK(sv::q3_guest_weapon_key(*q2, gc::kQ3RocketLauncher) == 7);
  CHECK(sv::q3_guest_weapon_key(*q2, gc::kQ3Railgun) == 9);
  CHECK(sv::q3_guest_weapon_key(*q2, 0) == 0 && sv::q3_guest_weapon_key(*q2, 99) == 0);
}
#endif

// Quake's map in Quake III Arena's items by their shared roles, its teleporters' landings named
// as Quake III Arena's, lifted onto Quake III Arena's item boxes.
TEST(the_host_map_is_dressed_in_quake_iii_arenas_items_by_role) {
  const std::string text =
      "{\n\"classname\" \"worldspawn\"\n}\n"
      "{\n\"classname\" \"weapon_supernailgun\"\n\"origin\" \"0 0 24\"\n}\n"
      "{\n\"classname\" \"info_teleport_destination\"\n\"targetname\" \"t1\"\n"
      "\"origin\" \"64 0 24\"\n}\n";
  std::string out, error;
  CHECK_MSG(sv::q3_dressed_entities(text, "q1", out, error), error);
  CHECK(out.find("weapon_supernailgun") == std::string::npos);
  CHECK(out.find("weapon_") != std::string::npos);
  CHECK(out.find("misc_teleporter_dest") != std::string::npos);
  CHECK(out.find("info_teleport_destination") == std::string::npos);
  std::string bad;
  CHECK(!sv::q3_dressed_entities("{ \"classname\" ", "q1", bad, error) && !error.empty());
}

br::WorldBrush box(float x0, float y0, float z0, float x1, float y1, float z1) {
  const float lo[3] = {x0, y0, z0}, hi[3] = {x1, y1, z1};
  return br::box_brush(lo, hi, sh::kSqSolid, "world/wall");
}

br::Entity entity(std::vector<std::pair<std::string, std::string>> pairs) {
  br::Entity e;
  e.pairs = std::move(pairs);
  return e;
}

// A Quake II room: a floor, walls, two starts and a rocket launcher.
std::shared_ptr<const br::Map> room(std::string& error) {
  br::BrushWorld w;
  w.models.resize(1);
  auto& m = w.models[0];
  m.push_back(box(-512, -256, -16, 512, 256, 0));
  m.push_back(box(-512, -256, 256, 512, 256, 272));
  m.push_back(box(-528, -256, 0, -512, 256, 256));
  m.push_back(box(512, -256, 0, 528, 256, 256));
  m.push_back(box(-512, -272, 0, 512, -256, 256));
  m.push_back(box(-512, 256, 0, 512, 272, 256));
  w.entities.push_back(entity({{"classname", "info_player_deathmatch"}, {"origin", "-300 0 24"}}));
  w.entities.push_back(entity({{"classname", "info_player_deathmatch"}, {"origin", "300 0 24"}}));
  w.entities.push_back(entity({{"classname", "weapon_rocketlauncher"}, {"origin", "0 100 16"}}));
  std::vector<uint8_t> bytes;
  auto map = std::make_shared<br::Map>();
  if (!br::write_brush_world(w, &bytes, &error) || !br::read_bsp(bytes, map.get(), &error))
    return nullptr;
  return map;
}

// The host's player stands in the guest match where the host has them, with the host's health,
// and the guest's rocket launcher shows while the host's does.
TEST(the_host_match_is_mirrored_into_the_guest_match) {
  std::string error;
  const std::shared_ptr<const br::Map> map = room(error);
  CHECK_MSG(map != nullptr, error);
  const sv::GameModule* q2 = sv::game_module("q2");
  if (map == nullptr || q2 == nullptr) return;
  sv::RulesRunner host = q2->make_rules(sv::ModuleRules{});
  host.console("deathmatch 1");
  sv::MapSpec spec;
  spec.name = "room";
  spec.brushes = map;
  spec.entities = map->entity_text;
  CHECK_MSG(host.start(spec, error), error);
  host.connect(1, "Ana", false, true);
  for (int i = 0; i < 20; i++) host.frame(nullptr, 0);
  const bt::BotModule* bm = bt::bot_module_of(host);
  CHECK(bm != nullptr && bm->guest == nullptr);  // Quake II's bots are no guests of their own
  if (bm == nullptr) return;

  sv::Q3Guest guest;
  CHECK_MSG(sv::q3_guest_open(guest, spec, "q2", sv::Q3ServerOptions{}, error), error);
  if (guest.q == nullptr) return;
  sv::q3_guest_mirror(guest, host, bm->arsenal(host));
  const sh::WorldEntity& row = host->world.entities[2];
  const gc::Q3PlayerState& ps = guest.q->game.clients[1].ps;
  CHECK(guest.in[1] && !guest.in[2]);
  CHECK(ps.origin[0] == row.origin.x && ps.origin[1] == row.origin.y &&
        ps.origin[2] == row.origin.z);
  CHECK(ps.stats[gc::kQ3StatHealth] == static_cast<int32_t>(host->world.clients[1].numbers.health));
  CHECK(ps.stats[gc::kQ3StatHealth] > 0);
  CHECK(guest.items.size() == 1);
  if (guest.items.empty()) return;
  const sv::Q3Ent& item = guest.q->game.ents[guest.items[0].guest];
  CHECK((item.r.sv_flags & sv::kQ3SvNoClient) == 0 && item.r.contents != 0);

  host.drop(1);
  host.frame(nullptr, 0);
  sv::q3_guest_mirror(guest, host, bm->arsenal(host));
  CHECK(!guest.in[1]);
}

// `cr_bots q3` names Quake III Arena's bots while another game is played, the server tells every
// client, and a dedicated server takes the game's install as a rule.
TEST(cr_bots_names_quake_iii_arenas_bots_and_the_server_tells_them) {
  cl::RemixSettings s;
  s.enabled = true;
  s.bots = "q3";
  cl::RemixFiles r;
  r.state.on = true;
  r.state.other = "q3";
  r.played = "q1";
  CHECK(cl::remix_dress(r, s, "q1"));
  CHECK(r.bots == "q3");
  const std::vector<std::string> lines = cl::remix_info_lines(r);
  CHECK(lines == (std::vector<std::string>{"serverinfo cr_enabled 1", "serverinfo cr_bots q3"}));
  const std::vector<std::pair<std::string, std::string>> info = {{"cr_enabled", "1"},
                                                                 {"cr_bots", "q3"}};
  CHECK(cl::remix_told(info).bots == "q3");
  CHECK(cl::remix_parts(s) != cl::remix_parts(cl::RemixSettings{}));
  cl::RemixFiles own;
  own.state.on = true;
  CHECK(!cl::remix_dress(own, s, "q3") || own.bots.empty());  // its own bots in Quake III Arena
  CHECK(own.bots.empty());

  CHECK(cl::is_remix_rule("cr_bots"));
  CHECK(cl::is_remix_rule("fs_basedir_q3"));
  const std::map<std::string, std::string> rules = {{"fs_basedir_q3", "/games/quake3"}};
  CHECK(cl::remix_install(rules, "q3") == "/games/quake3");
  CHECK(cl::remix_install(rules, "q2").empty());
  CHECK(cl::remix_install(rules, "").empty());
}

// The guests open only where their game lends a mind and is installed; otherwise the seats keep
// the match's own bots, with a line saying why.
TEST(guest_bots_open_only_from_an_install) {
  bt::BotSeats b;
  std::string said;
  CHECK(bt::bot_guest_open(b, "", "", nullptr, said));
  CHECK(b.guest_game.empty() && !b.guest_files.read);
  CHECK(!bt::bot_guest_open(b, "q1", "/nowhere", nullptr, said));  // no guest mind of its own
  CHECK(!said.empty());
  said.clear();
  CHECK(!bt::bot_guest_open(b, "q3", "", nullptr, said));
  CHECK(said.find("installed") != std::string::npos);
  said.clear();
  CHECK(!bt::bot_guest_open(b, "q3", "/nowhere/at/all", nullptr, said));
  CHECK(!said.empty());
  CHECK(b.guest_game.empty() && !b.guest_files.read);
}

}  // namespace
