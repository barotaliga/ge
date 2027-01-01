// A figure killed outright under v_ragdoll
// (games/shooters_edge/client/effects/world_fx_corpses.cpp's `claim_server_gibs`): the head and the
// pieces its game threw are hidden while a body of ours is torn in their place, and shown again
// when there was no room to make one, so nobody vanishes; and two killed side by side each keep
// their own. A body its game takes away as the pieces come, instead of turning it into one, is torn
// the same.
//
// ge:summary Tests v_ragdoll's hidden gibs: given back when no body of ours could be torn
// ge:keywords test claim_server_gibs gib gibs vanish vanished-body v_ragdoll burst_now torn_asked
// ge:skill shooter
// ge:test tests/shooters_edge_gib_claims_test.cpp
#include <future>
#include <initializer_list>
#include <utility>
#include <vector>

#include "check.hpp"
#include "shooters_edge/client/effects/world_fx.hpp"
#include "shooters_edge/client/figures/fallen_figures.hpp"
#include "shooters_edge/client/world/world_models.hpp"
#include "shooters_edge_fallen_support.hpp"

namespace {

namespace cl = shooters_edge::client;

constexpr int kSoldier = 1, kHead = 2, kGib = 3;

// The figures `alive` drawn in the last frame, then their gibs in this one.
struct Scene {
  cl::WorldModels models;
  cl::FxModule module;
  cl::FxScene scene;
  cl::FxState state;
  cl::FxFrame frame;
  double t = 1;

  Scene(std::initializer_list<int> alive) {
    models.kinds.resize(4);
    models.kinds[kHead].flags = models.kinds[kGib].flags = shooters_edge::effects::kTrailGib;
    std::promise<std::shared_ptr<const cl::Makeup>> made;
    made.set_value(ge::test::man().makeup);
    models.kinds[kSoldier].makeup = made.get_future().share();
    models.fallen.pool.first = 0;  // there is room to draw a body
    models.fallen.pool.verts = models.fallen.pool.indices = 1u << 16;
    for (const int entity : alive) {
      models.fallen.living[entity].placed.modelindex = kSoldier;
    }
    state.models = &models;
    state.on.ragdolls = true;
    scene.game_fx = &module;
  }
  void place(int entity, int modelindex, float x) {
    cl::Placed p;
    p.entity = entity;
    p.modelindex = modelindex;
    p.origin = {x, 0, 0};
    scene.models.push_back(p);
  }
  void step() {
    frame.models = scene.models;
    cl::claim_server_gibs(scene, state, t, frame);
    t += 1.0 / 60;
  }
  // The drawer makes a body for `entity`, as it does when its model has room.
  void tear(int entity) {
    cl::Fallen b;
    b.used = b.burst = true;
    b.entity = entity;
    models.fallen.bodies.bodies.push_back(std::move(b));
    models.fallen.living.erase(entity);
  }
  bool shown(int entity) const {
    for (const cl::Placed& p : frame.models)
      if (p.entity == entity) return true;
    return false;
  }
};

}  // namespace

TEST(a_gibbed_figures_pieces_are_hidden_only_while_a_body_is_torn_in_their_place) {
  for (const bool room : {true, false}) {
    Scene s({9});
    s.place(9, kHead, 0);
    s.place(20, kGib, 4);
    s.step();
    CHECK(s.frame.burst_now.size() == 1 && s.frame.burst_now[0] == 9);
    CHECK(!s.shown(9) && !s.shown(20));
    if (room) s.tear(9);
    s.models.fallen.living.clear();
    s.place(21, kGib, 8);  // one more of its pieces a frame later
    for (int n = 0; n < 3; n++) {
      s.step();
      CHECK_MSG(s.shown(9) == !room && s.shown(20) == !room && s.shown(21) == !room,
                room ? "torn: the game's pieces show too" : "no room: he vanished");
    }
  }
}

TEST(of_two_gibbed_side_by_side_the_one_with_no_room_keeps_its_own_pieces) {
  Scene s({9, 10});
  s.place(9, kHead, 0);
  s.place(10, kHead, 60);
  s.place(20, kGib, 5);
  s.place(21, kGib, 55);
  s.step();
  CHECK(s.frame.models.empty());
  s.tear(9);
  s.models.fallen.living.clear();
  s.step();
  CHECK(!s.shown(9) && !s.shown(20));
  CHECK(s.shown(10) && s.shown(21));
}

TEST(a_body_taken_away_as_its_pieces_come_is_torn_in_their_place) {
  for (const bool near : {true, false}) {
    Scene s({9});
    s.place(9, kSoldier, 0);
    s.step();
    CHECK(s.frame.burst_now.empty() && s.shown(9));
    s.scene.models.clear();  // the game takes the body away and throws new things
    const float x = near ? 10.f : 400.f;
    s.place(20, kGib, x);
    s.place(21, kGib, x + 5);
    s.step();
    CHECK_MSG((s.frame.burst_now == std::vector<int>(near ? 1 : 0, 9)),
              near ? "torn as his pieces came" : "gone, another's pieces far off");
    CHECK(s.shown(20) == !near && s.shown(21) == !near);
    if (near) s.tear(9);
    s.step();
    CHECK(s.frame.burst_now.empty());  // once
    CHECK(s.shown(20) == !near && s.shown(21) == !near);
  }
}

// Two frames of a floor with a man dead on it and another alive beside him, the list empty in the
// second (neither is drawn there yet): what the figures remember when the recording's count of
// jumps is `jumps` then.
struct Remembered {
  int bodies = 0, living = 0;
};
Remembered after_a_frame(uint32_t jumps) {
  Scene s({7});
  ge::test::Floor floor;
  cl::FallenWorld world;
  world.hull = &floor.hull;
  cl::FallenFigures& f = s.models.fallen;
  s.models.shapes.resize(1);
  f.looks.resize(size_t(cl::kFallenPlaces));
  for (cl::FallenLook& look : f.looks) look.rest = 0;
  ge::test::drop_man(f.bodies, world, {0, 0.01, 0}, s.t);
  f.living[7].now.t = s.t;
  const double eye[3] = {0, 1, 0};
  const ge::bsp::Map map;
  cl::fall_models(nullptr, s.models, map, {},
                  {.world = &world, .gibbed = {}, .t = s.t + 0.01, .eye = eye, .jumps = jumps});
  Remembered r{.living = int(f.living.size())};
  for (const cl::Fallen& b : f.bodies.bodies) r.bodies += b.used;
  return r;
}

TEST(a_recordings_jump_leaves_no_body_and_no_pose_behind) {
  const Remembered on = after_a_frame(0), jumped = after_a_frame(1);
  CHECK(on.bodies == 1 && on.living == 1);  // the next frame of the same moment knows them both
  CHECK(jumped.bodies == 0 && jumped.living == 0);
}
