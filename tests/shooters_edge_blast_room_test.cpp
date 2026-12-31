// AN EXPLOSION AND WHAT IS ROUND IT (client/effects/world_fx_room.cpp): its seed the same for every
// viewer and on every play of a recording, the room it feels in both brush families, a billow kept
// on its side of a wall, a player beside it felt, one behind a wall never, and none at all under
// r_explosions_bend 1, as the competition rulesets hold it.
//
// ge:summary Tests: an explosion's seed off what was sent, its room, and nobody told of by it
// ge:keywords test blast-room blast-seed sent_seed room_feeler r_explosions_bend fairness billow
// ge:skill render shooter testing
#include <algorithm>
#include <memory>
#include <string>
#include <vector>

#include "bsp/map.hpp"
#include "bsp/write.hpp"
#include "check.hpp"
#include "shooters_edge/app/weapon_fx.hpp"
#include "shooters_edge/client/effects/world_fx.hpp"
#include "shooters_edge/client/effects/world_fx_internal.hpp"
#include "shooters_edge/client/listen/listen.hpp"
#include "shooters_edge/client/world/world_models.hpp"

namespace cl = shooters_edge::client;
namespace br = ge::bsp;
namespace gr = ge::render;
namespace sh = ge::shooter;
namespace in = shooters_edge::client::detail::world_fx;

namespace {

// The fixture's hall in brushes, for the families whose fixture map only draws: 512 by 384 units
// and 256 high; model 1 a door, 32 thick, standing 100 units from the hall's middle.
bool brush_hall(br::Family family, std::vector<uint8_t>* bytes, std::string* error) {
  const float boxes[][2][3] = {
      {{-16, -16, -16}, {528, 400, 0}}, {{-16, -16, 256}, {528, 400, 272}},
      {{-16, -16, 0}, {0, 400, 256}},   {{512, -16, 0}, {528, 400, 256}},
      {{-16, -16, 0}, {528, 0, 256}},   {{-16, 384, 0}, {528, 400, 256}},
  };
  br::BrushWorld w;
  w.models.resize(2);
  for (const auto& b : boxes) w.models[0].push_back(br::box_brush(b[0], b[1]));
  const float lo[3] = {356, 100, 0}, hi[3] = {388, 284, 256};
  w.models[1].push_back(br::box_brush(lo, hi));
  return br::write_brush_world(w, bytes, error, family);
}

struct Stage {
  std::unique_ptr<cl::LoadedMap> map;
  cl::FxScene scene;
  cl::FxState state;
  cl::FxFrame out;
  explicit Stage(br::Family family = br::Family::v29) {
    std::vector<uint8_t> bytes;
    std::string error;
    CHECK_MSG(family == br::Family::v29
                  ? br::write_bsp(br::sample_fixture(), family, &bytes, &error)
                  : brush_hall(family, &bytes, &error),
              error);
    map = cl::map_from_bytes(bytes, "halls", error);
    CHECK_MSG(map != nullptr, error);
    scene.map = map.get();
    state.on.explosions = true;
  }
  // The blast at `at`, its main ball first.
  std::vector<gr::Blast> burn(const sh::Vec3f& at, std::vector<sh::Vec3f> before = {}) {
    state.blasts.clear();
    cl::burn_blast(scene, state, at, {}, 1.0, out, before);
    return state.blasts;
  }
};

double nearest_wall(const gr::BlastRoom& r) {
  double w = gr::kOpenM;
  for (const double v : r.wall) w = std::min(w, v);
  return w;
}

constexpr sh::Vec3f kCorner = {500, 372, 40};  // 12 units from the hall's east and north walls

}  // namespace

TEST(two_viewers_and_a_second_play_give_a_blast_one_seed) {
  Stage a, b;
  if (!a.map || !b.map) return;
  b.state.seed = 977;  // what else this one's client has drawn so far
  const std::vector<sh::Vec3f> before = {{100, 100, 30}, kCorner, {90, 80, 30}};
  const auto one = a.burn(kCorner, before), other = b.burn(kCorner, before);
  CHECK(!one.empty() && one.size() == other.size());
  for (size_t i = 0; i < std::min(one.size(), other.size()); ++i)
    CHECK(one[i].seed == other[i].seed);
  // The place as the wire has it, in eighths: a server's own copy and a client's are one.
  CHECK(in::sent_seed({}, {100.06f, -20.06f, 3}) == in::sent_seed({}, {100, -20, 3}));
  // A second on the very same spot is another blast, and so is one an eighth of a unit off.
  const std::vector<sh::Vec3f> none = {{1, 2, 3}};
  CHECK(in::sent_seed(before, kCorner) != in::sent_seed(none, kCorner));
  CHECK(in::sent_seed(none, kCorner) == in::sent_seed({}, kCorner));
  CHECK(in::sent_seed({}, {100.125f, -20, 3}) != in::sent_seed({}, {100, -20, 3}));
}

TEST(a_blast_feels_the_walls_and_its_billows_stay_inside_them) {
  for (const br::Family family : {br::Family::v29, br::Family::v38, br::Family::v46}) {
    Stage s(family);
    if (!s.map) return;
    const auto balls = s.burn(kCorner);
    CHECK(balls.size() > 1);
    for (const gr::Blast& b : balls) {
      CHECK(b.room.felt);
      CHECK(b.at[0] < 512 * br::kUnitM && b.at[2] < 384 * br::kUnitM);  // engine x, z: map x, y
    }
    // Both walls of the corner: one it went off against, one square to it.
    CHECK(!balls.empty() && nearest_wall(balls[0].room) < 0.5);
    int close = 0;
    if (!balls.empty())
      for (const double w : balls[0].room.wall) close += w < 0.6 ? 1 : 0;
    CHECK(close >= 2);
    // In the middle of the hall nothing is near but the floor.
    const auto open = s.burn({256, 192, 60});
    close = 0;
    if (!open.empty())
      for (const double w : open[0].room.wall) close += w < 1.4 ? 1 : 0;
    CHECK_MSG(close <= 1, std::to_string(close));
    // r_explosions_bend 0: the struck surface alone.
    s.state.on.explosions_bend = 0;
    CHECK(!s.burn(kCorner)[0].room.felt);
  }
}

TEST(a_blast_feels_a_door_where_it_stands) {
  for (const br::Family family : {br::Family::v38, br::Family::v46}) {
    Stage s(family);
    if (!s.map) return;
    cl::WorldModels models;
    models.brush_of = {0, 1};
    s.state.models = &models;
    constexpr sh::Vec3f kByTheDoor = {340, 192, 60};
    cl::Placed door;
    door.modelindex = 1;
    std::vector<cl::Placed> placed = {door};
    s.scene.models = placed;
    CHECK(nearest_wall(s.burn(kByTheDoor)[0].room) < 0.6);
    placed[0].origin.z = 300;  // drawn up
    s.scene.models = placed;
    CHECK(nearest_wall(s.burn(kByTheDoor)[0].room) > 0.6);
  }
}

TEST(a_blast_bends_round_a_player_in_the_open_and_tells_of_nobody_else) {
  Stage s;
  if (!s.map) return;
  constexpr sh::Vec3f kAt = {256, 340, 60};
  s.scene.bodies = {{2, {256, 300, 56}, true}};
  CHECK(s.burn(kAt)[0].room.body_r > 0);
  s.scene.bodies[0].alive = false;
  CHECK(s.burn(kAt)[0].room.body_r == 0);
  // On the other side of the north wall (y 384), as near.
  s.scene.bodies = {{2, {256, 404, 56}, true}};
  CHECK(s.burn(kAt)[0].room.body_r == 0);
  // A competition ruleset's r_explosions_bend 1: the same blast to the bit with him and without.
  s.state.on.explosions_bend = 1;
  s.scene.bodies = {{2, {256, 300, 56}, true}};
  const auto with = s.burn(kAt);
  s.scene.bodies.clear();
  const auto without = s.burn(kAt);
  CHECK(with.size() == without.size() && !with.empty());
  for (size_t i = 0; i < std::min(with.size(), without.size()); ++i) {
    CHECK(with[i].seed == without[i].seed && with[i].room.body_r == 0);
    for (int k = 0; k < 6; ++k) CHECK_BITS(with[i].room.wall[k], without[i].room.wall[k]);
    for (int k = 0; k < 3; ++k) CHECK_BITS(with[i].at[k], without[i].at[k]);
  }
}
