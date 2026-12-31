// Classic remix's worn things: the classic rules wear Quake II's weapons and armour with cr_items
// and Quake II's bar shows the classic status; the classic map plays on Quake II's rules;
// cr_physics by server lines; an arsenal names its hit set; Quake II's rules wear the classic
// things; a joined server's weapon keys; a remix change waits for the next map; a remixed map's
// barrels are Quake's.
//
// ge:summary Tests classic remix's worn weapons, bars and physics between the classic games
// ge:keywords test remix worn-weapons cr_items cr_physics status-bar arsenal hit-set weapon-keys
// ge:keywords next-map
// ge:skill shooter testing

#include <algorithm>
#include <bit>
#include <cmath>
#include <memory>
#include <string>
#include <vector>
#include "bsp/read.hpp"
#include "bsp/trace.hpp"
#include "bsp/write.hpp"
#include "check.hpp"
#include "console/cvar.hpp"
#include "quakec/entity_text.hpp"
#include "quakec/layout.hpp"
#include "quakec/vm.hpp"
#include "shooter/collision_sets.hpp"
#include "shooter/settings.hpp"
#include "shooters_edge/classic/content/profile.hpp"
#include "shooters_edge/client/content/game_folder.hpp"
#include "shooters_edge/client/listen/listen.hpp"
#include "shooters_edge/client/remix/remix.hpp"
#include "shooters_edge/client/remix/remix_pictures.hpp"
#include "shooters_edge/games/q1/net/qw_game.hpp"
#include "shooters_edge/games/q1/server/qc_server.hpp"
#include "shooters_edge/games/q2/client/q2_worn_bar.hpp"
#include "shooters_edge/games/q2/defs/q2_bar_stats.hpp"
#include "shooters_edge/games/q2/defs/q2_move.hpp"
#include "shooters_edge/games/q2/server/q2_server.hpp"
#include "shooters_edge/profiles/game_profile.hpp"
#include "shooters_edge/profiles/remix.hpp"
#include "shooters_edge/profiles/remix_arsenal.hpp"
#include "shooters_edge/profiles/remix_monsters.hpp"
#include "shooters_edge/profiles/remix_sounds.hpp"
#include "vfs/pak.hpp"

namespace {

namespace cl = shooters_edge::client;

namespace pf = shooters_edge::profiles;

namespace br = ge::bsp;

namespace sh = ge::shooter;

std::vector<uint8_t> pack(const std::vector<std::pair<std::string, std::vector<uint8_t>>>& files) {
  std::vector<uint8_t> out;
  std::string error;
  CHECK_MSG(ge::vfs::write_pak(files, &out, &error), error);
  return out;
}

// Quake II's hall with its things lying about: the super shotgun, combat armour, shells and the
// large health, and the start.
std::shared_ptr<const ge::bsp::Map> things_hall() {
  br::BrushWorld world;
  world.models.resize(1);
  const float lo[3] = {-512, -512, -16}, hi[3] = {512, 512, 0};
  world.models[0].push_back(br::box_brush(lo, hi, sh::kSqSolid, "world/floor"));
  const auto entity = [](std::initializer_list<std::pair<std::string, std::string>> pairs) {
    br::Entity e;
    for (const auto& p : pairs) e.pairs.push_back(p);
    return e;
  };
  world.entities.push_back(
      entity({{"classname", "info_player_deathmatch"}, {"origin", "0 0 24"}, {"angle", "90"}}));
  world.entities.push_back(entity({{"classname", "weapon_supershotgun"}, {"origin", "100 0 16"}}));
  world.entities.push_back(entity({{"classname", "item_armor_combat"}, {"origin", "200 0 16"}}));
  world.entities.push_back(entity({{"classname", "ammo_shells"}, {"origin", "300 0 16"}}));
  world.entities.push_back(entity({{"classname", "item_health_large"}, {"origin", "400 0 16"}}));
  std::vector<uint8_t> bytes;
  std::string error;
  CHECK_MSG(br::write_brush_world(world, &bytes, &error), error);
  auto map = std::make_shared<br::Map>();
  CHECK_MSG(br::read_bsp(bytes, map.get(), &error), error);
  return map;
}

const shooters_edge::server::WorldEntity* row_at(const shooters_edge::server::RulesWorld& w,
                                                 float x) {
  for (const auto& e : w.entities)
    if (!e.free && e.modelindex > 0 && std::fabs(e.origin.x - x) < 0.5f) return &e;
  return nullptr;
}

bool listed(const std::vector<std::string>& names, std::string_view name) {
  return std::find(names.begin(), names.end(), name) != names.end();
}

}  // namespace

// Quake II's bar over the classic status (M18u4b): the classic numbers in Quake II's stats,
// each picture by Quake II's own name, and the program run into pictures where Quake II's
// own bar puts them.
TEST(q2_bar_shows_the_classic_status_while_its_weapons_are_worn) {
  namespace hud = shooters_edge::hud;
  hud::Status st;
  st.t = 10;
  st.health = 73;
  st.armour = 150;
  st.armour_class = hud::ArmourClass::medium;
  st.weapon = hud::Weapon::nailgun;
  st.ammo[size_t(hud::Ammo::nails)] = 88;
  st.picked_at[size_t(hud::Weapon::beam_gun) - 1] = 9;  // the beam weapon a second ago
  st.power_s[size_t(hud::Power::damage)] = 12.5;
  st.frags = 7;
  const auto s = cl::worn_stats(st, true);
  CHECK(cl::worn_image(s[0]) == "i_health" && s[1] == 73);
  CHECK(cl::worn_image(s[2]) == "a_bullets" && s[3] == 88);  // the nailgun wears the machinegun
  CHECK(cl::worn_image(s[4]) == "i_combatarmor" && s[5] == 150);
  CHECK(cl::worn_image(s[7]) == "w_railgun" && s[8] == 1056 + 6);
  CHECK(cl::worn_image(s[9]) == "p_quad" && s[10] == 12);
  CHECK(s[14] == 7);
  st.weapon = hud::Weapon::melee;
  st.t = 20;  // the pickup long gone
  const auto m = cl::worn_stats(st, false);
  CHECK(m[2] == 0 && m[3] == 0 && m[7] == 0 && m[14] == 0);

  cl::Q2Bar bar;
  cl::run_worn_bar(bar, st, true, 0, 640, 480);
  const auto drawn = [&](std::string_view name) {
    for (const hud::LayoutOp& op : bar.ops)
      if (op.kind == hud::LayoutOp::Kind::picture && op.name == name) return true;
    return false;
  };
  CHECK(drawn("i_health") && drawn("i_combatarmor") && drawn("p_quad") && drawn("num_7"));
  CHECK(!drawn("a_bullets"));  // nothing to fire with the melee weapon
}

// One bar: what Quake II's own rules and a borrowed bar hand in become stats by one function; a
// blow is found over rules that tell none, and what wears off by itself is no blow (M145).
TEST(a_borrowed_bar_lights_blows_and_counts_as_at_home) {
  namespace hud = shooters_edge::hud;
  hud::Status st;
  st.t = 5;
  st.health = 150;
  st.armour = 50;
  st.armour_class = hud::ArmourClass::light;
  cl::WornBlow blow;
  CHECK(blow.watch(st) == 0);  // the first look
  st.t = 5.05, st.health = 149;
  CHECK(blow.watch(st) == 0);  // the megahealth wearing off
  st.t = 5.1, st.health = 120, st.armour = 40;
  const int bits = blow.watch(st);
  CHECK(bits == 3);  // health and armour
  CHECK(cl::worn_stats(st, true, bits)[15] == 3);
  st.t = 5.3;
  CHECK(blow.watch(st) == 0);
  st.health = -250;
  CHECK(cl::worn_stats(st, true)[1] == -99);  // as Quake II's own bar stops there

  ge::classic::Q2BarSight p;  // power armour and armour worn take turns
  p.armour_pic = 3, p.armour = 70, p.power_pic = 4, p.cells = 20;
  CHECK(ge::classic::q2_bar_stats(p)[5] == 70);
  p.frame = 8;
  CHECK(ge::classic::q2_bar_stats(p)[5] == 20);
}

// Quake's map in Quake II (M18u3): its point tree's cells made brushes so the
// Quake II's rules trace it, its items Quake II's: the player stands on its floor, walks through a
// door and stops at the far wall.
TEST(the_classic_games_map_plays_on_q2_rules_with_q2_items) {
  br::Fixture f = br::sample_fixture();
  br::Entity health;
  health.pairs = {{"classname", "item_health"}, {"origin", "300 100 24"}};
  br::Entity lg;
  lg.pairs = {{"classname", "weapon_lightning"}, {"origin", "300 300 24"}};
  f.entities = {health, lg};
  std::vector<uint8_t> bytes;
  std::string error;
  CHECK_MSG(br::write_bsp(f, br::Family::v29, &bytes, &error), error);
  cl::SearchPath mine;  // Quake II's own files: no such map
  cl::RemixFiles remix;
  remix.played = "q2";
  remix.state.on = true;
  remix.state.other = "q1";
  CHECK(cl::add_archive(remix.files, "pak0.pak", pack({{"maps/halls.bsp", bytes}}), error));
  std::unique_ptr<cl::LoadedMap> map = cl::load_remixed_map(mine, "halls", &remix, error);
  CHECK_MSG(map != nullptr, error);
  if (!map) return;
  CHECK(map->from_game == "q1" && !map->program_rules && map->spec.brushes != nullptr);
  CHECK(!map->spec.brushes->brushes.empty());
  CHECK(map->spec.entities.find("weapon_railgun") != std::string::npos);
  CHECK(map->spec.entities.find("item_health_large") != std::string::npos);
  bool rail = false;
  for (const br::Entity& e : map->spec.brushes->entities)
    rail = rail || e.get("classname") == "weapon_railgun";
  CHECK(rail);  // the rules read the rewritten blocks

  static const ge::quakec::Progs progs = [] {
    ge::quakec::Progs out;
    std::string why;
    CHECK_MSG(cl::baseline_progs(out, why), why);
    return out;
  }();
  cl::Listen l;
  CHECK_MSG(cl::listen_start(l, progs, std::move(map), shooters_edge::net::listen_options(), error),
            error);
  if (l.rules == nullptr) return;
  shooters_edge::server::Q2Server* sq = shooters_edge::server::q2_of(*l.rules);
  CHECK(sq != nullptr);
  if (sq == nullptr) return;
  int shown = 0;
  for (const auto& e : sq->world.entities)
    if (!e.free && e.modelindex > 0 && size_t(e.modelindex) < sq->world.models.size()) {
      std::printf("  shown: %s at %.0f %.0f %.0f\n", sq->world.models[size_t(e.modelindex)].c_str(),
                  double(e.origin.x), double(e.origin.y), double(e.origin.z));
      ++shown;
    }
  std::printf("  %d shown\n", shown);
  const auto me = [&] { return l.server->sv.edicts[1]; };
  for (int i = 0; i < 120; i++) cl::listen_frame(l, {});
  const sh::Vec3f stood = me().origin;
  CHECK_MSG(stood.z > 23 && stood.z < 25.5f, "stood at z " + std::to_string(stood.z));
  sh::MoveCmd walk;
  walk.angles = {0, 0, 0};  // east, along +x
  walk.forward = 400;
  for (int i = 0; i < 400; i++) cl::listen_frame(l, walk);
  const sh::Vec3f at = me().origin;
  // From the start (256 192) east through the hall's door into the side room, stopped by its
  // east wall at x 864 less the box's half width.
  CHECK_MSG(at.x > 800 && at.x < 864 - 16 + 1,
            "walked to x " + std::to_string(at.x) + " y " + std::to_string(at.y));
  CHECK(std::fabs(at.z - stood.z) < 1.0f);
}

// Quake III Arena's map in Quake II (M18u14): Quake II's rules play it, though the map is of the
// family the arena's own rules take, with the arena's launcher become Quake II's.
TEST(an_arena_map_plays_on_q2_rules) {
  br::Fixture f = br::sample_fixture();
  br::Entity start;
  start.pairs = {{"classname", "info_player_deathmatch"}, {"origin", "256 192 32"}};
  br::Entity rocket;
  rocket.pairs = {{"classname", "weapon_rocketlauncher"}, {"origin", "300 300 24"}};
  f.entities = {start, rocket};
  std::vector<uint8_t> bytes;
  std::string error;
  CHECK_MSG(br::write_bsp(f, br::Family::v46, &bytes, &error), error);
  cl::RemixFiles remix;
  remix.played = "q2";
  remix.state.on = true;
  remix.state.other = "q3";
  CHECK(cl::add_archive(remix.files, "pak0.pak", pack({{"maps/yard.bsp", bytes}}), error));
  std::unique_ptr<cl::LoadedMap> map = cl::load_remixed_map({}, "yard", &remix, error);
  CHECK_MSG(map != nullptr, error);
  if (!map) return;
  CHECK(map->from_game == "q3" && map->played_by == "q2" && !map->program_rules);
  ge::quakec::Progs progs;
  CHECK_MSG(cl::baseline_progs(progs, error), error);
  cl::Listen l;
  CHECK_MSG(cl::listen_start(l, progs, std::move(map), shooters_edge::net::listen_options(), error),
            error);
  if (l.rules == nullptr) return;
  CHECK(shooters_edge::server::q2_of(*l.rules) != nullptr);
}

// The players' bodies (M18u6): `cr_physics` gives the played game's move the other game's physics
// by server lines: the classic rules' settings Quake II's run, friction, air,
// landing, the stair jump and water (each line one the settings take) and the arena's harm from a
// fall, Quake II's `sv_physics q1`.
TEST(cr_physics_sets_the_other_games_physics_by_server_lines) {
  namespace sv = shooters_edge::server;
  ge::console::Cvars cvars;
  cl::RemixSettings s;
  cl::bind_remix(cvars, &s);
  cl::RemixState state;
  state.on = true;
  CHECK(cl::worn_physics(s, state, "q1") == nullptr);
  cvars.set("cr_physics", "q2", ge::console::Source::local);
  cl::RemixFiles r;
  r.state = state;
  CHECK(cl::remix_dress(r, s, "q1") && r.physics != nullptr && !r.wearing());
  const std::vector<std::string> lines = cl::worn_lines(r, {"deathmatch 1"});
  CHECK(lines.front() == "deathmatch 1" && lines.size() == 1 + r.physics->lines.size());
  sh::ServerSettings set;
  std::string error;
  for (size_t i = 1; i < lines.size(); i++) {
    if (lines[i].starts_with("set ")) continue;  // the rules' own: `set sv_falldamage 1`
    const size_t sp = lines[i].find(' ');
    CHECK_MSG(sh::set_setting(set, lines[i].substr(0, sp), lines[i].substr(sp + 1), error), error);
  }
  CHECK(set.move.maxspeed == 300 && set.move.friction == 6);
  CHECK(set.move.air_accel == 1 && set.move.air_wish_cap == 0 && set.move.landpause);
  CHECK(set.move.swimscale == 0.5 && set.move.waterfriction == 1 && set.move.waterjump == 350);
  // Quake II's collision set under the body: its slide, its steps climbed in the air (the
  // stair's double jump, the se-remix-physics lab's stair table) and its ground check.
  CHECK(set.move.collision == &sh::q2_collision());
  CHECK(std::find(lines.begin(), lines.end(), "set sv_falldamage 1") != lines.end());
  CHECK(cl::worn_line(r).ends_with(
      "move as " + std::string(ge::classic::content::find_profile("q2")->what) + "'s."));
  // Quake II's rules take Quake's.
  cvars.set("cr_physics", "q1", ge::console::Source::local);
  cl::RemixFiles q;
  q.state = state;
  CHECK(cl::remix_dress(q, s, "q2") && q.physics != nullptr);
  sv::RulesRunner run = sv::q2_runner(sv::make_q2_server({}));
  for (const std::string& line : cl::worn_lines(q, {})) run.console(line);
  sv::MapSpec map;
  map.name = "hall";
  map.brushes = things_hall();
  CHECK_MSG(run.start(map, error), error);
  CHECK(sv::q2_of(run)->worn_feel == &shooters_edge::profiles::kQ1Feel);
  CHECK(!shooters_edge::profiles::kQ1Feel.air_step);  // no stair's double jump
  CHECK(sv::q2_of(run)->tracer->rules() == sh::q1_collision().trace_rules);
}

// A body needs none of its game's content, so `cr_physics` names Quake III Arena's too (M65k):
// Quake's rules take it by settings and `pm_collision 3`, Quake II's by `sv_physics q3`, each
// with the collision set and the trace's rules that go with it, and the line a player reads names
// the game.
TEST(cr_physics_names_a_game_whose_content_is_not_loaded) {
  namespace sv = shooters_edge::server;
  namespace pr = shooters_edge::profiles;
  ge::console::Cvars cvars;
  cl::RemixSettings s;
  cl::bind_remix(cvars, &s);
  cl::RemixState state;
  state.on = true;
  cvars.set("cr_physics", "q3", ge::console::Source::local);
  cl::RemixFiles r;
  r.state = state;
  CHECK(cl::remix_dress(r, s, "q1") && r.physics != nullptr);
  CHECK(cl::worn_line(r).ends_with("move as Quake III Arena's."));
  sh::ServerSettings set;
  std::string error;
  for (const std::string_view line : r.physics->lines) {
    if (line.starts_with("set ")) continue;
    const size_t sp = line.find(' ');
    CHECK_MSG(sh::set_setting(set, line.substr(0, sp), line.substr(sp + 1), error), error);
  }
  CHECK(set.move.maxspeed == 320 && set.move.friction == 6 && !set.move.landpause);
  CHECK(set.move.air_accel == 1 && set.move.air_wish_cap == 0);
  CHECK(set.move.collision == &sh::q3_collision());
  // Quake II's rules.
  cl::RemixFiles q;
  q.state = state;
  CHECK(cl::remix_dress(q, s, "q2") && q.physics != nullptr);
  sv::RulesRunner run = sv::q2_runner(sv::make_q2_server({}));
  for (const std::string& line : cl::worn_lines(q, {})) run.console(line);
  sv::MapSpec map;
  map.name = "hall";
  map.brushes = things_hall();
  CHECK_MSG(run.start(map, error), error);
  CHECK(sv::q2_of(run)->worn_feel == &pr::kQ3FeelOnQ2);
  CHECK(sv::q2_of(run)->tracer->rules() == sh::q3_collision().trace_rules);
  const pr::MoveFeel told = sv::q2_move_feel(*sv::q2_of(run));
  CHECK(told.collision == 3 && told.max_speed == 320 && !told.land_pause);
  // Every pairing of two games has a row, and no game one with itself.
  for (const std::string_view a : {"q1", "q2", "q3", "rtcw"})
    for (const std::string_view b : {"q1", "q2", "q3", "rtcw"})
      CHECK((pr::remix_physics(a, b) != nullptr) == (a != b));
  CHECK(pr::q3_physics_as("q1")->collision == 1 && pr::q3_physics_as("q2")->collision == 2);
}

// Return to Castle Wolfenstein's move and boxes under each older game's rules: 256 a second, the
// ground's grip and the whole wish in the air, and a jump that makes the next one wait.
TEST(the_older_games_players_move_and_stand_as_return_to_castle_wolfensteins) {
  namespace sv = shooters_edge::server;
  namespace pr = shooters_edge::profiles;
  ge::console::Cvars cvars;
  cl::RemixSettings s;
  cl::bind_remix(cvars, &s);
  cvars.set("cr_physics", "rtcw", ge::console::Source::local);
  cvars.set("cr_player_collision", "rtcw", ge::console::Source::local);
  cl::RemixFiles r;
  r.state.on = true;
  CHECK(cl::remix_dress(r, s, "q1") && r.physics != nullptr && r.body == "rtcw");
  sh::ServerSettings set;
  std::string error;
  for (const std::string_view line : r.physics->lines) {
    if (line.starts_with("set ")) continue;
    const size_t sp = line.find(' ');
    CHECK_MSG(sh::set_setting(set, line.substr(0, sp), line.substr(sp + 1), error), error);
  }
  CHECK(set.move.maxspeed == 256 && set.move.friction == 6);
  CHECK(set.move.collision == &sh::q3_collision());
  cl::RemixFiles q;
  q.state.on = true;
  CHECK(cl::remix_dress(q, s, "q2") && q.physics != nullptr);
  sv::RulesRunner run = sv::q2_runner(sv::make_q2_server({}));
  for (const std::string& line : cl::worn_lines(q, {})) run.console(line);
  sv::MapSpec map;
  map.name = "hall";
  map.brushes = things_hall();
  CHECK_MSG(run.start(map, error), error);
  CHECK(sv::q2_of(run)->worn_feel == &pr::kRtcwFeelOnQ2);
  CHECK(sv::q2_move_feel(*sv::q2_of(run)).max_speed == 256);
  CHECK(pr::q3_physics_as("rtcw")->collision == 3);
}

// The weapons bring their game's hit set wherever they are fired whole in another game's rules
// (Quake II's in Quake's, Quake's in Quake II's, Quake III Arena's in Quake's, Quake's and Quake
// II's in Quake III Arena's); a game's own weapons hit by the played game's.
TEST(an_arsenal_names_the_hit_set_its_weapons_bring) {
  namespace pr = shooters_edge::profiles;
  namespace sh = ge::shooter;
  CHECK(pr::remix_hits("q1", "q2") == &sh::kQ2Hits && pr::remix_hits("q2", "q1") == &sh::kQ1Hits);
  for (const std::string_view game : {"q1", "q2", "q3"})
    CHECK(pr::remix_hits(game, game) == sh::hit_set(game));
  CHECK(pr::remix_hits("q1", "q3") == &sh::kQ3Hits && pr::remix_hits("q3", "q2") == &sh::kQ2Hits);
  CHECK(pr::remix_hits("doom", "doom") == nullptr);
}

// Quake II's rules in Quake's things (M18u4c): `cr_items q1` in Quake II sets the
// server's `sv_wear`, which renames each model and sound as the players are told it; an item lies
// where Quake stands it (on the floor, a box from its corner), the armour by its skin,
// a box never turning; the hand's frames fall on the classic model's rest and firing frames.
TEST(q2_rules_wear_the_classic_games_things_with_cr_items) {
  namespace sv = shooters_edge::server;
  ge::console::Cvars cvars;
  cl::RemixSettings s;
  cl::bind_remix(cvars, &s);
  cl::RemixState state;
  state.on = true;
  state.other = "q1";
  cvars.set("cr_items", "q1", ge::console::Source::local);
  cl::RemixFiles r;
  r.looks = cl::worn_looks(s, state, "q2");
  CHECK(r.looks != nullptr && r.wearing());
  CHECK(cl::worn_arsenal(s, state, "q2") == nullptr);  // no arsenal: the rules name in code
  const std::vector<std::string> lines = cl::worn_lines(r, {"set deathmatch 1"});
  CHECK(lines.size() == 2 && lines[1] == "set sv_wear \"q1\"");
  CHECK(cl::worn_line(r).starts_with("The weapons and armour are "));

  const auto start = [&](bool wear) {
    sv::RulesRunner run = sv::q2_runner(sv::make_q2_server({}));
    if (wear)
      for (const std::string& line : lines) run.console(line);
    sv::MapSpec map;
    map.name = "hall";
    map.brushes = things_hall();
    std::string error;
    CHECK_MSG(run.start(map, error), error);
    return run;
  };
  const sv::RulesRunner own = start(false);
  const sv::RulesWorld& o = sv::q2_of(own)->world;
  CHECK(listed(o.models, "models/weapons/g_shotg2/tris.md2"));
  CHECK(listed(o.sounds, "weapons/sshotf1b.wav"));
  const sv::RulesRunner worn = start(true);
  const sv::RulesWorld& w = sv::q2_of(worn)->world;
  for (const char* name : {"progs/g_shot.mdl", "progs/armor.mdl", "maps/b_shell0.bsp",
                           "maps/b_bh25.bsp", "progs/v_shot2.mdl", "progs/missile.mdl"})
    CHECK_MSG(listed(w.models, name), name);
  CHECK(!listed(w.models, "models/weapons/g_shotg2/tris.md2"));
  CHECK(listed(w.sounds, "weapons/shotgn2.wav") && !listed(w.sounds, "weapons/sshotf1b.wav"));
  CHECK(listed(w.models, "players/male/tris.md2"));  // the player stays Quake II's

  // Each item's row: the same place, less Quake II's lift; the boxes from their corner.
  const sv::WorldEntity* gun = row_at(w, 100);
  const sv::WorldEntity* armour = row_at(w, 200);
  const sv::WorldEntity* shells = row_at(w, 300 - 16);
  const sv::WorldEntity* health = row_at(w, 400 - 16);
  const sv::WorldEntity* own_gun = row_at(o, 100);
  CHECK(gun != nullptr && armour != nullptr && shells != nullptr && health != nullptr &&
        own_gun != nullptr);
  if (gun == nullptr || armour == nullptr || shells == nullptr || health == nullptr ||
      own_gun == nullptr)
    return;
  CHECK(w.models[size_t(gun->modelindex)] == "progs/g_shot.mdl");
  CHECK(gun->origin.z == own_gun->origin.z - float(pf::kQ2Lift));
  CHECK(gun->turns);
  CHECK(w.models[size_t(armour->modelindex)] == "progs/armor.mdl" && armour->skin == 1);
  CHECK(w.models[size_t(shells->modelindex)] == "maps/b_shell0.bsp" && !shells->turns);
  CHECK(shells->origin.y == -16);
  CHECK(w.models[size_t(health->modelindex)] == "maps/b_bh25.bsp");
}

// The classic status bar over Quake II's player while it wears Quake's things
// (M18u4d): each weapon as the classic gun it wears, the counters by the gun in hand, the armour
// by class, a power-up's seconds and the frags.
TEST(the_classic_bar_shows_q2_player_in_the_classic_things) {
  namespace sv = shooters_edge::server;
  namespace hud = shooters_edge::hud;
  sv::RulesRunner run = sv::q2_runner(sv::make_q2_server({}));
  run.console("set sv_wear q1");
  sv::MapSpec map;
  map.name = "hall";
  map.brushes = things_hall();
  std::string error;
  CHECK_MSG(run.start(map, error), error);
  run.connect(0, "Ana", false, false);
  sv::Q2Server& sq = *sv::q2_of(run);
  sv::Q2Player& p = sq.players[0];
  p.body.ammo[int(sv::SqAmmo::shells)] = 20;
  p.body.ammo[int(sv::SqAmmo::bullets)] = 50;
  p.body.ammo[int(sv::SqAmmo::slugs)] = 7;
  p.body.ammo[int(sv::SqAmmo::cells)] = 90;
  p.body.armour = sv::SqArmour::combat;
  p.body.armour_count = 50;
  p.body.counts[sv::sq_item("weapon_railgun")] = 1;
  p.hand.weapon = 8;  // the railgun: the beam, its slugs in the cells' counter
  p.quad_until = sq.level_time + 12.5;
  const hud::Status s = cl::worn_status(sq, 1);
  CHECK(s.weapon == hud::Weapon::beam_gun);
  CHECK(s.has(hud::Weapon::beam_gun) && s.has(hud::Weapon::shotgun));  // the blaster's
  CHECK(s.ammo_for(hud::Weapon::beam_gun) == 7);
  CHECK(s.ammo[0] == 20 && s.ammo[1] == 50);
  CHECK(s.armour == 50 && s.armour_class == hud::ArmourClass::medium);
  CHECK(s.powered(hud::Power::damage) && s.power_s[size_t(hud::Power::damage)] > 12);
}

TEST(a_joined_q2_server_s_status_carries_its_own_weapon_keys) {
  namespace hud = shooters_edge::hud;
  cl::DemoState st;
  st.models = {"", "maps/q2dm1.bsp", "models/weapons/v_rail/tris.md2"};
  st.stats[cl::kStatWeapon] = 2;  // the railgun's view model in hand
  st.stats[cl::kStatHealth] = 80;
  // No inventory yet: every weapon taken as carried and ready (the server refuses the rest).
  hud::Status s = cl::q2_joined_status(st, 1);
  CHECK(s.keyed.set && s.keyed.in_hand == 9);  // the railgun is weapon 8, its key 9
  CHECK(s.keyed.carried == 0xFFEu && s.keyed.ready == 0xFFEu);
  CHECK(s.health == 80);
  // The inventory the server sent: the blaster, the railgun and its 5 slugs, a shotgun with none.
  st.item_names = {"", "Blaster", "Shotgun", "Railgun", "Shells", "Slugs"};
  st.inventory = {0, 1, 1, 1, 0, 5};
  s = cl::q2_joined_status(st, 1);
  CHECK(s.keyed.carried == ((1u << 1) | (1u << 2) | (1u << 9)));
  CHECK(s.keyed.ready == ((1u << 1) | (1u << 9)));  // the shotgun has no shells
  CHECK(s.keyed.ammo[9] == 5 && s.keyed.ammo[2] == 0 && s.keyed.ammo[1] == -1);
}

// cr_items changed mid-map: the HUD and the held weapons wait for the next map, so they switch
// with the map's items; at the title, or with a map asked for, the change is taken at once.
TEST(a_remix_change_mid_map_waits_for_the_next_map) {
  CHECK(shooters_edge::client::remix_waits(true, false));
  CHECK(!shooters_edge::client::remix_waits(true, true));
  CHECK(!shooters_edge::client::remix_waits(false, false));
  CHECK(!shooters_edge::client::remix_waits(false, true));
}

// Quake II's map pieces in Quake's under remix: the exploding box from its corner, the bodies a
// map lays down as Quake's player on a death's last frame, one for each of the six poses.
TEST(a_remixed_map_s_barrels_and_bodies_are_quake_s) {
  namespace pf = shooters_edge::profiles;
  const pf::RemixLooks* looks = pf::remix_looks("q2", "q1");
  CHECK(looks != nullptr);
  const pf::Look* box = pf::look_of(looks->looks, "models/objects/barrels/tris.md2");
  CHECK(box != nullptr && box->to == "maps/b_explob.bsp" && box->offset[0] == -16);
  const pf::Look* body = pf::look_of(looks->looks, "models/deadbods/dude/tris.md2");
  CHECK(body != nullptr && body->to == "progs/player.mdl" && body->frames.size() == 6);
  for (const uint8_t f : body->frames) CHECK(f >= 41 && f <= 102);  // the deaths' frames
  // Quake II's players are their folders' figures: Quake's in its list is a piece, not a player.
  CHECK(pf::find_game("q2")->player_model.empty());
  CHECK(pf::find_game("q1")->player_model == "progs/player.mdl");
}
