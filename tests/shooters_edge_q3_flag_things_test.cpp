// Quake II's grapple and techs in Quake III Arena's rules (games/q3/server/q3_flag_things.hpp): the
// hook thrown on a key at its own speed draws its owner to the wall and lets go of flesh; one tech
// of each lies in the match and one goes to a player; what each does to the harm, the pace and the
// health; flung when he dies, thrown when he says so; and a match without them has neither.
//
// ge:summary Test: Quake II's grapple on a key and its techs in Quake III Arena's rules
// ge:keywords test q3 grapple hook techs cr_grapple cr_techs classic-remix drop-tech
// ge:skill shooter classic testing
#include <cmath>
#include <cstdint>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "bsp/read.hpp"
#include "bsp/trace.hpp"
#include "bsp/write.hpp"
#include "check.hpp"
#include "shooters_edge/games/q3/defs/q3_items.hpp"
#include "shooters_edge/games/q3/net/q3_brush_collide.hpp"
#include "shooters_edge/games/q3/server/q3_flag_things.hpp"
#include "shooters_edge/games/q3/server/q3_rules.hpp"
#include "shooters_edge/profiles/remix_arsenal.hpp"

namespace {

#if SE_REMIX_Q2_Q3

namespace br = ge::bsp;
namespace gc = ge::classic;
namespace sh = ge::shooter;
namespace sv = shooters_edge::server;

enum : uint8_t { kShield = 1, kAmplifier, kAccel, kAutodoc };

// A room 1024 square and 512 high about the origin, its floor at 0.
struct Room {
  br::Map map;
  std::unique_ptr<br::BrushTracer> tracer;
  Room() {
    constexpr float kBoxes[][6] = {
        {-544, -544, -32, 544, 544, 0},  {-544, -544, 512, 544, 544, 544},
        {-544, -544, 0, -512, 544, 512}, {512, -544, 0, 544, 544, 512},
        {-544, -544, 0, 544, -512, 512}, {-544, 512, 0, 544, 544, 512}};
    br::BrushWorld w;
    w.models.resize(1);
    for (const auto& b : kBoxes) w.models[0].push_back(br::box_brush(b, b + 3, gc::kQ3Solid));
    std::vector<uint8_t> bytes;
    std::string error;
    CHECK_MSG(br::write_brush_world(w, &bytes, &error), error);
    CHECK_MSG(br::read_bsp(bytes, &map, &error), error);
    tracer = std::make_unique<br::BrushTracer>(map);
  }
};

constexpr std::string_view kStarts = R"({
"classname" "worldspawn"
}
{
"classname" "info_player_deathmatch"
"origin" "-400 -400 32"
}
{
"classname" "info_player_deathmatch"
"origin" "400 400 32"
}
)";

struct Match {
  Room room;
  std::unique_ptr<sv::Q3Game> game = std::make_unique<sv::Q3Game>();
  sv::Q3Game& g = *game;
  int32_t time = 0;
  gc::Q3Command held[2] = {};

  Match(const char* grapple, const char* techs) {
    g.set.grapple = grapple;
    g.set.techs = techs;
    sv::q3_game_start(g, kStarts, sv::q3_brush_collide(*room.tracer), time, 7, false);
    for (int n = 0; n < 2; ++n) {
      g.user_info[n] = "\\name\\P" + std::to_string(n) + "\\ip\\10.0.0.1:27960";
      CHECK(sv::q3_client_connect(g, n, true, false).empty());
      sv::q3_client_begin(g, n);
    }
    CHECK_MSG(g.fault.empty(), g.fault);
  }
  void frame(int count = 1) {
    for (int i = 0; i < count; ++i) {
      time += 50;
      for (int n = 0; n < 2; ++n) {
        held[n].server_time = time;
        sv::q3_client_command_arrived(g, n, held[n]);
      }
      sv::q3_game_frame(g, time);
      CHECK_MSG(g.fault.empty(), g.fault);
    }
  }
  void type(int n, std::vector<std::string_view> words) { sv::q3_client_typed(g, n, words); }
  void place(int n, sh::Vec3f at, float yaw, float pitch = 0) {
    sv::Q3Ent& e = g.ents[n];
    sv::q3_unlink(g.space, e);
    gc::Q3PlayerState& ps = g.clients[n].ps;
    gc::q3_put(ps.origin, at);
    ps.velocity[0] = ps.velocity[1] = ps.velocity[2] = 0;
    e.r.origin = at;
    sv::q3_link(g.space, e);
    held[n].angles[0] = gc::q3_angle_to_short(pitch) - ps.delta_angles[0];
    held[n].angles[1] = gc::q3_angle_to_short(yaw) - ps.delta_angles[1];
  }
  sh::Vec3f at(int n) const { return gc::q3_vec(g.clients[n].ps.origin); }
  float speed(int n) const { return sh::length(gc::q3_vec(g.clients[n].ps.velocity)); }
  int32_t& stat(int n, int32_t which) { return g.clients[n].ps.stats[which]; }
  int32_t& tech(int n) { return stat(n, gc::kQ3StatTech); }
  void health(int n, int32_t points) { g.ents[n].health = stat(n, gc::kQ3StatHealth) = points; }
  // The techs lying in the match, by number.
  std::vector<int32_t> lying() const {
    std::vector<int32_t> out;
    for (int32_t n = gc::kQ3MaxClients; n < g.level.entity_count; ++n)
      if (g.ents[n].in_use && g.ents[n].touch == sv::Q3Touch::tech) out.push_back(g.ents[n].count);
    return out;
  }
  sv::Q3Ent* lies(int32_t tech) {
    for (int32_t n = gc::kQ3MaxClients; n < g.level.entity_count; ++n)
      if (sv::Q3Ent& e = g.ents[n]; e.in_use && e.touch == sv::Q3Touch::tech && e.count == tech)
        return &e;
    return nullptr;
  }
  // The points of `damage` by player 0 that player 1 loses.
  int32_t takes(int32_t damage) {
    health(1, 200);
    sv::q3_damage(g, g.ents[1], {.damage = damage, .means = gc::kQ3MeansRailgun, .attacker = 0});
    return 200 - g.ents[1].health;
  }
};

TEST(the_hook_draws_him_to_the_wall_at_its_own_speed_and_lets_go_when_told) {
  Match m("q2", "");
  m.frame(4);
  m.place(0, {-400, 0, 25}, 0, -20);
  m.frame();
  m.type(0, {"hook"});
  const int32_t hook = m.g.clients[0].hook;
  CHECK(hook >= 0);
  CHECK(m.g.ents[hook].s.model > 0);
  CHECK(std::abs(sh::length(gc::q3_vec(m.g.ents[hook].s.pos.delta)) - 650) < 1);
  // Nothing is pressed: only the key's own word lets it go.
  int waited = 0;
  while (!(m.g.clients[0].ps.move_flags & gc::kQ3MfGrapplePull) && ++waited < 60) m.frame();
  CHECK_MSG(waited > 15 && waited < 40, std::to_string(waited));
  CHECK(m.stat(0, gc::kQ3StatHookSpeed) == 650);
  m.frame(4);
  CHECK_MSG(std::abs(m.speed(0) - 650) < 40, std::to_string(m.speed(0)));
  m.frame(30);
  CHECK_MSG(m.at(0).x > 440, std::to_string(m.at(0).x));
  CHECK(m.g.clients[0].hook == hook);
  m.type(0, {"unhook"});
  CHECK(m.g.clients[0].hook < 0 && m.stat(0, gc::kQ3StatHookSpeed) == 0);
  CHECK(sv::q3_hook_softens(m.g, m.g.ents[0]));
  m.frame(10);
  CHECK(!sv::q3_hook_softens(m.g, m.g.ents[0]));
}

TEST(the_hook_hurts_a_player_and_comes_back) {
  Match m("q2", "");
  m.frame(4);
  m.place(0, {-200, 0, 25}, 0);
  m.place(1, {100, 0, 25}, 180);
  m.frame();
  m.health(1, 100);
  m.type(0, {"hook"});
  m.frame(12);
  CHECK_MSG(m.g.ents[1].health == 90, std::to_string(m.g.ents[1].health));
  CHECK(m.g.clients[0].hook < 0);
}

TEST(one_tech_of_each_lies_in_the_match_and_one_goes_to_a_player) {
  Match m("", "q2");
  m.frame(20);
  CHECK(m.lying().empty());  // not in the first two seconds
  m.place(0, {0, 200, 25}, 0);
  m.place(1, {0, -200, 25}, 0);
  m.frame(80);
  CHECK(m.lying().size() == 4);
  const auto fetch = [&m](int32_t tech) {
    sv::Q3Ent* e = m.lies(tech);
    CHECK(e != nullptr);
    if (e != nullptr) m.place(0, e->r.origin + sh::Vec3f{0, 0, 10}, 0);
    m.frame(2);
  };
  if (m.tech(0) == 0) fetch(kAmplifier);
  const int32_t his = m.tech(0);
  CHECK(his != 0);
  CHECK(m.lies(his) == nullptr);
  fetch(his == kShield ? kAccel : kShield);
  CHECK(m.tech(0) == his);  // one at a time
  // Thrown, it lies again, and he is not handed it back at once.
  m.place(0, {0, 0, 25}, 90);
  m.type(0, {"drop", "tech"});
  CHECK(m.tech(0) == 0 && m.lies(his) != nullptr);
  m.frame(3);
  CHECK(m.tech(0) == 0);
}

TEST(each_tech_does_what_it_says) {
  Match m("", "q2");
  m.frame(4);
  m.place(0, {-200, 0, 25}, 0);
  m.place(1, {200, 0, 25}, 0);
  m.frame();
  m.stat(1, gc::kQ3StatArmor) = 0;
  CHECK(m.takes(40) == 40);
  m.tech(0) = kAmplifier;
  CHECK(m.takes(40) == 80);
  m.tech(1) = kShield;
  CHECK(m.takes(40) == 40);
  m.tech(0) = 0;
  CHECK(m.takes(40) == 20);
  // The AutoDoc: five points each half second, up to 150.
  m.tech(1) = kAutodoc;
  m.health(1, 100);
  m.frame(20);
  CHECK_MSG(m.g.ents[1].health >= 109 && m.g.ents[1].health <= 111,
            std::to_string(m.g.ents[1].health));
  // Time Accel: twice the rounds in the same time.
  const auto rounds = [&m](int32_t tech) {
    m.tech(0) = tech;
    gc::Q3PlayerState& ps = m.g.clients[0].ps;
    ps.ammo[gc::kQ3Machinegun] = 200;
    m.held[0].weapon = gc::kQ3Machinegun;
    m.held[0].buttons = gc::kQ3ButtonAttack;
    m.place(0, {-200, 300, 25}, 90);
    m.frame(20);
    m.held[0].buttons = 0;
    m.frame(4);
    return 200 - ps.ammo[gc::kQ3Machinegun];
  };
  const int32_t alone = rounds(0), hurried = rounds(kAccel);
  CHECK_MSG(hurried >= alone * 2 - 2 && hurried <= alone * 2 + 2,
            std::to_string(alone) + " then " + std::to_string(hurried));
}

TEST(a_tech_is_flung_when_its_owner_dies) {
  Match m("", "q2");
  m.frame(4);
  m.place(1, {200, 0, 25}, 0);
  m.tech(1) = kAccel;
  m.frame();
  m.stat(1, gc::kQ3StatArmor) = 0;
  CHECK(m.takes(300) >= 200);
  CHECK(m.tech(1) == 0);
  CHECK(m.lies(kAccel) != nullptr);
}

TEST(a_match_without_them_has_neither) {
  Match m("", "");
  m.frame(80);
  CHECK(m.lying().empty());
  m.type(0, {"hook"});
  CHECK(m.g.clients[0].hook < 0);
}

#endif

}  // namespace
