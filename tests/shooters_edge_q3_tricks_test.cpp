// Quake III Arena's own bots' tricks (server/q3_brain_tricks.hpp), played on the game's rules in
// two rooms built here, a door between them that only a button opens and the item worth having
// behind it: the settings are off until typed; the shut door shuts its ground and the bot sets off
// for the button because of what lies behind, straight for the item once the door is up; a grenade
// foreseen bursts where and when the real one does, is lobbed at an enemy and held when it would
// do nobody harm; ground one is due to burst on is left; a bot that gets nowhere tries its feet,
// another way and another item. With all three off nothing of it happens.
//
// ge:summary Quake III Arena's bots' tricks: the door opened, the lob foreseen, getting unstuck
// ge:keywords test q3 bot-brain bot_walls bot_grenades bot_unstick missile-ahead opener-worth
// ge:keywords blast-spots held-up
// ge:skill bots shooter testing
#include <cmath>
#include <cstdint>
#include <map>
#include <memory>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "bsp/map.hpp"
#include "bsp/read.hpp"
#include "bsp/trace.hpp"
#include "bsp/write.hpp"
#include "check.hpp"
#include "gen3/bot_world.hpp"
#include "gen3/botmap.hpp"
#include "shooters_edge/games/q3/defs/q3_arms.hpp"
#include "shooters_edge/games/q3/defs/q3_items.hpp"
#include "shooters_edge/games/q3/server/q3_brain_mind.hpp"
#include "shooters_edge/games/q3/server/q3_brain_tricks.hpp"
#include "shooters_edge/games/q3/server/q3_game.hpp"
#include "shooters_edge/games/q3/server/q3_missile_ahead.hpp"
#include "shooters_edge/games/q3/server/q3_rules.hpp"
#include "shooters_edge/games/q3/server/q3_server.hpp"

namespace {

namespace br = ge::bsp;
namespace gc = ge::classic;
namespace gn = ge::gen3;
namespace sh = ge::shooter;
namespace sv = shooters_edge::server;

constexpr int32_t kBot = 0, kFoe = 1;
constexpr sh::Vec3f kWest{120, 200, 24.125f}, kEast{420, 200, 24.125f};

br::WorldBrush box(float x0, float y0, float z0, float x1, float y1, float z1) {
  const float lo[3] = {x0, y0, z0}, hi[3] = {x1, y1, z1};
  return br::box_brush(lo, hi, 1);
}

constexpr std::string_view kEntities = R"(
{ "classname" "worldspawn" }
{ "classname" "info_player_deathmatch" "origin" "120 200 24" }
{ "classname" "func_door" "model" "*1" "targetname" "gate" "angle" "-1" "wait" "30" "lip" "0" }
{ "classname" "func_button" "model" "*2" "target" "gate" "angle" "180" "wait" "1" }
{ "classname" "item_health" "origin" "60 420 16" }
{ "classname" "weapon_railgun" "origin" "460 200 16" }
)";

// Two rooms 256 high, the wall between them at x 240 to 272, the gate's doorway at y 160 to 240.
br::Map rooms() {
  br::BrushWorld w;
  w.models.push_back({
      box(-16, -16, -16, 528, 528, 0),
      box(-16, -16, 256, 528, 528, 272),
      box(-16, -16, 0, 0, 528, 256),
      box(512, -16, 0, 528, 528, 256),
      box(0, -16, 0, 512, 0, 256),
      box(0, 512, 0, 512, 528, 256),
      box(240, 0, 0, 272, 160, 256),
      box(240, 240, 0, 272, 512, 256),
      box(240, 160, 112, 272, 240, 256),
  });
  w.models.push_back({box(244, 160, 0, 268, 240, 112)});
  w.models.push_back({box(0, 60, 24, 8, 100, 64)});
  std::string error;
  CHECK_MSG(br::parse_entities(kEntities, &w.entities, &error), error);
  std::vector<uint8_t> bytes;
  br::Map map;
  CHECK_MSG(br::write_brush_world(w, &bytes, &error), error);
  CHECK_MSG(br::read_bsp(bytes, &map, &error), error);
  return map;
}

struct Match {
  std::shared_ptr<br::Map> map = std::make_shared<br::Map>(rooms());
  sv::MapSpec spec;
  sv::RulesRunner r;
  sv::Q3Brains br;
  sv::Q3Mind m;

  sv::Q3Server& server() { return *sv::q3_of(r); }
  sv::Q3Game& game() { return server().game; }

  Match() {
    std::string error, bytes;
    spec.name = "rooms";
    spec.entities = std::string(kEntities);
    spec.brushes = map;
    r = sv::q3_runner(sv::make_q3_server({}));
    CHECK_MSG(r.start(spec, error), error);
    r.connect(kBot, "bot", false, true);
    r.connect(kFoe, "foe", false, true);
    run(1500);  // the items have dropped to the floor

    br.game = &game();
    br.server = &server();
    br.map_start = 1;
    CHECK_MSG(gn::botmap_build(*map, 1, br.lib.settings, {}, *br.lib.aas, bytes, error), error);
    br.lib.lib = std::make_unique<sv::Q3BotLib>(
        gn::bot_lib(*br.lib.aas, br.lib.settings, gn::bot_models(*map)));
    br.lib.lib->world.contents = [](void*, sh::Vec3f p) { return p.z < 0 ? 1 : 0; };
    br.lib.lib->world.trace = [](void*, sh::Vec3f from, sh::Vec3f mins, sh::Vec3f, sh::Vec3f to,
                                 int32_t, int32_t, sv::Q3AasWorldHit& hit) {
      hit = {};
      hit.end = to;
      const float a = from.z + mins.z, b = to.z + mins.z;
      if (b >= 0 || a < 0) return;
      hit.fraction = a / (a - b);
      hit.end = from + (to - from) * hit.fraction;
      hit.entity = sv::kQ3AasWorldEntity;
    };
    CHECK_MSG(br::parse_entities(kEntities, &br.lib.map_entities, &error), error);
    br.lib.set_up = br.lib.loaded = true;

    // The bot wants the railgun far more than the health.
    const auto index = [](const char* name) {
      return std::to_string(gc::q3_find_item(name, false));
    };
    const std::map<std::string, std::string> files{
        {"items.c", "iteminfo \"item_health\" { name \"Health\" modelindex " +
                        index("item_health") +
                        " index 1 respawntime 35 mins {-15,-15,-15} maxs {15,15,15} }\n"
                        "iteminfo \"weapon_railgun\" { name \"Railgun\" modelindex " +
                        index("weapon_railgun") +
                        " index 2 respawntime 5 mins {-15,-15,-15} maxs {15,15,15} }\n"},
        {"w.c", "weight \"item_health\" return 1;\nweight \"weapon_railgun\" return 400;\n"}};
    const gn::ScriptOpen open = [files](const std::string& p, std::string& t) {
      const auto f = files.find(p);
      if (f == files.end()) return false;
      t = f->second;
      return true;
    };
    sv::Q3BotItems& items = br.lib.items;
    CHECK(gn::bot_read_item_kinds(open, "items.c", items.kinds, items.notes));
    items.item_entity = gc::kQ3KindItem;
    gn::bot_items_for_level(items, *br.lib.lib, br.lib.map_entities);
    CHECK(items.level.size() == 2);
    br.lib.weights.open = open;
    CHECK(gn::bot_goal_weights(m.goals, br.lib.weights, items, "w.c"));
    m.inventory.assign(8, 0);
    m.client = kBot;
    m.allowed = sv::q3tfl::kDefault;
    look();
    look();
    stand(kBot, kWest);
  }

  // The rules run on by `ms`, 50 at a time.
  void run(int32_t ms) {
    for (int32_t t = 0; t < ms; t += 50) sv::q3_game_frame(game(), game().level.time + 50);
  }

  void stand(int32_t client, sh::Vec3f at) {
    sv::Q3Ent& e = game().ents[client];
    e.r.origin = at;
    game().clients[client].ps.origin[0] = at.x;
    game().clients[client].ps.origin[1] = at.y;
    game().clients[client].ps.origin[2] = at.z;
    if (client != kBot) return;
    m.origin = at;
    m.eye = at;
    m.eye.z += 26;
    m.ps = game().clients[client].ps;
    m.area = gn::aas_area_at(*br.lib.aas, at);
  }

  // A library frame at the match's time: every entity handed over, the doors looked at.
  void look() {
    gn::BotLib& lib = *br.lib.lib;
    gn::mod_bots_start_frame(br.lib, static_cast<float>(game().level.time) * 0.001f);
    for (int32_t n = 0; n < game().level.entity_count; ++n) {
      const sv::Q3Ent& e = game().ents[n];
      sv::Q3BotEntityState st;
      st.origin = e.r.origin;
      st.mins = e.r.mins;
      st.maxs = e.r.maxs;
      st.kind = e.s.type;
      st.model = e.s.model;
      st.solid = e.r.brush_model ? sv::q3bsolid::kModel : sv::q3bsolid::kBox;
      gn::mod_bots_hand_over(br.lib, n, e.in_use && e.r.linked ? &st : nullptr);
    }
    gn::bot_update_items(br.lib.items, lib);
    sv::q3_brain_watch_walls(br);
  }

  bool across() {
    int32_t time = 0, way = 0;
    return gn::aas_route(br.lib.lib->routes, m.area, &m.origin, gn::aas_area_at(*br.lib.aas, kEast),
                         m.allowed, time, way);
  }

  int32_t thing(std::string_view kind) {
    for (int32_t n = 0; n < game().level.entity_count; ++n)
      if (game().ents[n].in_use && game().ents[n].class_name == kind) return n;
    return -1;
  }
};

std::string goal_name(Match& t) {
  sv::Q3BotGoal goal;
  return gn::bot_top_goal(t.m.goals, goal) ? gn::bot_goal_name(t.br.lib.items, goal.number) : "";
}

}  // namespace

TEST(each_trick_is_off_until_it_is_typed) {
  Match t;
  const auto now = [&] { return sv::q3_brain_tricks(sv::q3_settings_of(t.server())); };
  CHECK(!now().walls && !now().grenades && !now().unstick);
  for (const char* name : {"bot_walls", "bot_grenades", "bot_unstick"})
    CHECK(t.r.console(std::string(name) + " 1"));
  CHECK(now().walls && now().grenades && now().unstick);
}

TEST(a_shut_door_is_opened_for_what_lies_behind_it) {
  Match t;
  CHECK(t.across());  // off: the bot map takes the door for open ground
  t.br.tricks.on.walls = true;
  t.look();
  CHECK(t.br.tricks.walls.all.size() == 1);
  CHECK(!t.across());
  CHECK(sv::q3_brain_weigh_items(t.br, t.m));
  CHECK(goal_name(t) == "Railgun");
  CHECK(t.m.mood == sv::Q3Mood::opening);
  CHECK(t.br.tricks.count.opened_for == 1);
  CHECK(t.m.openers.size() == 1);
  if (t.m.openers.size() == 1) CHECK(t.m.openers[0].goal.entity == t.thing("func_button"));

  // The button pressed: the door goes up, and the way leads through.
  t.stand(kBot, {24, 80, 24.125f});
  sv::q3_use_targets(t.game(), t.game().ents[t.thing("func_button")], kBot);
  t.run(3000);
  sv::q3_brain_drop_openers(t.br, t.m);
  t.m.mood = sv::Q3Mood::seeking;
  t.look();
  t.look();
  CHECK(t.across());
  CHECK(t.br.tricks.walls.all[0].opened == 1);
  gn::bot_reset_goals(t.m.goals);
  gn::bot_reset_avoid_goals(t.m.goals);
  CHECK(sv::q3_brain_weigh_items(t.br, t.m));
  CHECK(goal_name(t) == "Railgun");
  CHECK(t.m.mood == sv::Q3Mood::seeking);
  CHECK(t.br.tricks.count.opened_for == 1);
}

TEST(the_setting_gone_the_doors_ground_is_open_again) {
  Match t;
  t.br.tricks.on.walls = true;
  t.look();
  CHECK(!t.across());
  t.br.tricks.on.walls = false;
  t.look();
  CHECK(t.across());
  CHECK(t.br.tricks.walls.all.empty());
}

TEST(a_grenade_foreseen_bursts_where_and_when_the_real_one_does) {
  for (const sh::Vec3f angles :
       {sh::Vec3f{-20, 90, 0}, sh::Vec3f{-50, 60, 0}, sh::Vec3f{30, 100, 0}}) {
    Match t;
    t.stand(kFoe, kEast);
    sv::Q3Game& g = t.game();
    const sh::Vec3f forward = sh::angle_vectors(angles).forward;
    const gc::Q3Missile row = gc::q3_missile(gc::kQ3GrenadeLauncher);
    const gc::Q3Trajectory path =
        gc::q3_launch(gc::kQ3GrenadeLauncher, t.m.eye, forward, g.level.time);
    const sv::Q3ForeseenBurst before =
        sv::q3_missile_ahead(g, path, gc::kQ3GrenadeLauncher, kBot, row.life_ms);
    CHECK(before.bursts);
    CHECK(before.lands_ms > 0 && before.lands_ms < before.after_ms);
    sv::Q3Ent& real = sv::q3_launch_on(g, g.ents[kBot], gc::kQ3GrenadeLauncher, path, row);
    const int32_t from = g.level.time;
    t.run(1000);
    const sv::Q3ForeseenBurst half = sv::q3_missile_ahead(g, real);  // from its place in the air
    CHECK(half.bursts);
    sh::Vec3f last = real.r.origin;
    while (real.in_use && real.s.type == gc::kQ3KindMissile && g.level.time < from + 5000) {
      last = real.r.origin;
      t.run(50);
    }
    CHECK(std::abs(g.level.time - from - before.after_ms) <= 50);
    CHECK_MSG(sh::length(last - before.place) < 8, std::to_string(sh::length(last - before.place)));
    CHECK(sh::length(half.place - before.place) < 8);
  }
}

TEST(a_grenade_is_lobbed_at_an_enemy_and_held_when_it_harms_nobody) {
  Match t;
  t.stand(kBot, {60, 60, 24.125f});
  t.stand(kFoe, {180, 460, 24.125f});
  t.look();
  t.m.enemy = kFoe;
  t.m.weapon = t.m.ps.weapon = gc::kQ3GrenadeLauncher;
  CHECK(!sv::q3_brain_lobs(t.br, t.m));  // off
  t.br.tricks.on.grenades = true;
  CHECK(sv::q3_brain_lobs(t.br, t.m));
  sv::q3_brain_lob_aim(t.br, t.m, true, 1);
  CHECK(t.m.tricks.lob);
  CHECK(t.m.tricks.lob.off < 80);
  CHECK(!sv::q3_brain_lob_ready(t.br, t.m) || t.m.view.y == t.m.ideal.y);
  t.m.view = t.m.ideal;
  CHECK(sv::q3_brain_lob_ready(t.br, t.m));
  CHECK(t.br.tricks.count.lobbed == 1);

  // Beside him it would burst on both; behind the shut door on nobody.
  for (const sh::Vec3f foe : {sh::Vec3f{110, 60, 24.125f}, kEast}) {
    t.stand(kFoe, foe);
    t.run(400);
    t.stand(kFoe, foe);
    t.look();
    sv::q3_brain_lob_aim(t.br, t.m, true, 1);
    CHECK(!t.m.tricks.lob);
    CHECK(!sv::q3_brain_lob_ready(t.br, t.m));
  }
  CHECK(t.br.tricks.count.held_fire == 2);
}

TEST(ground_a_grenade_is_about_to_burst_on_is_left) {
  Match t;
  sv::Q3Game& g = t.game();
  sv::q3_launch_missile(g, g.ents[kFoe], gc::kQ3GrenadeLauncher, {180, 200, 40}, {0, 0, -1});
  t.run(1800);
  t.look();
  t.m.ps.move_type = gc::kQ3MoveNormal;
  t.br.lib.lib->hands[kBot].speed = 0;
  sv::q3_brain_keep_off(t.br, t.m);
  CHECK(t.br.tricks.count.left_ground == 0);  // off
  t.br.tricks.on.grenades = true;
  sv::q3_brain_ready_move(t.br, t.m);
  sv::q3_brain_keep_off(t.br, t.m);
  CHECK(t.br.tricks.count.left_ground == 1);
  const sv::Q3BotHands& hands = t.br.lib.lib->hands[kBot];
  CHECK(hands.speed > 0);
  const sh::Vec3f grenade = t.br.tricks.blasts.at(0).spot.at;
  CHECK(sh::length(t.m.origin + hands.dir * 60 - grenade) > sh::length(t.m.origin - grenade));
}

TEST(a_bot_that_gets_nowhere_tries_its_feet_another_way_and_another_item) {
  Match t;
  gn::bot_reset_goals(t.m.goals);
  CHECK(gn::bot_go_for_item(t.m.goals, t.br.lib.items, *t.br.lib.lib, 1));
  sv::Q3BotGoal goal;
  CHECK(gn::bot_top_goal(t.m.goals, goal));
  t.m.ps.ground_entity = gc::kQ3EntityWorld;
  const auto watch = [&](float seconds) {
    for (float s = 0; s < seconds && t.br.tricks.count.other_goals == 0; s += 0.1f) {
      t.br.lib.lib->time += 0.1f;
      sv::q3_brain_watch_way(t.br, t.m, goal, {}, false);
    }
  };
  watch(30);
  CHECK(t.br.tricks.count.feet == 0);  // off
  t.br.tricks.on.unstick = true;
  t.m.long_until = 1000;
  watch(60);
  CHECK(t.br.tricks.count.feet > 0);
  CHECK(t.br.tricks.count.other_ways > 0);
  CHECK(t.br.tricks.count.other_goals == 1);
  CHECK(t.m.long_until == 0);
  CHECK(gn::bot_avoid_goal_time(t.m.goals, goal.number, t.br.lib.lib->time) > 1);
}
