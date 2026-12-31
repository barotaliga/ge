// Tests: the mod server's map loading and its extension fields (games/shooters_edge/server/
// qc_server.hpp). Spawning from entity text: the world first with the map's name and model, a
// spawn function by classname, the spawn flags that inhibit an entity (not in deathmatch; not on
// the skill being played), a block with no classname or no spawn function skipped with a message,
// an error in a spawn function stopping the load, the model list, precaching only while loading,
// the world locked once loaded, and the pool reusing its last entity when full. The extension
// fields: maxspeed and gravity read by the player move, movement written from each command,
// visclients filled each frame, and the fields kept as data for a later send.
//
// ge:summary Tests: spawning from entity text, the inhibit rules, and the extension fields
// ge:keywords test qc server load_map entity-text spawnflags inhibit skill deathmatch classname
// ge:keywords spawned_as
// ge:keywords maxspeed gravity movement visclients hideentity trackent extension-fields
// ge:skill quakec shooter testing
#include <cmath>
#include <string>
#include <vector>

#include "check.hpp"
#include "quakec/assembler.hpp"
#include "shooter/client.hpp"
#include "shooters_edge/games/q1/server/commands.hpp"
#include "shooters_edge_qc_fixture.hpp"

using qcfix::ent;
using qcfix::Fixture;
namespace sv = shooters_edge::server;
namespace pg = ge::quakec;
namespace sh = ge::shooter;

namespace {

// A mod of spawn functions: worldspawn and thing do nothing, broken calls error, and the fields
// a later send reads.
pg::Progs spawn_mod() {
  pg::Assembler a;
  const int32_t error = a.builtin("error", 10);
  a.field("visclients", pg::kTypeFloat);
  a.field("hideentity", pg::kTypeFloat);
  a.field("hideplayers", pg::kTypeFloat);
  a.field("trackent", pg::kTypeEntity);
  for (const char* name : {"worldspawn", "thing"}) {
    a.begin_function(name, {}, 0);
    a.emit(pg::kOpDone);
    a.end_function();
  }
  // A thing with a model of its own, and one that names a model nobody precached (a fault).
  const int32_t precache = a.builtin("precache_model", 20);
  const int32_t setmodel = a.builtin("setmodel", 3);
  const int32_t late = a.constant_s("progs/late.mdl"), never = a.constant_s("progs/never.mdl");
  a.begin_function("modelled", {}, 0);
  a.call(precache, {{late, 1}});
  a.call(setmodel, {{pg::kGSelf, 1}, {late, 1}});
  a.emit(pg::kOpDone);
  a.end_function();
  a.begin_function("unmodelled", {}, 0);
  a.call(setmodel, {{pg::kGSelf, 1}, {never, 1}});
  a.emit(pg::kOpDone);
  a.end_function();
  a.begin_function("broken", {}, 0);
  a.call(error, {{a.constant_s("this entity is broken"), 1}});
  a.emit(pg::kOpDone);
  a.end_function();
  pg::Progs p;
  std::string e;
  CHECK_MSG(a.build(p, e), e);
  return p;
}

std::string things(std::initializer_list<int> flags) {
  std::string t = "{ \"classname\" \"worldspawn\" }\n";
  for (int f : flags)
    t += "{ \"classname\" \"thing\" \"spawnflags\" \"" + std::to_string(f) + "\" }\n";
  return t;
}

int count_class(Fixture& fx, const char* cls) {
  int n = 0;
  for (int e = 1; e < fx.s->sv.num_edicts; e++)
    if (!fx.s->sv.edicts[static_cast<size_t>(e)].free && fx.str_field(e, pg::kFClassname) == cls)
      n++;
  return n;
}

// `fx`'s server on a map of `count` brush models (the arena's, then doors like its own).
bool load_wide(Fixture& fx, size_t count, const char* entities, std::string& error) {
  sv::MapSpec map;
  map.name = "wide";
  map.models = sv::arena_models(true);
  while (map.models.size() < count) map.models.push_back(map.models.back());
  map.entities = entities;
  return sv::load_map(*fx.s, map, error);
}

}  // namespace

TEST(the_world_is_first_with_the_maps_name_and_model) {
  Fixture fx;
  CHECK_MSG(fx.loaded, fx.error);
  CHECK(fx.s->models[1] == "maps/arena.bsp");
  CHECK(fx.str_field(0, pg::kFModel) == "maps/arena.bsp");
  CHECK(std::string(pg::vm_string(fx.vm(), pg::global_int(fx.vm(), pg::kGMapname))) == "arena");
  CHECK(fx.str_field(0, fx.field("message")) == "the test arena");
  CHECK(fx.vm().world_locked);
  CHECK(!fx.s->loading);
  // The map's entities start after the 32 client slots.
  CHECK(count_class(fx, "info_player_deathmatch") == 4);
  for (int e = 1; e <= sh::kMaxClients; e++) CHECK(fx.s->sv.edicts[static_cast<size_t>(e)].free);
  // Spawned in the text's order: the first spot is entity 33.
  CHECK(fx.str_field(33, pg::kFClassname) == "info_player_deathmatch");
  CHECK(fx.f(33, pg::kFOrigin, 0) == -416.0f && fx.f(33, pg::kFAngles, 1) == 45.0f);
}

TEST(spawnflags_inhibit_by_deathmatch_and_skill) {
  const pg::Progs mod = spawn_mod();
  const std::string text = things({0, 256, 512, 1024, 2048, 256 | 1024});
  {
    Fixture fx(text.c_str(), {"deathmatch 1"}, &mod);
    CHECK_MSG(fx.loaded, fx.error);
    CHECK(count_class(fx, "thing") == 5 && fx.s->inhibited == 1);  // only 2048
  }
  {
    Fixture fx(text.c_str(), {"deathmatch 0", "skill 0"}, &mod);
    CHECK(count_class(fx, "thing") == 4 && fx.s->inhibited == 2);  // 256, 256|1024
  }
  {
    Fixture fx(text.c_str(), {"deathmatch 0", "skill 1"}, &mod);
    CHECK(count_class(fx, "thing") == 5 && fx.s->inhibited == 1);  // 512
  }
  {
    Fixture fx(text.c_str(), {"deathmatch 0", "skill 3"}, &mod);
    CHECK(count_class(fx, "thing") == 4 && fx.s->inhibited == 2);  // 1024, 256|1024
  }
}

TEST(blocks_without_a_classname_or_spawn_function_are_skipped) {
  const pg::Progs mod = spawn_mod();
  Fixture fx(
      "{ \"classname\" \"worldspawn\" }\n{ \"origin\" \"1 2 3\" }\n"
      "{ \"classname\" \"monster_nothing\" }\n{ \"classname\" \"thing\" }",
      {}, &mod);
  CHECK_MSG(fx.loaded, fx.error);
  CHECK(count_class(fx, "thing") == 1);
  CHECK(count_class(fx, "monster_nothing") == 0);
  bool no_class = false, no_fn = false;
  for (const std::string& m : fx.s->map_messages) {
    if (m.rfind("no classname for entity", 0) == 0) no_class = true;
    if (m == "no spawn function for monster_nothing") no_fn = true;
  }
  CHECK(no_class && no_fn);
}

TEST(each_entity_keeps_the_class_name_the_map_spawned_it_as) {
  // A program may rename what it spawns; the map's own name stays by entity number.
  Fixture fx;
  CHECK_MSG(fx.loaded, fx.error);
  CHECK(fx.s->spawned_as.size() > 33);
  CHECK(fx.s->spawned_as[33] == "info_player_deathmatch");
  for (int e = 1; e <= sh::kMaxClients; e++)
    CHECK(static_cast<size_t>(e) >= fx.s->spawned_as.size() ||
          fx.s->spawned_as[static_cast<size_t>(e)].empty());
  const pg::Progs mod = spawn_mod();
  Fixture skipped(
      "{ \"classname\" \"worldspawn\" }\n{ \"classname\" \"monster_nothing\" }\n"
      "{ \"classname\" \"thing\" }",
      {}, &mod);
  CHECK_MSG(skipped.loaded, skipped.error);
  int things_named = 0;
  for (const std::string& n : skipped.s->spawned_as) {
    CHECK(n != "monster_nothing");  // no spawn function: never spawned
    things_named += n == "thing" ? 1 : 0;
  }
  CHECK(things_named == 1);
}

TEST(an_error_in_a_spawn_function_stops_the_load) {
  const pg::Progs mod = spawn_mod();
  Fixture fx("{ \"classname\" \"worldspawn\" }\n{ \"classname\" \"broken\" }", {}, &mod);
  CHECK(!fx.loaded);
  CHECK(fx.error.find("this entity is broken") != std::string::npos);
  CHECK(fx.s->map_stopped);
}

TEST(a_text_that_does_not_parse_stops_the_load) {
  const pg::Progs mod = spawn_mod();
  Fixture fx("{ \"classname\" \"worldspawn\" ", {}, &mod);
  CHECK(!fx.loaded);
  CHECK(!fx.error.empty());
}

TEST(a_full_pool_reuses_its_last_entity) {
  Fixture fx;
  int last = 0;
  for (int i = 0; i < 2000; i++) {
    const int e = fx.spawn();
    CHECK(e > 0);
    if (e <= 0) break;
    if (e == last) break;
    last = e;
  }
  CHECK(last == fx.s->sv.set.max_edicts - 1);
  CHECK(fx.s->sv.counts.spawns_full >= 1);
}

TEST(maxspeed_and_gravity_from_the_mod_steer_the_player_move) {
  Fixture fx;
  const int p = fx.join(0, "runner");
  // The test mod's PutClientInServer gave maxspeed 320 and gravity 1; the loop has them.
  CHECK(fx.s->sv.edicts[static_cast<size_t>(p)].maxspeed == 320.0f);
  CHECK(fx.s->sv.edicts[static_cast<size_t>(p)].gravity == 1.0f);
  // QC halves the speed: the run tops out at 160.
  fx.in_call([&] { fx.set_f(p, fx.field("maxspeed"), 160); });
  sh::Packet k;
  k.client = 0;
  for (int i = 0; i < 120; i++) {
    k.sequence = static_cast<uint32_t>(i + 1);
    for (sh::MoveCmd& c : k.cmds) {
      c.msec = 13;
      c.forward = 400;
    }
    sv::qc_frame(*fx.s, &k, 1);
  }
  const sh::Vec3f v = fx.s->sv.edicts[static_cast<size_t>(p)].velocity;
  const float speed = std::sqrt(v.x * v.x + v.y * v.y);
  CHECK_MSG(speed > 150 && speed <= 160.5f, "speed " + std::to_string(speed));
  // The movement field holds the last command's axes.
  CHECK(fx.f(p, fx.field("movement"), 0) == 400.0f);
  CHECK(fx.f(p, fx.field("movement"), 1) == 0.0f);
  // Gravity 0.5: a jump goes higher than at 1.
  auto apex = [&](float g) {
    fx.in_call([&] { fx.set_f(p, fx.field("gravity"), g); });
    float top = -1e9f;
    for (int i = 0; i < 100; i++) {
      k.sequence++;
      for (sh::MoveCmd& c : k.cmds) {
        c.forward = 0;
        c.buttons = i < 2 ? 2 : 0;
      }
      sv::qc_frame(*fx.s, &k, 1);
      const float z = fx.s->sv.edicts[static_cast<size_t>(p)].origin.z;
      if (z > top) top = z;
    }
    return top;
  };
  const float normal = apex(1), light = apex(0.5f);
  CHECK_MSG(light > normal + 10,
            "apex at gravity 0.5 " + std::to_string(light) + " vs 1 " + std::to_string(normal));
}

TEST(visclients_holds_who_sees_each_entity) {
  const pg::Progs mod = spawn_mod();
  Fixture fx("{ \"classname\" \"worldspawn\" }\n{ \"classname\" \"thing\" }", {}, &mod);
  const int a = fx.join(0, "a"), b = fx.join(1, "b");
  sv::qc_frame(*fx.s, nullptr, 0);
  const int vis = fx.field("visclients");
  CHECK(fx.f(33, vis) == 3.0f);  // both clients see the thing
  CHECK(fx.f(a, vis) == 2.0f);   // a client is not in its own set
  CHECK(fx.f(b, vis) == 1.0f);
  fx.s->vis = [](void*, sh::Vec3f, sh::Vec3f, bool) { return false; };
  sv::qc_frame(*fx.s, nullptr, 0);
  CHECK(fx.f(33, vis) == 0.0f);
}

TEST(the_send_fields_are_kept_as_data) {
  const pg::Progs mod = spawn_mod();
  Fixture fx("{ \"classname\" \"worldspawn\" }\n{ \"classname\" \"thing\" }", {}, &mod);
  CHECK(fx.s->q.fields.hideentity >= 0 && fx.s->q.fields.hideplayers >= 0);
  CHECK(fx.s->q.fields.trackent >= 0 && fx.s->q.fields.visclients >= 0);
  fx.set_f(33, fx.field("hideentity"), 1);
  sv::qc_frame(*fx.s, nullptr, 0);
  CHECK(fx.f(33, fx.field("hideentity")) == 1.0f);  // nothing reads it yet; nothing clears it
}

TEST(the_single_player_form_takes_the_team_from_the_pants_colour) {
  pg::Assembler a(pg::kSinglePlayerLayout);
  a.begin_function("worldspawn", {}, 0);
  a.emit(pg::kOpDone);
  a.end_function();
  pg::Progs mod;
  std::string e;
  CHECK_MSG(a.build(mod, e), e);
  Fixture fx("{ \"classname\" \"worldspawn\" }", {}, &mod);
  CHECK_MSG(fx.loaded, fx.error);
  const int team = fx.field("team");
  CHECK(team >= 0);
  if (team < 0) return;
  // Joined wearing pants 4: a team the program's join left at 0 is 5.
  const int p = fx.join(0, "Ana");
  sv::set_user_info(*fx.s, 0, "bottomcolor", "4");
  CHECK(fx.f(p, team) == 5.0f);
  // A colour the join came with leaves a team the program set at its join.
  const int q = fx.join(1, "Bo");
  fx.in_call([&] { fx.set_f(q, team, 14); });
  sv::set_user_info(*fx.s, 1, "bottomcolor", "0");
  CHECK(fx.f(q, team) == 14.0f);
  // Later, every change of pants sets it; past 13 is 13.
  sv::qc_frame(*fx.s, nullptr, 0);
  sv::set_user_info(*fx.s, 1, "bottomcolor", "4");
  CHECK(fx.f(q, team) == 5.0f);
  sv::set_user_info(*fx.s, 0, "bottomcolor", "15");
  CHECK(fx.f(p, team) == 14.0f);
}

TEST(the_multiplayer_form_keeps_its_own_team) {
  const pg::Progs mod = spawn_mod();
  Fixture fx("{ \"classname\" \"worldspawn\" }", {}, &mod);
  const int team = fx.field("team");
  CHECK(team >= 0);
  if (team < 0) return;
  const int p = fx.join(0, "Ana");
  sv::qc_frame(*fx.s, nullptr, 0);
  sv::set_user_info(*fx.s, 0, "bottomcolor", "4");
  CHECK(fx.f(p, team) == 0.0f);
}

TEST(a_map_of_more_than_256_models_has_room_for_its_things_models) {
  const pg::Progs mod = spawn_mod();
  Fixture fx("{ \"classname\" \"worldspawn\" }", {}, &mod);
  std::string error;
  CHECK_MSG(
      load_wide(fx, 285, "{ \"classname\" \"worldspawn\" }\n{ \"classname\" \"modelled\" }", error),
      error);
  CHECK(fx.s->models[285] == "*284" && fx.s->models[286] == "progs/late.mdl");
  bool found = false;
  for (const sh::Edict& e : fx.s->sv.edicts) found |= !e.free && e.modelindex == 286;
  CHECK(found);
  CHECK_MSG(fx.s->load_note.empty(), fx.s->load_note);
  // A map past the room there is: refused with the count, never half loaded.
  CHECK(!load_wide(fx, static_cast<size_t>(sv::kMaxModels), "{ \"classname\" \"worldspawn\" }",
                   error));
  CHECK_MSG(error.find(std::to_string(sv::kMaxModels) + " models") != std::string::npos, error);
}

TEST(a_thing_that_fails_to_start_is_told_once_the_map_is_in) {
  const pg::Progs mod = spawn_mod();
  Fixture fx(
      "{ \"classname\" \"worldspawn\" }\n{ \"classname\" \"unmodelled\" }\n"
      "{ \"classname\" \"unmodelled\" }",
      {}, &mod);
  CHECK_MSG(fx.loaded, fx.error);
  const std::string& note = fx.s->load_note;
  CHECK_MSG(note.find("2 things on the map did not start as made. The first: unmodelled (") !=
                std::string::npos,
            note);
  CHECK(!fx.s->console.empty() && fx.s->console.back() == note);
}
