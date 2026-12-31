// Tests: where monsters' shots start in Quake's campaign (games/shooters_edge/games/q1/defs/
// q1_muzzles.hpp, games/q1/server/rules_campaign*.cpp): each of Quake's own from the place measured
// on the original game, and each of Quake II's mixed in (classic remix's `cr_monsters q2`) from its
// own gun as in Quake II, none from its eye.
//
// ge:summary Tests: monsters' muzzles in Quake's campaign, Quake's own and Quake II's mixed in
// ge:keywords test q1 monster muzzle gun-place shot-start campaign cr_monsters remix
// ge:skill shooter quakec testing
#include "shooters_edge/games/q1/defs/q1_muzzles.hpp"

#include <cmath>
#include <string>
#include <utility>
#include <vector>

#include "check.hpp"
#include "core/libm/libm.hpp"
#include "core/math.hpp"
#include "quakec/vm.hpp"
#include "shooters_edge/games/q1/server/campaign.hpp"
#include "shooters_edge/games/q1/server/mod_match.hpp"
#include "shooters_edge/server/baseline_mod.hpp"
#include "shooters_edge/sim/qc_program.hpp"
#if SE_BUILT_Q2
#include "shooters_edge/games/q2/defs/q2_muzzles.hpp"
#endif

namespace gc = ge::classic;
namespace pg = ge::quakec;
namespace sh = ge::shooter;
namespace sv = shooters_edge::server;

namespace {

using Place = gc::Q1Muzzle;  // ahead, right and up of the monster

const pg::Progs& native() {
  static const pg::Progs p = [] {
    pg::Progs out;
    std::string error;
    if (!sv::campaign_mod(out, error)) out = {};
    return out;
  }();
  return p;
}

struct Stand {
  std::string kind;
  int x = 160;  // where it stands; the player at -416
};

// `ctx` a Stand: its monster faces the player down the hall.
bool hall(void* ctx, const std::string& /*name*/, sv::MapSpec& out, std::string& /*error*/) {
  const Stand& stand = *static_cast<const Stand*>(ctx);
  out.models = sv::arena_models();
  out.entities =
      "{\n\"classname\" \"worldspawn\"\n}\n"
      "{\n\"classname\" \"info_player_start\"\n\"origin\" \"-416 0 24\"\n\"angle\" \"0\"\n}\n"
      "{\n\"classname\" \"" +
      stand.kind + "\"\n\"origin\" \"" + std::to_string(stand.x) +
      " 0 40\"\n\"angle\" \"180\"\n}\n";
  return true;
}

// The places the first `want` missiles of `stand`'s monster start from, as it faces, over at most
// 90 s.
std::vector<Place> shots(Stand stand, size_t want) {
  sv::Campaign c;
  sv::CampaignOptions co;
  co.server.loop.max_edicts = 256;
  co.load = &hall;
  co.load_ctx = &stand;
  co.settings = {"deathmatch 0", "coop 0", "skill 1"};
  std::string error;
  std::vector<Place> out;
  CHECK_MSG(sv::campaign_new_game(c, native(), co, "hall", error), error);
  if (!error.empty()) return out;
  sv::campaign_join(c, 0, "player");
  std::vector<bool> flying(256, false);
  for (int i = 0; i < 72 * 90 && out.size() < want; i++) {
    const double before = c.server->world.time;
    CHECK_MSG(sv::campaign_frame(c, nullptr, 0, error), error);
    const auto& ents = c.server->world.entities;
    size_t body = 2;  // the one monster
    while (body < ents.size() && (ents[body].free || ents[body].health <= 0)) body++;
    if (body >= ents.size()) break;
    const auto dt = static_cast<float>(c.server->world.time - before);
    for (size_t e = 2; e < ents.size() && e < flying.size(); e++) {
      const bool is = e != body && !ents[e].free && sh::length(ents[e].velocity) > 100;
      if (is && !flying[e]) {
        const auto& m = ents[body];
        // Back by the step it has flown in the frame it left.
        const sh::Vec3f d = ents[e].origin - ents[e].velocity * dt - m.origin;
        const double yaw = double(m.angles.y) * ge::core::kPi / 180;
        const auto cx = static_cast<float>(ge::core::libm::cos(yaw));
        const auto sy = static_cast<float>(ge::core::libm::sin(yaw));
        out.push_back({d.x * cx + d.y * sy, d.x * sy - d.y * cx, d.z});
      }
      flying[e] = is;
    }
  }
  return out;
}

bool same(const Place& a, const Place& b) {
  return std::abs(a.ahead - b.ahead) < 0.5f && std::abs(a.right - b.right) < 0.5f &&
         std::abs(a.up - b.up) < 0.5f;
}

std::string text(const Place& p) {
  return std::to_string(p.ahead) + " " + std::to_string(p.right) + " " + std::to_string(p.up);
}

}  // namespace

TEST(quakes_own_monsters_shoot_from_where_the_original_does) {
  struct Row {
    const char* kind;
    size_t shots;
  };
  for (const Row& w :
       {Row{"monster_enforcer", 2}, Row{"monster_ogre", 1}, Row{"monster_wizard", 2},
        Row{"monster_zombie", 1}, Row{"monster_shalrath", 1}, Row{"monster_hell_knight", 1}}) {
    const std::vector<Place> got = shots({w.kind}, w.shots);
    CHECK_MSG(got.size() >= w.shots, w.kind);
    for (size_t i = 0; i < got.size() && i < w.shots; i++) {
      const gc::Q1ShotPlace want = gc::q1_muzzle(w.kind, static_cast<int>(i));
      CHECK(want.known);
      CHECK_MSG(same(got[i], want.at), std::string(w.kind) + ": " + text(got[i]));
    }
  }
  CHECK(!gc::q1_muzzle("monster_dog").known);
}

#if SE_BUILT_Q2  // Quake II's monsters, mixed in
TEST(q2_monsters_in_quakes_campaign_shoot_from_their_own_guns) {
  struct Row {
    const char* kind;
    std::vector<int> values;  // the flash values whose places its missiles may leave from
    int x = 160;
  };
  const std::vector<Row> rows = {
      {"monster_soldier_light", {39, 40, 83, 92, 98}},
      {"monster_gunner", {53}},
      {"monster_chick", {57}},
      {"monster_flyer", {58, 59}},
      {"monster_medic", {60}},
      {"monster_hover", {62}},
      {"monster_floater", {82}},
      {"monster_tank", {1, 2, 3, 23, 24, 25}, -80},
      {"monster_tank_commander", {1, 2, 3, 23, 24, 25}, -80},
  };
  for (const Row& w : rows) {
    const std::vector<Place> got = shots({w.kind, w.x}, 3);
    CHECK_MSG(got.size() >= 3, std::string(w.kind) + " " + std::to_string(got.size()));
    size_t used = 0;
    for (const int v : w.values) {
      const gc::Q2Muzzle g = gc::q2_muzzle(v);
      bool one = false;
      for (const Place& p : got) one = one || same(p, {g.ahead, g.right, g.up});
      used += one ? 1 : 0;
    }
    for (const Place& p : got) {
      bool own = false;
      for (const int v : w.values) {
        const gc::Q2Muzzle g = gc::q2_muzzle(v);
        own = own || same(p, {g.ahead, g.right, g.up});
      }
      CHECK_MSG(own, std::string(w.kind) + ": " + text(p));
    }
    // Barrels fired in turn: a tank's three, a flyer's two.
    if (w.values.size() == 6) CHECK_MSG(used == 3, w.kind);
    if (w.values.size() == 2) CHECK_MSG(used == 2, w.kind);
  }
}
#endif
