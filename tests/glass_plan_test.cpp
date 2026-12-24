// engine/glass/plan: a slab drawn as many faces comes out as two sheets back to back with its own
// thickness, joined where they touch and their inner cuts gone. Its rim is free where the slab ends
// in the air and framed where the level is solid beside it; without a way to ask, it is free where
// a side face shows. A single face is a common pane; a painted window has a stand before its wall
// and none behind. A long window has several stands, a row of small ones shares them. The same
// faces give the same plan.
//
// ge:summary Tests for windows planned as panes: sheets, thickness, rims, stands, painted ones
// ge:keywords test glass plan_glass window sheet slab thickness free-edge framed stand painted
// ge:skill render testing
#include "glass/plan.hpp"

#include <algorithm>
#include <cmath>
#include <vector>

#include "check.hpp"

namespace {

namespace gl = ge::glass;
using ge::core::Vec3;

bool near(double got, double want, double off = 1e-6) { return std::fabs(got - want) <= off; }

// A rectangle in the plane z = `z`, x0..x1 by y0..y1, facing `way` (+1 or -1 along z).
gl::Face wall(double x0, double x1, double y0, double y1, double z, double way,
              uint32_t picture = 0) {
  gl::Face f;
  f.points = {{x0, y0, z}, {x1, y0, z}, {x1, y1, z}, {x0, y1, z}};
  f.uv = {x0, y0, x1, y0, x1, y1, x0, y1};
  f.normal = {0, 0, way};
  f.picture = picture;
  return f;
}

// The slab's narrow side at x = `x`, facing `way` along x.
gl::Face side(double x, double y0, double y1, double z0, double z1, double way) {
  gl::Face f;
  f.points = {{x, y0, z0}, {x, y0, z1}, {x, y1, z1}, {x, y1, z0}};
  f.uv = {z0, y0, z1, y0, z1, y1, z0, y1};
  f.normal = {way, 0, 0};
  return f;
}

// A slab 3 m by 2 m, 20 cm thick, its near side cut in two, its right end a face of its own.
std::vector<gl::Face> slab() {
  return {wall(0, 1, 0, 2, 0, -1), wall(1, 3, 0, 2, 0, -1), wall(0, 3, 0, 2, 0.2, 1),
          side(3, 0, 2, 0, 0.2, 1)};
}

const gl::Sheet* facing(const gl::Plan& plan, double z) {
  for (const gl::Sheet& s : plan.sheets)
    if (s.kind == gl::Kind::pane && s.normal.z * z > 0.5) return &s;
  return nullptr;
}

double length_of(const gl::Plan& plan, const gl::Sheet& s, bool free) {
  double sum = 0;
  for (uint32_t i = 0; i < s.edges; i++) {
    const gl::Edge& e = plan.edges[s.first_edge + i];
    if (e.free == free) sum += std::hypot(e.b[0] - e.a[0], e.b[1] - e.a[1]);
  }
  return sum;
}

}  // namespace

TEST(a_slab) {
  const std::vector<gl::Face> faces = slab();
  const gl::Plan plan = gl::plan_glass(faces);
  CHECK(plan.windows == 1);
  CHECK(plan.sheets.size() == 3);
  const gl::Sheet* front = facing(plan, -1);
  const gl::Sheet* back = facing(plan, 1);
  CHECK(front && back);
  if (!front || !back) return;
  CHECK(near(front->thick, 0.2) && near(back->thick, 0.2));
  CHECK(front->window == back->window);
  CHECK(near(front->half[0] * front->half[1], 1.5));
  // The cut at x = 1 is inside the glass: only the outline is left.
  CHECK(near(length_of(plan, *front, false) + length_of(plan, *front, true), 10, 1e-4));
  CHECK(near(length_of(plan, *front, true), 2, 1e-4));
  CHECK(std::count_if(plan.sheets.begin(), plan.sheets.end(),
                      [](const gl::Sheet& s) { return s.kind == gl::Kind::rim; }) == 1);
}

TEST(a_solid_frame) {
  const std::vector<gl::Face> faces = slab();
  // The level is solid all round but past the right end...
  const gl::Plan open =
      gl::plan_glass(faces, [](const Vec3& p) { return p.x < 0 || p.y < 0 || p.y > 2; });
  const gl::Sheet* front = facing(open, -1);
  CHECK(front && near(length_of(open, *front, true), 2, 1e-4));
  // ... and all round: the side face lies on a wall, so it is no rim.
  const gl::Plan set =
      gl::plan_glass(faces, [](const Vec3& p) { return p.x < 0 || p.x > 3 || p.y < 0 || p.y > 2; });
  front = facing(set, -1);
  CHECK(front && near(length_of(set, *front, true), 0));
  CHECK(set.sheets.size() == 2);
}

TEST(alone_and_painted) {
  const gl::Face one[] = {wall(0, 1, 0, 1, 0, 1)};
  const gl::Plan pane = gl::plan_glass(one);
  CHECK(pane.sheets.size() == 1 && near(pane.sheets[0].thick, gl::kCommonPane));
  gl::Face picture = wall(0, 1, 0, 1, 0, 1);
  picture.painted = true;
  const gl::Plan painted = gl::plan_glass({&picture, 1});
  CHECK(painted.sheets.size() == 1 && painted.sheets[0].kind == gl::Kind::painted);
  CHECK(painted.stands.size() == 1 && near(painted.stands[0].z, gl::kPaintedStandOff));
  CHECK(gl::plan_glass({}).sheets.empty());
}

TEST(stands) {
  // 8 m of window: several, evenly along it, each inside the slab.
  const gl::Face faces[] = {wall(0, 8, 0, 2, 0, -1), wall(0, 8, 0, 2, 0.2, 1)};
  const gl::Plan plan = gl::plan_glass(faces);
  CHECK(plan.stands.size() >= 3 && plan.stands.size() <= 4);
  for (const Vec3& at : plan.stands) CHECK(at.z > 0 && at.z < 0.2 && at.x > 0 && at.x < 8);
  for (const gl::Sheet& s : plan.sheets) {
    CHECK(s.stands == plan.stands.size());
    for (uint32_t i = 0; i < s.stands; i++) {
      const Vec3& at = plan.stands[s.first_stand + i];
      CHECK(near(at.x * s.stand_way.x + at.y * s.stand_way.y + at.z * s.stand_way.z + s.stand_from,
                 i, 1e-6));
    }
  }
  // Three little panes in one row share theirs; a fourth far off has its own.
  std::vector<gl::Face> row;
  row.reserve(4);
  for (int i = 0; i < 3; i++) row.push_back(wall(i * 0.6, i * 0.6 + 0.4, 0, 0.5, 0, 1));
  const size_t few = gl::plan_glass(row).stands.size();
  CHECK(few == 1);
  row.push_back(wall(30, 30.4, 0, 0.5, 0, 1));
  CHECK(gl::plan_glass(row).stands.size() == few + 1);
}

TEST(the_same_again) {
  const std::vector<gl::Face> faces = slab();
  const gl::Plan a = gl::plan_glass(faces), b = gl::plan_glass(faces);
  CHECK(a.corners.size() == b.corners.size() && a.edges.size() == b.edges.size());
  for (size_t i = 0; i < a.corners.size() && i < b.corners.size(); i++) {
    CHECK_BITS(a.corners[i].at.x, b.corners[i].at.x);
    CHECK_BITS(a.corners[i].place[0], b.corners[i].place[0]);
  }
}

TEST(a_column_turns_to_the_eye) {
  gl::Plan plan;
  gl::add_column(plan, {{4, 1, 2}, 0.7, 0.5, 1.4});
  CHECK(plan.sheets.size() == 1 && plan.stands.size() == 1);
  gl::Sheet s = plan.sheets[0];
  CHECK(s.kind == gl::Kind::portal && s.stands == 1);
  CHECK(near(s.half[0], 0.6) && near(s.half[1], 1.4) && near(s.thick, 1.2));
  const double eye[3] = {9, 3, 2};
  gl::turn_column(s, eye);
  CHECK(near(s.normal.x, 1) && near(s.normal.y, 0) && near(s.normal.z, 0));
  CHECK(near(s.middle.x, 4.6) && near(s.middle.y, 1) && near(s.middle.z, 2));
  const double within[3] = {4, 1, 2.1};
  gl::turn_column(s, within);
  CHECK(near(s.normal.z, 1) && s.middle.z < 2.1);  // never behind the eye
}

// A teleporter's faces are portals, a window's beside them in the same plane stay panes.
TEST(portals_are_apart_from_panes) {
  std::vector<gl::Face> faces = slab();
  faces.pop_back();  // no narrow side
  for (gl::Face& f : faces) f.portal = true;
  faces.push_back(wall(3, 4, 0, 2, 0, -1));
  const gl::Plan plan = gl::plan_glass(faces);
  int portals = 0, panes = 0;
  for (const gl::Sheet& s : plan.sheets) {
    portals += s.kind == gl::Kind::portal ? 1 : 0;
    panes += s.kind == gl::Kind::pane ? 1 : 0;
    if (s.kind == gl::Kind::portal) CHECK(near(s.half[0], 1.5));
  }
  CHECK(portals == 2);
  CHECK(panes == 1);
}
