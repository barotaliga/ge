// THE CREATURES' ATTACKS (classic/creature_moves.hpp, client/effects/creature_fx.hpp): every row of
// the games' tables names an effect the engine has and frames in order; a spot is the model's
// nearest corner, followed through its poses; a wind-up runs over its row's frames and lets go
// after the last, and a creature hurt out of it stops at once; a glob takes its model's place,
// lands once when it comes to rest and leaves its splat on the wall; a tongue goes on until it is
// not told.
//
// ge:summary Tests: the creatures' rows, a spot on the pose, wind-ups, globs landing, tongues
// ge:keywords test creatures monsters creature_moves nearest_corner posed_spot fly_glob land_splat
// ge:keywords hold_tether step_fx_creatures gather swipe
// ge:skill render shooter testing
#include <algorithm>
#include <cmath>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "bsp/map.hpp"
#include "bsp/write.hpp"
#include "check.hpp"
#include "shooters_edge/client/effects/world_fx.hpp"
#include "shooters_edge/client/effects/world_fx_internal.hpp"
#include "shooters_edge/client/listen/listen.hpp"
#include "shooters_edge/games/q1/defs/q1_creature_moves.hpp"
#include "shooters_edge/games/q2/defs/q2_creature_moves.hpp"

namespace cl = shooters_edge::client;
namespace fx = shooters_edge::effects;
namespace gc = ge::classic;
namespace gr = ge::render;
namespace br = ge::bsp;
namespace sh = ge::shooter;

namespace {

// What the engine has under a row's name, by what the row does.
const void* look_of(const gc::CreatureMove& m) {
  using Does = gc::CreatureDoes;
  const std::string_view name = m.look;
  if (m.does == Does::gather) return gr::gather_look(name);
  if (m.does == Does::swing) return gr::swipe_look(name);
  if (m.does == Does::hold) return gr::glob_look(name);
  if (m.does == Does::tear) return gr::splat_look(name);
  return gr::tether_look(name);
}

// A row's fault in words; empty for a sound one.
std::string fault_of(const gc::CreatureMove& m) {
  if (look_of(m) == nullptr) return "no effect is named " + std::string(m.look);
  if (m.first < 0 || m.last < m.first) return "its frames run backwards";
  if (m.scale <= 0 || m.lead < 0) return "a size or a lead below nothing";
  const bool two_ends = m.does == gc::CreatureDoes::swing || m.does == gc::CreatureDoes::reach;
  const bool one_spot = m.a.frame == m.b.frame && std::equal(m.a.at, m.a.at + 3, m.b.at);
  return two_ends && one_spot ? "an edge about one spot draws nothing" : "";
}

template <size_t N>
void check_table(const gc::CreatureMove (&rows)[N]) {
  std::string faults;
  for (const auto& row : rows)
    if (const std::string fault = fault_of(row); !fault.empty())
      faults += std::string(row.model) + ": " + fault + "\n";
  CHECK_MSG(faults.empty(), faults);
}

constexpr float kU = float(br::kUnitM);

// A hall, and one creature in it: the scrag's model name on a triangle of three corners, 16 frames,
// its middle corner 20 units ahead and rising a unit a frame.
struct Stage {
  std::unique_ptr<cl::LoadedMap> map;
  cl::WorldModels models;
  cl::FxScene scene;
  cl::FxState state;
  cl::FxFrame out;
  Stage() {
    std::vector<uint8_t> bytes;
    std::string error;
    CHECK_MSG(br::write_bsp(br::sample_fixture(), br::Family::v29, &bytes, &error), error);
    map = cl::map_from_bytes(bytes, "halls", error);
    CHECK_MSG(map != nullptr, error);
    scene.map = map.get();
    gr::MorphModel shape;
    for (int f = 0; f < 16; ++f)
      shape.positions.push_back({0, 0, 0, 20 * kU, float(f) * kU, 0, 0, 0, 9 * kU});
    shape.normals = shape.positions;
    models.shapes.push_back(shape);
    models.kinds.resize(2);
    models.kinds[1].is = cl::ModelKind::Is::alias;
    models.kinds[1].path = "progs/wizard.mdl";
    models.kinds[1].first = 0;
    for (uint32_t f = 0; f < 16; ++f) {
      models.kinds[1].frames.first.push_back(f);
      models.kinds[1].frames.count.push_back(1);
      models.kinds[1].frames.ends.push_back({0.1f});
    }
    state.models = &models;
    state.on.monsters = true;
  }
  void step(int frame, double t, int skin = 0) {
    out = {};
    if (frame >= 0) {
      cl::Placed p;
      p.entity = 5;
      p.modelindex = 1;
      p.frame = frame;
      p.skin = skin;
      out.models.push_back(p);
    }
    cl::step_fx_creatures(scene, state, t, out);
  }
};

}  // namespace

TEST(every_row_names_an_effect_the_engine_has_and_frames_in_order) {
  check_table(gc::q1_creatures::kMoves);
  check_table(gc::q2_creatures::kMoves);
}

TEST(a_spot_is_the_nearest_corner_and_none_when_the_model_is_another) {
  Stage s;
  const gr::MorphModel& shape = s.models.shapes[0];
  CHECK(cl::nearest_corner(shape, {4, {21, 0, 4}}) == 1);
  CHECK(cl::nearest_corner(shape, {4, {60, 0, 4}}) == -1);   // nothing within a hand
  CHECK(cl::nearest_corner(shape, {40, {21, 0, 4}}) == -1);  // no such frame
  CHECK(cl::nearest_corner(shape, {}) == -1);                // the muzzle: no corner
}

TEST(a_corner_is_followed_where_the_body_stands_and_turns) {
  Stage s;
  cl::Placed p;
  p.entity = 5;
  p.modelindex = 1;
  p.frame = 10;
  p.origin = {100, 50, 0};
  p.angles = {0, 90, 0};  // facing the map's +y
  double at[3];
  CHECK(cl::posed_spot(s.models, p, 1.0, 1, at));
  CHECK(std::abs(at[0] - 100 * br::kUnitM) < 1e-3);
  CHECK(std::abs(at[1] - 10 * br::kUnitM) < 1e-3);
  CHECK(std::abs(at[2] - 70 * br::kUnitM) < 1e-3);
}

TEST(a_wind_up_runs_over_its_frames_lets_go_after_them_and_stops_when_he_is_hurt) {
  const gc::CreatureMove* row = nullptr;
  for (const gc::CreatureMove& m : gc::q1_creatures::kMoves)
    if (row == nullptr && m.model == "progs/wizard.mdl") row = &m;
  CHECK(row != nullptr && row->does == gc::CreatureDoes::gather);
  Stage s;
  gr::MorphModel& shape = s.models.shapes[0];
  double at[3];
  br::to_engine(row->a.at, at);
  shape.positions.assign(size_t(row->last + 20),
                         {float(at[0]), float(at[1]), float(at[2]), 0, 0, 0, 0, 0, 0});
  shape.normals = shape.positions;
  s.step(row->first - 1, 5);
  CHECK(s.out.creatures.gathers.empty());
  s.step(row->first, 5.1);
  CHECK(s.out.creatures.gathers.size() == size_t(1));
  const gr::Gather g = s.out.creatures.gathers[0];
  CHECK(g.look->id == row->look && g.age_s < 0.05f);
  CHECK(std::abs(g.lasts_s - 0.1f * float(row->last - row->first + 1)) < 1e-5f);
  CHECK(std::abs(g.a[1] - at[1]) < 1e-3);
  s.step(row->first + 1, 5.2);
  CHECK(s.out.creatures.gathers.size() == size_t(1));
  CHECK(std::abs(s.out.creatures.gathers[0].age_s - 0.1f) < 1e-3f);
  Stage hurt;
  hurt.models.shapes = s.models.shapes;
  hurt.step(row->first, 5.1);
  hurt.step(0, 5.15);  // hurt out of it
  CHECK(hurt.out.creatures.gathers.empty());
  s.step(row->last, 5.1 + 0.1 * (row->last - row->first));
  s.step(-1, 5.1 + 0.1 * (row->last - row->first) + gr::kGatherLetGo / 2);
  CHECK(s.out.creatures.gathers.size() == size_t(1));  // letting go
  CHECK(s.out.creatures.gathers[0].age_s > s.out.creatures.gathers[0].lasts_s - 1e-4f);
  s.step(-1, 7);
  CHECK(s.out.creatures.gathers.empty());
}

TEST(a_row_tied_to_a_skin_waits_until_the_body_wears_it) {
  const gc::CreatureMove* row = nullptr;
  for (const gc::CreatureMove& m : gc::q1_creatures::kMoves)
    if (m.skin > 0) row = &m;
  CHECK(row != nullptr && row->model == "progs/eel2.mdl");
  Stage s;
  s.models.kinds[1].path = row->model;
  double at[3];
  br::to_engine(row->a.at, at);
  gr::MorphModel& shape = s.models.shapes[0];
  shape.positions.assign(size_t(row->last + 1),
                         {float(at[0]), float(at[1]), float(at[2]), 0, 0, 0, 0, 0, 0});
  shape.normals = shape.positions;
  shape.indices = {0, 1, 2};
  s.step(row->first, 5);
  CHECK(s.out.creatures.gathers.empty());
  s.step(row->first, 5.1, row->skin);
  CHECK(s.out.creatures.gathers.size() == size_t(1));
}

// The mission packs' coloured blast, of the game with no module of its own: a ball of fire in the
// look of now, the specks of its colours and a light in the classic one.
TEST(a_coloured_blast_burns_as_a_ball_and_as_specks_in_the_classic_look) {
  constexpr int kColouredBlast = 12, kFires = 228, kShades = 5;
  const cl::ClientModule* none = nullptr;
  const cl::FxModule& own = cl::fx_of(none);
  CHECK(own.of_programs);
  for (const bool now : {true, false}) {
    Stage s;
    s.state.on.monsters = s.state.on.explosions = now;
    cl::Effect e;
    e.kind = cl::EffectKind::explosion;
    e.code = kColouredBlast;
    e.colour = kFires;
    e.count = kShades;
    const double p[3] = {0, 0, 0};
    const cl::FxHit hit = {s.scene, e, p, {}, nullptr, nullptr, nullptr, nullptr};
    CHECK(own.effect(cl::FxStage::blast, hit, s.state, 5, s.out));
    CHECK(s.state.blasts.empty() != now && s.state.mains.empty() != now);
    CHECK(s.state.lit.empty() == now && !s.out.births.empty());
  }
}

TEST(a_glob_takes_its_models_place_and_lands_once_when_it_comes_to_rest) {
  Stage s;
  const double way[3] = {1, 0, 0};
  int landed = 0;
  for (int i = 0; i < 40; ++i) {
    const double t = 5 + i * 0.02;
    s.out = {};
    cl::Placed model;
    model.entity = 9;
    s.out.models.push_back(model);
    const double at[3] = {1 + 0.1 * std::min(i, 10), 1, 1};
    landed += cl::fly_glob(s.state, s.out, 9, fx::MonsterShot::flesh, at, way, 5, t);
    CHECK(s.out.models.empty());
    CHECK(s.out.creatures.globs.size() == size_t(i > 0 && landed == 0));
    cl::step_fx_creatures(s.scene, s.state, t, s.out);
  }
  CHECK(landed == 1);
  // Taken away: forgotten, its drops down.
  s.step(-1, 12);
  CHECK(s.state.creatures.thrown.empty() && s.out.creatures.globs.empty());
}

TEST(what_a_hand_holds_stays_in_it_until_the_shot_leaves_from_there) {
  const gc::CreatureMove* row = nullptr;
  for (const gc::CreatureMove& m : gc::q1_creatures::kMoves)
    if (row == nullptr && m.model == "progs/shalrath.mdl" && m.does == gc::CreatureDoes::hold)
      row = &m;
  CHECK(row != nullptr);
  Stage s;
  s.models.kinds[1].path = "progs/shalrath.mdl";
  double spot[3];
  br::to_engine(row->a.at, spot);
  gr::MorphModel& shape = s.models.shapes[0];
  shape.positions.assign(size_t(row->last + 20),
                         {float(spot[0]), float(spot[1]), float(spot[2]), 0, 0, 0, 0, 0, 0});
  shape.normals = shape.positions;
  double t = 5;
  for (int frame = row->first; frame <= row->last; ++frame, t += 0.1) s.step(frame, t);
  // The game throws a frame late: it is still in the hand.
  s.step(row->last + 1, t);
  CHECK(s.out.creatures.globs.size() == size_t(1));
  const double born[3] = {spot[0] + 1, spot[1] - 0.5, spot[2]}, far[3] = {40, 0, 0};
  double hand[3] = {}, held = 0;
  CHECK(!cl::leave_hand(s.state, fx::MonsterShot::acid, born, t, hand, &held));  // another's stuff
  CHECK(!cl::leave_hand(s.state, fx::MonsterShot::void_ball, far, t, hand, &held));
  CHECK(cl::leave_hand(s.state, fx::MonsterShot::void_ball, born, t, hand, &held));
  CHECK(std::abs(hand[0] - spot[0]) < 1e-3 && std::abs(hand[1] - spot[1]) < 1e-3);
  CHECK(
      !cl::leave_hand(s.state, fx::MonsterShot::void_ball, born, t, hand, &held));  // it holds one
  CHECK(std::abs(held - 0.1 * (row->last + 1 - row->first)) < 1e-6);
  s.step(row->last + 1, t + 0.02);
  CHECK(s.out.creatures.globs.empty());
}

TEST(what_a_glob_was_made_of_lies_on_the_wall_it_flew_into) {
  Stage s;
  const double way[3] = {1, 0, 0};
  // A step short of the hall's east wall.
  const sh::Vec3f from = {200, 100, 100};
  const sh::HullTrace tr =
      sh::trace_hull(s.map->bsp.world.models[0].hulls[0], from, {900, 100, 100});
  CHECK(tr.fraction < 1 && !tr.startsolid);
  sh::Vec3f at = tr.endpos;
  at.x -= 3;
  cl::land_splat(s.scene, s.state, fx::MonsterShot::acid, at, way, 5, s.out);
  CHECK(s.out.creatures.splats.size() == size_t(1));
  const gr::Splat& p = s.out.creatures.splats[0];
  CHECK(p.look->id == "splat.acid" && !p.on_body);
  CHECK(p.normal[0] < -0.99);
  CHECK(std::abs(p.at[0] - tr.endpos.x * br::kUnitM) < 0.02);
  // In the middle of the hall it struck a body: only what it throws.
  cl::land_splat(s.scene, s.state, fx::MonsterShot::acid, from, way, 5, s.out);
  CHECK(s.out.creatures.splats[1].on_body);
}

TEST(a_tongue_goes_on_until_it_is_not_told_and_then_snaps_back) {
  Stage s;
  const double from[3] = {0, 1, 0}, to[3] = {4, 1, 0};
  for (int i = 0; i < 5; ++i) {
    cl::hold_tether(s.state, 5, "tether.tongue", from, to, 5 + i * 0.1);
    s.step(-1, 5 + i * 0.1);
    CHECK(s.out.creatures.tethers.size() == size_t(1));
    CHECK(s.out.creatures.tethers[0].gone_s == 0);
  }
  s.step(-1, 5.7);
  CHECK(s.out.creatures.tethers.size() == size_t(1) && s.out.creatures.tethers[0].gone_s > 0);
  s.step(-1, 6.5);
  CHECK(s.out.creatures.tethers.empty());
}

TEST(a_beam_leaves_the_barrel_that_drew_its_charge_in) {
  const gc::CreatureMove* row = nullptr;
  for (const gc::CreatureMove& m : gc::q2_creatures::kMoves)
    if (m.model == "models/monsters/soldierh/tris.md2") row = &m;
  CHECK(row != nullptr && row->does == gc::CreatureDoes::gather);
  Stage s;
  s.models.kinds[1].path = row->model;
  double spot[3];
  br::to_engine(row->a.at, spot);
  gr::MorphModel& shape = s.models.shapes[0];
  shape.positions.assign(size_t(row->last + 20),
                         {float(spot[0]), float(spot[1]), float(spot[2]), 0, 0, 0, 0, 0, 0});
  shape.normals = shape.positions;
  const double head[3] = {spot[0] - 0.5, spot[1] + 0.8, spot[2]}, far[3] = {40, 0, 0};
  double at[3] = {};
  CHECK(!cl::leave_barrel(s.state, head, 5, at));
  double t = 5;
  for (int frame = row->first; frame <= row->last + 8; ++frame, t += 0.1) s.step(frame, t);
  CHECK(s.out.creatures.gathers.empty());  // long spent, and the gun still fires
  CHECK(cl::leave_barrel(s.state, head, t, at));
  CHECK(std::abs(at[0] - spot[0]) < 1e-3 && std::abs(at[1] - spot[1]) < 1e-3);
  CHECK(!cl::leave_barrel(s.state, far, t, at));
  s.step(-1, t + 1);
  CHECK(!cl::leave_barrel(s.state, head, t + 1, at));
}

TEST(a_grip_grows_out_of_the_body_where_its_row_says_and_as_the_row_says) {
  const gc::CreatureMove* row = nullptr;
  for (const gc::CreatureMove& m : gc::q2_creatures::kMoves)
    if (m.does == gc::CreatureDoes::grip) row = &m;
  CHECK(row != nullptr);
  Stage s;
  s.models.kinds[1].path = row->model;
  double spot[3];
  br::to_engine(row->a.at, spot);
  gr::MorphModel& shape = s.models.shapes[0];
  shape.positions.assign(size_t(row->last + 1),
                         {float(spot[0]), float(spot[1]), float(spot[2]), 0, 0, 0, 0, 0, 0});
  shape.normals = shape.positions;
  const double from[3] = {spot[0] + 0.5, spot[1], spot[2]}, to[3] = {spot[0] + 4, spot[1], spot[2]};
  cl::hold_tether(s.state, 5, "tether.tongue", from, to, 5);
  s.step(row->first, 5);
  CHECK(s.out.creatures.tethers.size() == size_t(1));
  const gr::Tether& out = s.out.creatures.tethers[0];
  CHECK(out.look->id == row->look);
  CHECK(out.from[0] < spot[0] && out.from[0] > spot[0] - 0.3);  // inside it, on his far side
}

TEST(with_the_switch_off_nothing_is_drawn_or_kept) {
  Stage s;
  const double from[3] = {0, 1, 0}, to[3] = {4, 1, 0};
  cl::hold_tether(s.state, 5, "tether.tongue", from, to, 5);
  s.state.on.monsters = false;
  s.step(3, 5);
  CHECK(s.out.creatures.tethers.empty() && s.state.creatures.held.empty());
}
