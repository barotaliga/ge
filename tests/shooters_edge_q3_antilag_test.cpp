// Quake III Arena's lag compensation (server/q3_antilag.hpp) on a hall: Anna's commands name
// moments 150 ms old, Bo has stepped aside since. With `sv_antilag` off her lightning misses the
// place she saw him in; with it on it hits; it doesn't once he has reached cover (unless
// `sv_antilag_cover` is 0), nor for a player with `cl_antilag 0`, past `sv_antilag_max`, after he
// was put somewhere else, or for a missile.
//
// ge:summary Test: Quake III Arena's shots hit where the shooter saw a player, with sv_antilag on
// ge:keywords test q3 antilag lag-compensation sv_antilag sv_antilag_max sv_antilag_cover
// ge:keywords cl_antilag rewind lightning cover teleport
// ge:skill shooter classic testing
#include <cstdint>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "bsp/read.hpp"
#include "bsp/trace.hpp"
#include "bsp/write.hpp"
#include "check.hpp"
#include "shooters_edge/games/q3/defs/q3_player_entity.hpp"
#include "shooters_edge/games/q3/net/q3_brush_collide.hpp"
#include "shooters_edge/games/q3/server/q3_antilag.hpp"
#include "shooters_edge/games/q3/server/q3_game.hpp"
#include "shooters_edge/games/q3/server/q3_rules.hpp"

namespace {

namespace br = ge::bsp;
namespace gc = ge::classic;
namespace sh = ge::shooter;
namespace sv = shooters_edge::server;

constexpr int32_t kLagMs = 150;
constexpr int32_t kHealth = 1000;
constexpr sh::Vec3f kSeen{200, 0, 24.125f};       // where Anna saw Bo, in her line
constexpr sh::Vec3f kAside{200, 100, 24.125f};    // beside it, in plain sight
constexpr sh::Vec3f kHidden{200, -200, 24.125f};  // behind the wall

br::WorldBrush box(float x0, float y0, float z0, float x1, float y1, float z1) {
  const float lo[3] = {x0, y0, z0}, hi[3] = {x1, y1, z1};
  return br::box_brush(lo, hi, gc::kQ3Solid);
}

// A hall 1024 square with a wall across its south-east quarter.
struct Match {
  br::Map map;
  std::unique_ptr<br::BrushTracer> tracer;
  std::unique_ptr<sv::Q3Game> game = std::make_unique<sv::Q3Game>();
  sv::Q3Game& g = *game;
  int32_t time = 0;
  gc::Q3Command held[2] = {};

  explicit Match(int32_t antilag, const std::string& info = "") {
    br::BrushWorld w;
    w.models.resize(1);
    auto& m = w.models[0];
    m.push_back(box(-544, -544, -32, 544, 544, 0));
    m.push_back(box(-544, -544, 384, 544, 544, 416));
    m.push_back(box(-544, -544, 0, -512, 544, 384));
    m.push_back(box(512, -544, 0, 544, 544, 384));
    m.push_back(box(-544, -544, 0, 544, -512, 384));
    m.push_back(box(-544, 512, 0, 544, 544, 384));
    m.push_back(box(100, -400, 0, 110, -60, 384));
    std::vector<uint8_t> bytes;
    std::string error;
    CHECK_MSG(br::write_brush_world(w, &bytes, &error), error);
    CHECK_MSG(br::read_bsp(bytes, &map, &error), error);
    tracer = std::make_unique<br::BrushTracer>(map);
    g.set.antilag = antilag;
    constexpr std::string_view kEntities = R"({ "classname" "worldspawn" }
{ "classname" "info_player_deathmatch" "origin" "-300 0 32" "angle" "0" }
{ "classname" "info_player_deathmatch" "origin" "200 0 32" "angle" "180" })";
    sv::q3_game_start(g, kEntities, sv::q3_brush_collide(*tracer), time, 7, false);
    CHECK_MSG(g.fault.empty(), g.fault);
    for (int n = 0; n < 2; ++n) {
      g.user_info[n] = std::string("\\name\\") + (n == 0 ? "Anna" : "Bo") + "\\ip\\10.0.0." +
                       std::to_string(n + 1) + ":27960" + (n == 0 ? info : "");
      CHECK(sv::q3_client_connect(g, n, true, false).empty());
      sv::q3_client_begin(g, n);
    }
    frame(10);
    put(0, {-100, 0, 24.125f});
    put(1, kSeen);
    arm(gc::kQ3LightningGun);
    frame(20);  // the gun up, Bo standing there all the while
    CHECK(g.clients[0].ps.weapon == held[0].weapon);
    g.ents[1].health = kHealth;
  }
  // A server frame of 50 ms; Anna's command names what her screen showed kLagMs ago.
  void frame(int count = 1) {
    for (int i = 0; i < count; ++i) {
      time += 50;
      for (int n = 0; n < 2; ++n) {
        held[n].server_time = n == 0 ? time - kLagMs : time;
        if (held[n].server_time > 0) sv::q3_client_command_arrived(g, n, held[n]);
      }
      sv::q3_game_frame(g, time);
      CHECK_MSG(g.fault.empty(), g.fault);
    }
  }
  void put(int n, sh::Vec3f at) {
    sv::Q3Ent& e = g.ents[n];
    sv::q3_unlink(g.space, e);
    gc::Q3PlayerState& ps = g.clients[n].ps;
    gc::q3_put(ps.origin, at);
    ps.velocity[0] = ps.velocity[1] = ps.velocity[2] = 0;
    e.r.origin = at;
    sv::q3_link(g.space, e);
    for (int k = 0; k < 3; k++) held[n].angles[k] = -ps.delta_angles[k];  // level, looking east
  }
  void arm(int32_t weapon) {
    gc::Q3PlayerState& ps = g.clients[0].ps;
    ps.stats[gc::kQ3StatWeapons] |= 1 << weapon;
    ps.ammo[weapon] = 100;
    held[0].weapon = static_cast<decltype(held[0].weapon)>(weapon);
  }
  // Bo steps to `now`, and Anna fires in the next frame: the health the shot took.
  int32_t shoot(sh::Vec3f now) {
    put(1, now);
    const int32_t before = g.ents[1].health;
    const int32_t ammo = g.clients[0].ps.ammo[held[0].weapon];
    held[0].buttons = gc::kQ3ButtonAttack;
    frame();
    held[0].buttons = 0;
    CHECK(g.clients[0].ps.ammo[held[0].weapon] < ammo);
    CHECK(g.ents[1].r.origin.y == now.y && g.ents[1].r.linked);  // back where he is
    CHECK(g.lag.shooter == -1);
    return before - g.ents[1].health;
  }
};

}  // namespace

TEST(a_shot_hits_where_the_shooter_saw_a_player_only_with_sv_antilag_on) {
  CHECK(sv::Q3Settings{}.antilag == 0);  // off unless a server turns it on
  Match off(0);
  CHECK(off.shoot(kAside) == 0);
  CHECK(off.g.lag.history.players.empty());  // nothing is kept either
  for (const int32_t level : {1, 2}) {
    Match on(level);
    CHECK(on.shoot(kAside) > 0);
    on.frame(8);  // seen aside by now: the same line meets nobody
    CHECK(on.shoot(kAside) == 0);
  }
  Match still(1);
  CHECK(still.shoot(kSeen) > 0);  // one who hasn't moved is hit as ever
}

TEST(a_player_who_has_reached_cover_is_safe_unless_the_server_says_not) {
  Match cover(1);
  CHECK(cover.shoot(kHidden) == 0);
  Match without(1);
  without.g.set.antilag_cover = false;
  CHECK(without.shoot(kHidden) > 0);
}

TEST(a_players_own_choice_the_limit_and_a_new_place_end_the_rewind) {
  Match his(1, "\\cl_antilag\\0");
  CHECK(his.shoot(kAside) == 0);
  Match near(1);
  near.g.set.antilag_max = 1;  // the newest frame's place at the furthest
  near.put(1, kAside);
  near.frame(1);
  CHECK(near.shoot(kAside) == 0);
  Match gone(1);
  sv::q3_lag_forget(gone.g, 1);  // teleported, or come back
  CHECK(gone.shoot(kAside) == 0);
}

TEST(a_missile_meets_everyone_where_he_is) {
  Match m(1);
  m.arm(gc::kQ3PlasmaGun);
  m.frame(20);
  CHECK(m.shoot(kAside) == 0);
  m.frame(10);
  CHECK(m.g.ents[1].health > kHealth - 10);  // what is over 100 runs down by itself
}
