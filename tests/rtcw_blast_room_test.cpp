// Return to Castle Wolfenstein's blasts felt by the level and those in it: a grenade beside a wall,
// a man on his feet and one who has fallen, and two who watch the same fight and are shown the same
// fire.
//
// ge:summary Tests: this game's blasts bend round walls and the standing, alike for every viewer
// ge:keywords rtcw return-to-castle-wolfenstein blast-room blast-seed explosion fairness test
// ge:keywords rtcw_shared_fx game_figures r_explosions_bend two-viewers
// ge:skill shooter render testing

#include <algorithm>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "bsp/write.hpp"
#include "check.hpp"
#include "render/explosion.hpp"
#include "shooters_edge/client/demos/demo_fx.hpp"
#include "shooters_edge/client/demos/demo_video.hpp"
#include "shooters_edge/client/effects/world_fx.hpp"
#include "shooters_edge/client/listen/listen.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_scene.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_shared_fx.hpp"

namespace {

namespace br = ge::bsp;
namespace cl = shooters_edge::client;
namespace gr = ge::render;

// A room of 512 by 512 units, 256 high.
std::unique_ptr<cl::LoadedMap> room() {
  constexpr float kFar = 528, kEdge = -16, kIn = 512, kHigh = 256;
  const float boxes[][2][3] = {
      {{kEdge, kEdge, kEdge}, {kFar, kFar, 0}}, {{kEdge, kEdge, kHigh}, {kFar, kFar, kHigh + 16}},
      {{kEdge, kEdge, 0}, {0, kFar, kHigh}},    {{kIn, kEdge, 0}, {kFar, kFar, kHigh}},
      {{kEdge, kEdge, 0}, {kFar, 0, kHigh}},    {{kEdge, kIn, 0}, {kFar, kFar, kHigh}},
  };
  br::BrushWorld w;
  w.models.resize(1);
  for (const auto& b : boxes) w.models[0].push_back(br::box_brush(b[0], b[1]));
  std::vector<uint8_t> bytes;
  std::string error;
  CHECK_MSG(br::write_brush_world(w, &bytes, &error, br::Family::v46), error);
  auto map = cl::map_from_bytes(bytes, "room", error);
  CHECK_MSG(map != nullptr, error);
  return map;
}

cl::RtcwSceneHit grenade(int32_t entity, float x, float y, float z) {
  cl::RtcwSceneHit h;
  h.kind = cl::RtcwHitKind::kGrenade;
  h.entity = entity;
  h.at[0] = x, h.at[1] = y, h.at[2] = z;
  h.way[2] = 1;
  return h;
}

cl::RtcwSceneFigure man(int32_t entity, float x, float y) {
  cl::RtcwSceneFigure f;
  f.entity = entity;
  f.origin[0] = x, f.origin[1] = y, f.origin[2] = 24;
  return f;
}

// One who watches: what the game told them so far, and the fire of the last blast of it.
struct Viewer {
  explicit Viewer(const cl::LoadedMap* level, int bend_to = 2) : map(level), bend(bend_to) {}

  const cl::LoadedMap* map;
  int bend;
  cl::DemoFx fx;
  cl::FxState state;

  std::vector<gr::Blast> sees(const cl::RtcwScene& scene) {
    cl::rtcw_scene_fx(scene, {}, fx);
    const cl::DemoState play;
    cl::FxScene shared;
    cl::demo_fx_scene(play, fx, map, gr::FrameView{}, shared);
    state.on.explosions = true;
    state.on.explosions_bend = bend;
    state.blasts.clear();
    if (shared.explosions.empty()) return {};
    cl::FxFrame out;
    cl::burn_blast(shared, state, shared.explosions.back(), {}, 1.0, out,
                   shared.explosions.first(shared.explosions.size() - 1));
    return state.blasts;
  }
};

bool same(const std::vector<gr::Blast>& a, const std::vector<gr::Blast>& b) {
  return std::ranges::equal(a, b, [](const gr::Blast& p, const gr::Blast& q) {
    return p.seed == q.seed && std::ranges::equal(p.at, q.at) &&
           std::ranges::equal(p.room.wall, q.room.wall) && p.room.body_r == q.room.body_r;
  });
}

}  // namespace

TEST(a_grenade_by_a_wall_feels_it_and_bends_round_the_standing_alone) {
  const auto map = room();
  if (!map) return;
  cl::RtcwScene scene;
  scene.hits = {grenade(70, 256, 20, 40)};
  Viewer wall(map.get());
  const auto burnt = wall.sees(scene);
  CHECK(!burnt.empty() && burnt[0].room.felt && burnt[0].room.body_r == 0);
  if (!burnt.empty()) CHECK(*std::ranges::min_element(burnt[0].room.wall) < 0.6);

  scene.hits = {grenade(70, 256, 256, 30)};
  scene.figures = {man(3, 256, 300)};
  Viewer standing(map.get());
  const auto round_him = standing.sees(scene);
  CHECK(!round_him.empty() && round_him[0].room.body_r > 0);
  scene.figures[0].dead = true;
  Viewer fallen(map.get());
  const auto over_him = fallen.sees(scene);
  CHECK(!over_him.empty() && over_him[0].room.body_r == 0);
}

TEST(two_who_watch_the_same_fight_from_two_places_see_the_same_fire) {
  const auto map = room();
  if (!map) return;
  // One is told of every body and of the first grenade late; the other of none near by.
  for (const int bend : {1, 2}) {
    Viewer one(map.get(), bend), other(map.get(), bend);
    cl::RtcwScene scene;
    scene.figures = {man(3, 256, 300), man(4, 100, 100)};
    scene.time_ms = 1000;
    scene.hits = {grenade(70, 256, 256, 30)};
    const auto first = one.sees(scene);
    scene.time_ms = 1040;
    scene.figures[1].own = true;
    if (bend == 1) scene.figures.erase(scene.figures.begin());
    CHECK(!first.empty() && same(first, other.sees(scene)));
    // A second on the very same spot is another blast, and again the same to both.
    scene.time_ms = 1100;
    scene.hits.push_back(grenade(71, 256, 256, 30));
    const auto second = one.sees(scene);
    scene.time_ms = 1120;
    CHECK(!second.empty() && same(second, other.sees(scene)));
    CHECK(!second.empty() && !first.empty() && second[0].seed != first[0].seed);
  }
}
