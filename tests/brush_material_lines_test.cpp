// kits/brush/app/material_lines.hpp: a triangle's cover of the picture (whole, cut by the
// picture's edges, behind the eye, its facing), and the lines and overdraw gathered from a
// frame's draws: three edges a triangle drawn once however many stages draw it, a normal a
// vertex, a face its pipeline culls counting nothing. No device: the gathering is the CPU's.
//
// ge:summary Tests for a 46 map's frame shown as made: triangle cover, edges, normals, overdraw
// ge:keywords test brush material-lines r_showtris r_shownormals r_measureoverdraw overdraw
// ge:keywords material-sheet r_showimages
// ge:skill brush testing
#include <tuple>
#include <vector>

#include "brush/app/material_draw.hpp"
#include "brush/app/material_lines.hpp"
#include "brush/app/material_sheet.hpp"
#include "check.hpp"

namespace {

namespace ba = ge::brush::app;

bool near(double a, double b) { return a - b < 1e-6 && b - a < 1e-6; }

// Map units straight to clip space: x and y as they are, w 1.
constexpr float kFlat[4][4] = {{1, 0, 0, 0}, {0, 1, 0, 0}, {0, 0, 0, 0.5f}, {0, 0, 0, 1}};

TEST(a_triangle_covers_its_share_of_the_picture_cut_at_its_edges) {
  bool front = false;
  const float a[4] = {-1, -1, 0, 1}, b[4] = {1, -1, 0, 1}, c[4] = {1, 1, 0, 1};
  CHECK(near(ba::clip_triangle_cover(a, b, c, &front), 0.5));
  CHECK(front);
  CHECK(near(ba::clip_triangle_cover(a, c, b, &front), 0.5));
  CHECK(!front);
  // Twice the picture's size: only the picture's part counts.
  const float a2[4] = {-3, -3, 0, 1}, b2[4] = {3, -3, 0, 1}, c2[4] = {3, 3, 0, 1};
  CHECK(near(ba::clip_triangle_cover(a2, b2, c2, nullptr), 0.5));
  // Behind the eye: nothing.
  const float a3[4] = {-1, -1, 0, -1}, b3[4] = {1, -1, 0, -1}, c3[4] = {1, 1, 0, -1};
  CHECK(near(ba::clip_triangle_cover(a3, b3, c3, nullptr), 0));
}

struct Rig {
  ba::MaterialScene scene;
  ba::MaterialDraw draw;
};

// A square over the whole picture, two triangles, drawn by `stages` calls of a pipeline that
// culls `cull`.
void square(Rig& rig, int stages, ge::brush::Cull cull) {
  const float corners[4][2] = {{-1, -1}, {1, -1}, {1, 1}, {-1, 1}};
  for (const auto& c : corners) {
    ba::SceneVertex v{};
    v.pos[0] = c[0];
    v.pos[1] = c[1];
    v.nrm[2] = 1;
    rig.scene.vertices.push_back(v);
  }
  rig.scene.indices = {0, 1, 2, 0, 2, 3};
  rig.draw.scene = &rig.scene;
  rig.draw.pipelines.emplace(ba::MaterialDraw::State{1, 0, true, 1, uint8_t(cull), false}, 0u);
  for (int s = 0; s < stages; ++s) {
    ba::MaterialDraw::Call call;
    call.first = 0;
    call.count = 6;
    rig.draw.calls.push_back(call);
    rig.draw.staged.emplace_back();
  }
}

TEST(a_surface_drawn_in_two_stages_has_its_edges_once_and_its_overdraw_twice) {
  Rig rig;
  square(rig, 2, ge::brush::Cull::none);
  ba::MaterialView view;
  view.show_tris = view.show_normals = view.measure_overdraw = true;
  std::vector<float> points;
  double overdraw = 0;
  ba::gather_material_lines(rig.draw, view, kFlat, &points, &overdraw);
  // Two triangles, three edges each, two ends an edge; four normals, two ends each.
  constexpr size_t kEnds = 2 * 3 * 2 + 4 * 2;  // three floats each
  CHECK_MSG(points.size() == kEnds * 3, std::to_string(points.size()));
  CHECK_MSG(near(overdraw, 2), std::to_string(overdraw));
}

TEST(a_face_its_pipeline_culls_counts_no_overdraw_and_nothing_is_gathered_unasked) {
  Rig rig;
  square(rig, 1, ge::brush::Cull::back);  // the front is counter-clockwise: it is culled
  ba::MaterialView view;
  view.measure_overdraw = true;
  std::vector<float> points;
  double overdraw = 1;
  ba::gather_material_lines(rig.draw, view, kFlat, &points, &overdraw);
  CHECK(points.empty());
  CHECK_MSG(near(overdraw, 0), std::to_string(overdraw));
  view.measure_overdraw = false;
  ba::gather_material_lines(rig.draw, view, kFlat, &points, &overdraw);
  CHECK(points.empty() && overdraw == 0);
}

// The sheet: black over everything first, then 20 cells a row from the top left, each a
// twentieth of the width and a fifteenth of the height, or scaled by its size over 512.
TEST(the_pictures_sheet_lays_twenty_a_row_from_the_top_left) {
  const std::vector<std::pair<uint32_t, uint32_t>> sizes(21, {256, 1024});
  const std::vector<ba::SheetCell> cells = ba::sheet_cells(sizes, false);
  CHECK(cells.size() == 22);
  CHECK(cells[0].tint == 0 && cells[0].left == -1 && cells[0].right == 1);
  CHECK(near(cells[1].left, -1) && near(cells[1].top, 1) && near(cells[1].right, -0.9));
  CHECK(near(cells[1].bottom, 1 - 2.0 / 15));
  CHECK(near(cells[21].left, -1) && near(cells[21].top, 1 - 2.0 / 15));
  const std::vector<ba::SheetCell> own = ba::sheet_cells(sizes, true);
  CHECK(near(own[1].right - own[1].left, 0.05) && near(own[1].top - own[1].bottom, 4.0 / 15));
}

}  // namespace
