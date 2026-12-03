// Tests: patches of one group made to meet (genres/brush/patch_seams.hpp) and the line a grid
// takes for it (`patch_mesh_insert`). A line goes in between two neighbours as their mean, but
// the one point given; a grid gets a line where another's border has a point between two of its
// own, walking forwards or backwards, with the level of the line it closes on; a border folded
// on itself, another group, a full grid and a grid already closed add nothing; the levels of
// lines that share an inner border point are made one and spread on from grid to grid; and a
// grid's triangles can be listed for some of its columns alone.
//
// ge:summary Test: patch seams closed and detail shared between grids of a group; a line inserted
// ge:keywords test brush patch seam stitch border group insert-line share detail columns-kept v46
// ge:skill brush testing
#include <cmath>
#include <cstdint>
#include <vector>

#include "brush/patch_mesh.hpp"
#include "brush/patch_seams.hpp"
#include "check.hpp"

namespace {

namespace br = ge::brush;

bool near(float a, float b, float within = 1e-5f) { return std::fabs(a - b) <= within; }
bool at(const br::Vertex& v, float x, float y, float z) {
  return near(v.pos[0], x) && near(v.pos[1], y) && near(v.pos[2], z);
}

// A grid over `xs` (its columns) and `ys` (its rows) at height 0, every line's level 0.
br::PatchMesh flat(const std::vector<float>& xs, const std::vector<float>& ys) {
  br::PatchMesh m;
  m.cols = int(xs.size());
  m.rows = int(ys.size());
  for (const float y : ys) {
    for (const float x : xs) {
      br::Vertex v;
      v.pos[0] = x, v.pos[1] = y;
      v.st[0] = x / 64, v.st[1] = y / 64;
      v.lm[0] = x / 128, v.lm[1] = y / 128;
      m.vertices.push_back(v);
      m.rgba.insert(m.rgba.end(), {uint8_t(x), uint8_t(y + 100), 7, 255});
    }
  }
  m.col_fine.assign(xs.size(), 0);
  m.row_fine.assign(ys.size(), 0);
  return m;
}

br::Vertex& point(br::PatchMesh& m, int col, int row) {
  return m.vertices[size_t(row) * size_t(m.cols) + size_t(col)];
}

// `n` grids' group records: all one group, but those listed in `apart`.
std::vector<br::PatchGrid> one_group(size_t n, const std::vector<size_t>& apart = {}) {
  std::vector<br::PatchGrid> grids(n);
  for (br::PatchGrid& g : grids) g.lod_centre[0] = 16, g.lod_radius = 90;
  for (const size_t i : apart) grids[i].lod_radius = 91;
  return grids;
}

TEST(a_line_goes_in_as_the_mean_of_its_neighbours_but_the_point_given) {
  br::PatchMesh m = flat({0, 64}, {0, 32});
  const float through[3] = {30, 0, 6};
  CHECK(br::patch_mesh_insert(&m, false, 1, 0, through, 0.5f));
  CHECK(m.cols == 3 && m.rows == 2 && m.vertices.size() == 6 && m.rgba.size() == 24);
  CHECK(at(point(m, 0, 0), 0, 0, 0) && at(point(m, 2, 0), 64, 0, 0));
  CHECK(at(point(m, 1, 0), 30, 0, 6));   // the point given
  CHECK(at(point(m, 1, 1), 32, 32, 0));  // the mean of its neighbours
  // Coordinates blend on both, the given point's too; a colour byte is the sum halved, down.
  CHECK(near(point(m, 1, 0).st[0], 0.5f) && near(point(m, 1, 1).lm[0], 0.25f));
  CHECK(m.rgba[4] == 32 && m.rgba[5] == 100 && m.rgba[7] == 255);
  CHECK(m.col_fine.size() == 3 && m.col_fine[1] == 0.5f && m.row_fine.size() == 2);
  // Every normal is worked out again: unit length, and the raised point tips its neighbours'.
  for (const br::Vertex& v : m.vertices) {
    CHECK(near(v.nrm[0] * v.nrm[0] + v.nrm[1] * v.nrm[1] + v.nrm[2] * v.nrm[2], 1, 1e-4f));
  }
  CHECK(std::fabs(point(m, 0, 0).nrm[0]) > 0.01f);

  // A row the same way, on the last column.
  br::PatchMesh rows = flat({0, 64}, {0, 32});
  const float side[3] = {64, 20, -3};
  CHECK(br::patch_mesh_insert(&rows, true, 1, 1, side, 0.25f));
  CHECK(rows.cols == 2 && rows.rows == 3);
  CHECK(at(point(rows, 1, 1), 64, 20, -3) && at(point(rows, 0, 1), 0, 16, 0));
  CHECK(at(point(rows, 0, 2), 0, 32, 0) && rows.row_fine[1] == 0.25f);

  // Refused: not between two lines, a point not on the line, a grid already full.
  br::PatchMesh same = flat({0, 64}, {0, 32});
  CHECK(!br::patch_mesh_insert(&same, false, 0, 0, through, 0));
  CHECK(!br::patch_mesh_insert(&same, false, 2, 0, through, 0));
  CHECK(!br::patch_mesh_insert(&same, false, 1, 2, through, 0));
  CHECK(same.cols == 2 && same.vertices.size() == 4);
  std::vector<float> many(static_cast<size_t>(br::kPatchMeshLines), 0.0f);
  for (size_t i = 0; i < many.size(); ++i) many[i] = float(i);
  br::PatchMesh full = flat(many, {0, 32});
  CHECK(!br::patch_mesh_insert(&full, false, 1, 0, through, 0));
  CHECK(br::patch_mesh_insert(&full, true, 1, 0, through, 0));
}

TEST(a_grid_gets_a_line_where_anothers_border_has_a_point_between_two_of_its_own) {
  // A's last row lies along y = 0 with a raised point in its middle; B's first row lies on the
  // same edge with the two ends only.
  std::vector<br::PatchMesh> meshes = {flat({0, 32, 64}, {-32, 0}), flat({0, 64}, {0, 32})};
  point(meshes[0], 1, 1).pos[2] = 4;
  meshes[0].col_fine[1] = 0.5f;
  const std::vector<br::PatchGrid> grids = one_group(2);
  CHECK(br::close_patch_seams(meshes, grids) == 1);
  CHECK(meshes[0].cols == 3 && meshes[0].rows == 2);
  CHECK(meshes[1].cols == 3 && meshes[1].rows == 2);
  CHECK(at(point(meshes[1], 1, 0), 32, 0, 4));   // through A's point on the shared edge
  CHECK(at(point(meshes[1], 1, 1), 32, 32, 0));  // the mean elsewhere
  CHECK(meshes[1].col_fine[1] == 0.5f);          // and it thins with the line it closes on
  // Closed: nothing more to add.
  CHECK(br::close_patch_seams(meshes, grids) == 0);
}

TEST(a_border_running_the_other_way_is_met_walking_backwards) {
  // B's first row runs from x = 64 to 0 along the edge A's last row runs from 0 to 64.
  std::vector<br::PatchMesh> meshes = {flat({0, 32, 64}, {-32, 0}), flat({64, 0}, {0, 32})};
  point(meshes[0], 1, 1).pos[2] = 4;
  meshes[0].col_fine[1] = 0.5f;
  CHECK(br::close_patch_seams(meshes, one_group(2)) == 1);
  CHECK(meshes[1].cols == 3 && at(point(meshes[1], 1, 0), 32, 0, 4));
  // Walking back from a border's last point there is no level to take: the line always stays.
  CHECK(meshes[1].col_fine[1] == 0);

  // A column border takes a row, with the level of the first grid's row.
  std::vector<br::PatchMesh> sides = {flat({-32, 0}, {0, 32, 64}), flat({0, 32}, {0, 64})};
  point(sides[0], 1, 1).pos[2] = -5;
  sides[0].row_fine[1] = 0.125f;
  CHECK(br::close_patch_seams(sides, one_group(2)) == 1);
  CHECK(sides[1].rows == 3 && sides[1].cols == 2);
  CHECK(at(point(sides[1], 0, 1), 0, 32, -5) && sides[1].row_fine[1] == 0.125f);
}

TEST(nothing_is_added_across_groups_from_a_folded_border_or_into_a_full_grid) {
  const auto pair = [] {
    std::vector<br::PatchMesh> meshes = {flat({0, 32, 64}, {-32, 0}), flat({0, 64}, {0, 32})};
    point(meshes[0], 1, 1).pos[2] = 4;
    return meshes;
  };
  // Another group: each is left as cut.
  std::vector<br::PatchMesh> meshes = pair();
  CHECK(br::close_patch_seams(meshes, one_group(2, {1})) == 0);
  CHECK(meshes[1].cols == 2);
  // A ball that is not a number groups with nothing.
  std::vector<br::PatchGrid> broken = one_group(2);
  broken[0].lod_radius = broken[1].lod_radius = std::nanf("");
  CHECK(br::close_patch_seams(meshes, broken) == 0);

  // A border two of whose inner points lie on each other is never walked.
  std::vector<br::PatchMesh> folded = {flat({0, 32, 32.05f, 64, 96}, {-32, 0}),
                                       flat({0, 32.05f}, {0, 32})};
  CHECK(br::close_patch_seams(folded, one_group(2)) == 0);
  CHECK(folded[1].cols == 2);

  // A grid with every column it can hold takes no more.
  std::vector<float> many(static_cast<size_t>(br::kPatchMeshLines), 0.0f);
  for (size_t i = 0; i < many.size(); ++i) many[i] = float(i * 64);
  std::vector<br::PatchMesh> full = {flat({0, 32, 64}, {-32, 0}), flat(many, {0, 32})};
  CHECK(br::close_patch_seams(full, one_group(2)) == 0);
  CHECK(full[1].cols == br::kPatchMeshLines);

  // Two neighbours of the second grid that stand on each other leave no gap to fill (the first
  // grid's border doubles back, so its ends are near enough for both to be met).
  std::vector<br::PatchMesh> tight = {flat({0, 50, 0.08f}, {-32, 0}), flat({0, 0.005f}, {0, 32})};
  CHECK(br::close_patch_seams(tight, one_group(2)) == 0);
  CHECK(tight[0].cols == 3 && tight[1].cols == 2);
}

TEST(a_line_added_to_one_grid_can_ask_one_of_another) {
  // Three grids one past the other along y: the last has a middle point on its far edge, the
  // other two only ends. The middle one takes a column from the last, and then the first is a
  // point short against the middle one: it is looked at again and takes one too.
  std::vector<br::PatchMesh> meshes = {flat({0, 64}, {32, 64}), flat({0, 64}, {0, 32}),
                                       flat({0, 32, 64}, {-32, 0})};
  point(meshes[2], 1, 1).pos[2] = 4;
  CHECK(br::close_patch_seams(meshes, one_group(3)) == 2);
  CHECK(meshes[0].cols == 3 && meshes[1].cols == 3 && meshes[2].cols == 3);
  CHECK(at(point(meshes[1], 1, 0), 32, 0, 4));
  CHECK(at(point(meshes[1], 1, 1), 32, 32, 0));
  CHECK(at(point(meshes[0], 1, 0), 32, 32, 0));
}

TEST(lines_that_share_an_inner_border_point_thin_alike_and_it_spreads) {
  // Three grids in a row along y, each sharing an edge with the next; listed A, C, B.
  std::vector<br::PatchMesh> meshes = {flat({0, 32, 64}, {-32, 0}), flat({0, 32, 64}, {32, 64}),
                                       flat({0, 32, 64}, {0, 32})};
  meshes[0].col_fine[1] = 0.5f;
  meshes[1].col_fine[1] = 0.125f;
  meshes[2].col_fine[1] = 0.25f;
  std::vector<br::PatchGrid> grids = one_group(3);
  br::share_patch_detail(meshes, grids);
  // B takes A's, and what B took goes on to C, though C comes before B in the map.
  CHECK(meshes[0].col_fine[1] == 0.5f);
  CHECK(meshes[2].col_fine[1] == 0.5f);
  CHECK(meshes[1].col_fine[1] == 0.5f);
  // The ends of a border share nothing.
  CHECK(meshes[1].col_fine[0] == 0 && meshes[1].col_fine[2] == 0);

  // The first grid in the map's order keeps its own; a grid of another group keeps its own too.
  meshes[0].col_fine[1] = 0.75f;
  meshes[1].col_fine[1] = 0.125f;
  grids = one_group(3, {1});
  br::share_patch_detail(meshes, grids);
  CHECK(meshes[0].col_fine[1] == 0.75f && meshes[2].col_fine[1] == 0.75f);
  CHECK(meshes[1].col_fine[1] == 0.125f);

  // A row border against a column border: the level crosses from columns to rows.
  std::vector<br::PatchMesh> corner = {flat({0, 32, 64}, {-32, 0}), flat({64, 96}, {0, 32, 64})};
  for (int r = 0; r < 3; ++r) point(corner[1], 0, r) = point(corner[0], r, 1);
  corner[0].col_fine[1] = 0.375f;
  br::share_patch_detail(corner, one_group(2));
  CHECK(corner[1].row_fine[1] == 0.375f && corner[1].col_fine[1] == 0);
}

TEST(a_grids_triangles_can_be_listed_for_some_columns_alone) {
  std::vector<uint32_t> all, some;
  br::patch_mesh_indices(4, 3, 100, &all);
  const uint16_t every[4] = {0, 1, 2, 3};
  br::patch_mesh_indices(every, 4, 3, 100, &some);
  CHECK(all == some);
  // Columns 0 and 3 alone: one cell a row, on the same diagonal, over the grid's own vertices.
  const uint16_t ends[2] = {0, 3};
  some.clear();
  br::patch_mesh_indices(ends, 4, 3, 100, &some);
  const std::vector<uint32_t> want = {100, 103, 104, 103, 107, 104, 104, 107, 108, 107, 111, 108};
  CHECK(some == want);
  // One column is no cell.
  some.clear();
  br::patch_mesh_indices({ends, 1}, 4, 3, 100, &some);
  CHECK(some.empty());
}

}  // namespace
