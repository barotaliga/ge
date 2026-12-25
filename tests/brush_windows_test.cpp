// kits/brush/windows.hpp and app/bsp_glass.hpp: a map's windows found by a game's table and planned
// as glass: which names are windows, the panes of a brush model where its entity stands it, painted
// ones beside them, and which of the map's see-through faces are still drawn once glass stands in.
//
// ge:summary Tests a map's windows: names, panes a brush model, the faces its glass takes
// ge:keywords test teleporter portal near_portal window glass pane window_of
// ge:keywords plan_windows runs_left sheet_model
// ge:skill brush testing
#include <array>
#include <cmath>
#include <memory>
#include <string>
#include <vector>

#include "brush/app/bsp_glass.hpp"
#include "brush/app/bsp_living.hpp"
#include "brush/app/bsp_views.hpp"
#include "brush/windows.hpp"
#include "check.hpp"
#include "core/math.hpp"

namespace {

namespace br = ge::brush;
using br::Window;

constexpr br::WindowRow kRows[] = {
    {"window*", Window::clear},
    {"glass/one", Window::mirror},
    {"lit_panel", Window::painted},
};

// A square of 64 units facing +y at `y`, its low corner `x`.
void add_square(br::Map& m, uint32_t texture, float x, float y, float alpha) {
  const auto v = uint32_t(m.vertices.size());
  const float corners[4][2] = {{x, 0}, {x, 64}, {x + 64, 64}, {x + 64, 0}};
  for (const auto& c : corners) {
    br::Vertex at;
    at.pos[0] = c[0], at.pos[1] = y, at.pos[2] = c[1];
    at.st[0] = c[0], at.st[1] = 64 - c[1];
    at.nrm[1] = 1;
    m.vertices.push_back(at);
  }
  br::Surface s;
  s.texture = texture;
  s.first = uint32_t(m.indices.size());
  s.count = 6;
  s.alpha = alpha;
  for (const uint32_t i : {0u, 1u, 2u, 0u, 2u, 3u}) m.indices.push_back(v + i);
  m.surfaces.push_back(s);
}

// The world with a painted window and a wall, a pane that is a model of its own.
br::Map shelf() {
  br::Map m;
  m.family = br::Family::v38;
  m.st_texels = true;
  for (const char* name : {"e1u1/wall", "e1u1/lit_panel", "e1u1/Window1_1"}) {
    br::Texture t;
    t.name = name;
    m.textures.push_back(t);
  }
  add_square(m, 0, 0, 0, 1);
  add_square(m, 1, 100, 0, 1);
  add_square(m, 2, 0, 0, 0.33f);
  br::Model world, pane;
  world.surface_count = 2;
  pane.first_surface = 2;
  pane.surface_count = 1;
  m.models = {world, pane};
  br::Entity e;
  e.pairs = {{"classname", "func_explosive"}, {"model", "*1"}, {"origin", "400 80 40"}};
  m.entities = {{}, e};
  return m;
}

}  // namespace

TEST(a_row_names_a_window_only_as_it_is_drawn) {
  CHECK(br::window_of(kRows, "e1u1/window1_1", true) == Window::clear);
  CHECK(br::window_of(kRows, "E1U1/WINDOW1_1", true) == Window::clear);
  CHECK(br::window_of(kRows, "e1u1/window1_1", false) == Window::none);
  CHECK(br::window_of(kRows, "textures/glass/one", true) == Window::none);
  CHECK(br::window_of(kRows, "glass/one", true) == Window::mirror);
  CHECK(br::window_of(kRows, "e1u1/lit_panel", false) == Window::painted);
  CHECK(br::window_of(kRows, "e1u1/lit_panel", true) == Window::none);
  CHECK(br::window_of(kRows, "e1u1/wall", true) == Window::none);
}

TEST(a_pane_is_planned_where_its_entity_stands_it) {
  const br::Map m = shelf();
  const br::WindowPlan plan = br::plan_windows(m, {}, {}, kRows);
  CHECK(plan.faces == 2);
  CHECK(plan.pictures.size() == 2);
  // The painted one's wall is still drawn, the pane's face is not.
  CHECK(plan.taken == (std::vector<uint8_t>{0, 0, 1}));
  CHECK(plan.sheet_model.size() == plan.plan.sheets.size());
  bool painted = false, pane = false;
  for (size_t i = 0; i < plan.plan.sheets.size(); ++i) {
    const ge::glass::Sheet& s = plan.plan.sheets[i];
    painted = painted || (s.kind == ge::glass::Kind::painted && plan.sheet_model[i] == 0);
    if (plan.sheet_model[i] != 1) continue;
    pane = true;
    CHECK(std::abs(s.middle.x - 432 * br::kUnitM) < 1e-3);
    CHECK(std::abs(s.middle.y - 72 * br::kUnitM) < 1e-3);
    CHECK(std::abs(s.middle.z - 80 * br::kUnitM) < 0.05);
  }
  CHECK(painted);
  CHECK(pane);
  CHECK(br::plan_windows(m, {}, {}, {}).empty());
}

// A teleporter stands as water with no window's row at all: its two faces as the map stores them
// twice give one sheet a side, and one drawn as a mesh stays the map's.
TEST(a_teleporters_face_is_planned_as_water_once) {
  br::Map m;
  br::Texture t;
  t.name = "*teleport";
  t.liquid = br::Liquid::teleport;
  m.textures.push_back(t);
  add_square(m, 0, 0, 0, 1);
  add_square(m, 0, 0, 0, 1);  // the same seen from within: turned about
  for (size_t v = 4; v < 8; ++v) m.vertices[v].nrm[1] = -1;
  add_square(m, 0, 200, 0, 1);
  for (br::Surface& s : m.surfaces) s.kind = br::SurfaceKind::liquid;
  m.surfaces[2].kind = br::SurfaceKind::mesh;
  // Open before the plane y = 0, the liquid behind it.
  br::Leaf open, wet;
  open.contents = -1, wet.contents = -3;
  m.leaves = {open, wet};
  br::Plane plane;
  plane.n[1] = 1;
  m.planes = {plane};
  br::Node node;
  node.child[0] = -1, node.child[1] = -2;
  m.nodes = {node};
  br::Model world;
  world.surface_count = 3;
  m.models = {world};
  const br::WindowPlan plan = br::plan_windows(m, {}, {}, {});
  CHECK(plan.portals == 1);
  CHECK(plan.portals_left == 1);
  CHECK(plan.faces == 0);
  CHECK(plan.all_painted());
  CHECK(plan.taken == (std::vector<uint8_t>{0, 0, 0}));
  CHECK(plan.plan.sheets.size() == 1);
  if (plan.plan.sheets.empty()) return;
  CHECK(plan.plan.sheets[0].kind == ge::glass::Kind::portal);
  CHECK(plan.plan.sheets[0].normal.z > 0.99);
  const double u = br::kUnitM;
  const double before[3] = {32 * u, 32 * u, 40 * u}, off[3] = {32 * u, 32 * u, 400 * u};
  const br::PortalNear near = br::near_portal(plan.plan, before, 2);
  CHECK(near.sheet == 0);
  CHECK(std::abs(near.off - 40 * u) < 1e-6);
  CHECK(br::near_portal(plan.plan, off, 2).sheet == -1);
}

// One drawn as an upright round mesh, wider at its foot, stands as a column of water: reached for
// all round it, its way out away from its axis.
TEST(a_round_teleporter_is_planned_as_a_column) {
  br::Map m;
  br::Texture t;
  t.portal = true;
  m.textures.push_back(t);
  constexpr int kSides = 10;
  for (int i = 0; i < kSides; ++i)
    for (int top = 0; top < 2; ++top) {
      const double a = 2 * ge::core::kPi * i / kSides, r = top != 0 ? 22 : 26;
      br::Vertex v;
      v.pos[0] = float(100 + r * std::cos(a));
      v.pos[1] = float(200 + r * std::sin(a));
      v.pos[2] = float(top * 118);
      m.vertices.push_back(v);
    }
  for (uint32_t i = 0; i < kSides; ++i) {
    const uint32_t a = i * 2, b = (i + 1) % kSides * 2;
    for (const uint32_t v : {a, b, b + 1, a, b + 1, a + 1}) m.indices.push_back(v);
  }
  br::Surface s;
  s.count = uint32_t(m.indices.size());
  s.kind = br::SurfaceKind::mesh;
  m.surfaces = {s};
  br::Model world;
  world.surface_count = 1;
  m.models = {world};
  const br::WindowPlan plan = br::plan_windows(m, {}, {}, {});
  CHECK(plan.portals == 1 && plan.portals_left == 0);
  CHECK(plan.plan.sheets.size() == 1 && plan.first_cluster.size() == 2);
  if (plan.plan.sheets.empty()) return;
  const double u = br::kUnitM;
  const ge::glass::Sheet& c = plan.plan.sheets[0];
  CHECK(std::abs(c.round[0] - 26 * u) < 0.02 && std::abs(c.round[1] - 22 * u) < 0.02);
  CHECK(std::abs(c.half[1] - 59 * u) < 1e-4);
  const double left[3] = {60 * u, 59 * u, 200 * u}, in[3] = {105 * u, 59 * u, 200 * u};
  const br::PortalNear by = br::near_portal(plan.plan, left, 2);
  CHECK(by.sheet == 0 && by.round && by.out[0] < -0.99);
  CHECK(std::abs(by.off - 16 * u) < 0.03);
  CHECK(br::near_portal(plan.plan, in, 2).out[0] > 0.99);
}

TEST(a_pane_away_from_its_place_is_drawn_as_the_map_draws_it) {
  using br::app::PaneState;
  br::app::Scene scene;
  scene.map = shelf();
  add_square(scene.map, 0, 200, 0, 0.33f);  // a see-through face that is no window
  br::app::BspDraw draw;
  draw.scene = &scene;
  draw.face_draws = {{0, 6}, {6, 6}, {12, 6}, {18, 6}};
  draw.range[br::app::kGlass][0] = draw.range[br::app::kGlass][1] = 12;
  const br::WindowPlan plan = br::plan_windows(shelf(), {}, {}, kRows);
  using Runs = std::vector<std::array<uint32_t, 2>>;
  const PaneState home[2] = {PaneState::home, PaneState::home};
  CHECK(br::app::runs_left(draw, plan, home) == (Runs{{18, 6}}));
  const PaneState slid[2] = {PaneState::home, PaneState::away};
  CHECK(br::app::runs_left(draw, plan, slid) == (Runs{{12, 12}}));
}

// The living light draws some faces by corners of their own, a flat wall not quite on one plane
// among them. A kept room that holds one must draw those too, or the pane shows sky there.
TEST(a_view_that_sees_a_face_with_corners_of_its_own_draws_them) {
  br::app::Scene scene;
  scene.map = shelf();
  br::app::BspDraw draw;
  draw.scene = &scene;
  draw.living = std::make_shared<br::app::BspLiving>();
  draw.living->loose = {0, 1};
  draw.cull.chunks = 2;
  draw.cull.surface = {0, 1};
  draw.cull.world = {1, 1};
  draw.cull.model = {0, 0};
  draw.cull.placed.resize(2);
  for (int i = 0; i < 2; ++i) {
    br::app::GpuChunk& c = draw.cull.placed[size_t(i)];
    c = {};
    c.lo[0] = 4.0f * float(i), c.hi[0] = c.lo[0] + 1, c.hi[1] = c.hi[2] = 1;
    c.first = 6 * uint32_t(i), c.count = 6;
  }
  const double eye[3] = {0, 0, 0};
  br::app::BspShare share;
  const float left[5][4] = {{-1, 0, 0, 2}, {0, 0, 0, 1}, {0, 0, 0, 1}, {0, 0, 0, 1}, {0, 0, 0, 1}};
  br::app::share_of_view(draw, share, eye, left);
  CHECK(share.in_view == 1);
  CHECK(!share.loose);
  const float all[5][4] = {{0, 0, 0, 1}, {0, 0, 0, 1}, {0, 0, 0, 1}, {0, 0, 0, 1}, {0, 0, 0, 1}};
  br::app::share_of_view(draw, share, eye, all);
  CHECK(share.in_view == 2);
  CHECK(share.loose);
}

// A pane's mirror takes its edges from the map's bare triangles: the walls first, each brush
// model's in a run of its own, no pane among them and no grate, whose holes show what stands behind
// it.
// A teleporter's volume at x under 0 and its room past it: each sees only its own faces by the
// map's visibility, as maps with opaque teleporters are compiled.
TEST(a_stand_inside_a_teleporter_sees_the_room_outside_it) {
  br::Map m;
  m.family = br::Family::v29;
  m.models.resize(1);
  m.surfaces.resize(2);
  m.planes = {{{1, 0, 0}, 0}};
  m.nodes = {{0, {-2, -3}}};
  m.leaves.resize(3);
  m.leaves[0].solid = true, m.leaves[0].contents = -2;
  m.leaves[1].contents = -1, m.leaves[1].cluster = 0;
  m.leaves[2].contents = -3, m.leaves[2].cluster = 1;
  m.leaves[1].first_mark = 0, m.leaves[1].marks = 1;
  m.leaves[2].first_mark = 1, m.leaves[2].marks = 1;
  m.marks = {0, 1};
  m.clusters = 2, m.row_bytes = 1;
  m.pvs = {0b01, 0b10};
  std::vector<uint8_t> seen;
  const float inside[3] = {-12, 0, 0}, deep[3] = {-300, 0, 0}, room[3] = {12, 0, 0};
  br::stand_sees(m, inside, &seen);
  CHECK(seen == (std::vector<uint8_t>{1, 1}));
  br::stand_sees(m, deep, &seen);
  CHECK(seen == (std::vector<uint8_t>{0, 1}));
  br::stand_sees(m, room, &seen);
  CHECK(seen == (std::vector<uint8_t>{1, 0}));
}

TEST(a_rooms_shape_is_its_walls_then_each_models) {
  br::app::Scene scene;
  scene.map.models.resize(3);
  scene.map.models[0].surface_count = 4;
  scene.map.models[1].first_surface = 4, scene.map.models[1].surface_count = 1;
  scene.map.models[2].first_surface = 5, scene.map.models[2].surface_count = 1;
  const br::app::Kind kinds[6] = {br::app::kSolid, br::app::kGlass, br::app::kSolid,
                                  br::app::kSky,   br::app::kSolid, br::app::kSky};
  for (uint32_t f = 0; f < 6; ++f) {
    scene.face_runs.push_back({f * 3, 3});
    for (uint32_t k = 0; k < 3; ++k) {
      br::app::DrawVertex v{};
      v.pos[0] = float(f), v.pos[1] = float(k);
      v.kind = kinds[f];
      scene.vertices.push_back(v);
      scene.indices.push_back(f * 3 + k);
    }
  }
  const uint8_t holes[6] = {0, 0, 1, 0, 0, 0};
  const br::app::RoomShape shape = br::app::room_shape(scene, 1u << br::app::kSolid, holes);
  CHECK(shape.corners == (std::vector<float>{0, 0, 0, 0, 1, 0, 0, 2, 0,  //
                                             4, 0, 0, 4, 1, 0, 4, 2, 0}));
  CHECK(shape.still == 3);
  // The world's own sky, never a moving part's: the mirror has it stand still.
  CHECK(shape.sky == (std::vector<float>{3, 0, 0, 3, 1, 0, 3, 2, 0}));

  // Model 1 a quarter turn about the upright and lifted; model 2 has nothing to show.
  br::app::GpuMover rows[3] = {};
  rows[1].offset[1] = 2;
  rows[1].rotation[1] = rows[1].rotation[3] = std::sqrt(0.5f);
  const auto movers = br::app::room_movers(shape, rows);
  CHECK(movers.size() == 1);
  CHECK(movers[0].first == 3 && movers[0].count == 3);
  const float* p = movers[0].place;  // (4, 1, 0) stands at (0, 3, -4)
  CHECK(std::fabs(p[0] * 4 + p[1] + p[3]) < 1e-5f);
  CHECK(std::fabs(p[4] * 4 + p[5] + p[7] - 3) < 1e-5f);
  CHECK(std::fabs(p[8] * 4 + p[9] + p[11] + 4) < 1e-5f);
  rows[1].range[2] = 1;  // shot out
  CHECK(br::app::room_movers(shape, rows).empty());
}
