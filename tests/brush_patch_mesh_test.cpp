// Tests: a curved patch cut into the grid it is drawn by (genres/brush/patch_mesh.hpp). A flat
// patch thins to its four corners; an arch is halved where it strays past the error and every
// vertex lies on its curve; a gentle arch keeps its middle line with its level of detail; a tall
// patch is turned; a tube's seam looks round; colours blend with the points; no grid passes the
// line limit; sizes that do not fit are refused; a 46 map's patch reads as its grid with a colour
// a vertex; and an arch's grid holds golden (tests/golden/brush_patch_mesh.txt; rewrite it with
// GE_GOLDEN_WRITE=1 when the grid deliberately changes).
//
// ge:summary Test: a patch's drawn grid: flat, arch on its curve, turned, seam, colours, golden
// ge:keywords test brush patch mesh grid curve error flat turn seam normals colours golden v46
// ge:skill brush testing
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <string>
#include <vector>

#include "brush/patch_mesh.hpp"
#include "brush/read.hpp"
#include "brush/write.hpp"
#include "check.hpp"
#include "golden.hpp"

namespace {

namespace br = ge::brush;

constexpr const char* kGolden = "tests/golden/brush_patch_mesh.txt";

br::Vertex point(float x, float y, float z, float s, float t) {
  br::Vertex v;
  v.pos[0] = x, v.pos[1] = y, v.pos[2] = z;
  v.st[0] = s, v.st[1] = t;
  v.lm[0] = s * 0.5f, v.lm[1] = t * 0.5f;
  return v;
}

// A sheet of `w` × `h` points 64 apart at z 0.
std::vector<br::Vertex> flat(int w, int h) {
  std::vector<br::Vertex> p;
  for (int j = 0; j < h; ++j) {
    for (int i = 0; i < w; ++i) {
      p.push_back(point(float(i) * 64, float(j) * 64, 0, float(i), float(j)));
    }
  }
  return p;
}

// An arch along y: across x it rises from z 0 at ±`half` through a control point at `rise`.
std::vector<br::Vertex> arch(float half, float rise) {
  std::vector<br::Vertex> p;
  for (int j = 0; j < 3; ++j) {
    const float y = float(j) * 100;
    p.push_back(point(-half, y, 0, 0, float(j)));
    p.push_back(point(0, y, rise, 1, float(j)));
    p.push_back(point(half, y, 0, 2, float(j)));
  }
  return p;
}

// A tube round the z axis: a square's corners and edge middles, closed on its first point.
std::vector<br::Vertex> tube() {
  const float ring[9][2] = {{64, 0},    {64, 64}, {0, 64},   {-64, 64}, {-64, 0},
                            {-64, -64}, {0, -64}, {64, -64}, {64, 0}};
  std::vector<br::Vertex> p;
  for (int j = 0; j < 3; ++j) {
    for (int i = 0; i < 9; ++i) {
      p.push_back(point(ring[i][0], ring[i][1], float(j) * 64, float(i), float(j)));
    }
  }
  return p;
}

TEST(a_flat_patch_thins_to_its_corners) {
  br::PatchMesh m;
  CHECK(br::build_patch_mesh(flat(3, 3), {}, 3, 3, 4, &m));
  CHECK(m.cols == 2 && m.rows == 2);
  CHECK(m.vertices.size() == 4 && m.rgba.empty());
  CHECK(m.col_fine.size() == 2 && m.row_fine.size() == 2);
  if (m.vertices.size() != 4) return;
  for (const br::Vertex& v : m.vertices) {
    CHECK(v.pos[2] == 0 && v.nrm[0] == 0 && v.nrm[1] == 0 && std::fabs(v.nrm[2]) == 1);
  }
  CHECK(m.vertices[0].nrm[2] == m.vertices[3].nrm[2]);
  // The corners keep their own coordinates.
  CHECK(m.vertices[0].pos[0] == 0 && m.vertices[1].pos[0] == 128 && m.vertices[3].pos[1] == 128);
  CHECK(m.vertices[3].st[0] == 2 && m.vertices[3].st[1] == 2 && m.vertices[3].lm[0] == 1);
  // A longer sheet keeps the control lines its pieces share: only each piece's middle goes.
  CHECK(br::build_patch_mesh(flat(5, 3), {}, 5, 3, 4, &m));
  CHECK(m.cols == 3 && m.rows == 2);
}

TEST(an_arch_is_halved_until_it_is_within_the_error_and_lies_on_its_curve) {
  br::PatchMesh m;
  CHECK(br::build_patch_mesh(arch(128, 256), {}, 3, 3, 4, &m));
  // Straight along y, so two rows; the curve across x takes many columns.
  CHECK(m.rows == 2 && m.cols >= 9 && m.cols % 2 == 1);
  for (const br::Vertex& v : m.vertices) {
    const double u = (double(v.pos[0]) / 128 + 1) / 2;
    CHECK(std::fabs(double(v.pos[2]) - 2 * u * (1 - u) * 256) < 1e-3);
    CHECK(std::fabs(double(v.st[0]) - 2 * u) < 1e-5);
    const double len = std::sqrt(double(v.nrm[0]) * v.nrm[0] + double(v.nrm[1]) * v.nrm[1] +
                                 double(v.nrm[2]) * v.nrm[2]);
    CHECK(std::fabs(len - 1) < 1e-5);
  }
  // A finer error takes more columns, a coarser one fewer.
  br::PatchMesh fine, coarse;
  CHECK(br::build_patch_mesh(arch(128, 256), {}, 3, 3, 1, &fine));
  CHECK(br::build_patch_mesh(arch(128, 256), {}, 3, 3, 16, &coarse));
  CHECK(fine.cols > m.cols && coarse.cols < m.cols);
  // The same points give the same grid.
  br::PatchMesh again;
  CHECK(br::build_patch_mesh(arch(128, 256), {}, 3, 3, 4, &again));
  CHECK(again.vertices.size() == m.vertices.size());
  for (size_t i = 0; i < m.vertices.size() && i < again.vertices.size(); ++i) {
    for (int k = 0; k < 3; ++k) {
      CHECK_BITS(double(m.vertices[i].pos[k]), double(again.vertices[i].pos[k]));
      CHECK_BITS(double(m.vertices[i].nrm[k]), double(again.vertices[i].nrm[k]));
    }
  }
}

TEST(a_gentle_arch_keeps_its_middle_with_its_level_of_detail) {
  // The curve's middle stands 3 units off the chord: within 4, so it is not halved.
  br::PatchMesh m;
  CHECK(br::build_patch_mesh(arch(128, 6), {}, 3, 3, 4, &m));
  CHECK(m.cols == 3 && m.rows == 2);
  CHECK(m.col_fine.size() == 3);
  if (m.col_fine.size() != 3) return;
  CHECK(m.col_fine[0] == 0 && m.col_fine[2] == 0);
  CHECK(std::fabs(m.col_fine[1] - 1.0f / 3) < 1e-6f);
  // The middle column sits on the curve, not at the control point.
  CHECK(m.vertices[1].pos[0] == 0 && m.vertices[1].pos[2] == 3);
}

TEST(a_patch_taller_than_wide_is_turned) {
  // The arch's control grid with rows and columns swapped: curved down the rows.
  const std::vector<br::Vertex> a = arch(128, 256);
  std::vector<br::Vertex> tall(9);
  for (int j = 0; j < 3; ++j) {
    for (int i = 0; i < 3; ++i) tall[size_t(i) * 3 + size_t(j)] = a[size_t(j) * 3 + size_t(i)];
  }
  br::PatchMesh m, wide;
  CHECK(br::build_patch_mesh(tall, {}, 3, 3, 4, &m));
  CHECK(br::build_patch_mesh(a, {}, 3, 3, 4, &wide));
  CHECK(m.cols == wide.cols && m.rows == 2);
  CHECK(m.col_fine.size() == size_t(m.cols) && m.row_fine.size() == 2);
}

TEST(a_tubes_seam_looks_round) {
  br::PatchMesh m;
  CHECK(br::build_patch_mesh(tube(), {}, 9, 3, 4, &m));
  CHECK(m.rows == 2 && m.cols >= 9);
  if (m.vertices.empty()) return;
  // The first and last columns are one place, and their normals agree: each looked across the
  // seam. Every normal points straight out from (or straight in to) the axis, all the same way.
  const br::Vertex& first = m.vertices[0];
  const br::Vertex& last = m.vertices[size_t(m.cols) - 1];
  CHECK(first.pos[0] == last.pos[0] && first.pos[1] == last.pos[1]);
  CHECK(std::fabs(first.nrm[0] - last.nrm[0]) < 1e-5f);
  CHECK(std::fabs(first.nrm[1] - last.nrm[1]) < 1e-5f);
  const double side = double(first.nrm[0]) * first.pos[0] + double(first.nrm[1]) * first.pos[1];
  CHECK(std::fabs(side) > 1);
  for (const br::Vertex& v : m.vertices) {
    const double out = double(v.nrm[0]) * v.pos[0] + double(v.nrm[1]) * v.pos[1];
    CHECK(out * side > 0);
    CHECK(std::fabs(v.nrm[2]) < 1e-5f);
  }
}

TEST(colours_blend_with_the_points) {
  const std::vector<br::Vertex> a = arch(128, 6);
  std::vector<uint8_t> rgba(36, 0);  // four bytes for each of the nine points
  for (int j = 0; j < 3; ++j) {
    // The left column black, the middle white, the right a mid grey; alpha whole.
    for (int k = 0; k < 3; ++k) rgba[size_t(j * 3 + 1) * 4 + size_t(k)] = 255;
    for (int k = 0; k < 3; ++k) rgba[size_t(j * 3 + 2) * 4 + size_t(k)] = 100;
    for (int i = 0; i < 3; ++i) rgba[size_t(j * 3 + i) * 4 + 3] = 255;
  }
  br::PatchMesh m;
  CHECK(br::build_patch_mesh(a, rgba, 3, 3, 4, &m));
  CHECK(m.cols == 3 && m.rgba.size() == m.vertices.size() * 4);
  if (m.rgba.size() != 24) return;
  // The ends keep theirs; the middle is the mean of its two half-way blends, each rounded down:
  // ((255 + 100) / 2 + (255 + 0) / 2) / 2 = (177 + 127) / 2 = 152.
  CHECK(m.rgba[0] == 0 && m.rgba[8] == 100 && m.rgba[4] == 152 && m.rgba[7] == 255);
}

TEST(no_grid_passes_the_line_limit) {
  // A long patch of many sharp pieces, asked for far finer than the limit allows.
  std::vector<br::Vertex> p;
  for (int j = 0; j < 3; ++j) {
    for (int i = 0; i < 33; ++i) {
      p.push_back(point(float(i) * 512, float(j) * 64, i % 2 == 1 ? 4096.0f : 0.0f, 0, 0));
    }
  }
  br::PatchMesh m;
  CHECK(br::build_patch_mesh(p, {}, 33, 3, 0.01f, &m));
  // The first pieces are halved until the list is full (some of their small pieces come out
  // flat and are thinned again); the pieces after them stay whole.
  CHECK(m.cols > 33 && m.cols <= br::kPatchMeshLines && m.rows == 2);
}

TEST(sizes_that_do_not_fit_are_refused) {
  br::PatchMesh m;
  CHECK(!br::build_patch_mesh(flat(4, 3), {}, 4, 3, 4, &m));
  CHECK(!br::build_patch_mesh(flat(3, 3), {}, 3, 5, 4, &m));
  CHECK(!br::build_patch_mesh(flat(3, 3), {}, 3, 3, 0, &m));
  CHECK(!br::build_patch_mesh(flat(3, 1), {}, 3, 1, 4, &m));
  const std::vector<uint8_t> short_rgba(8, 0);
  CHECK(!br::build_patch_mesh(flat(3, 3), short_rgba, 3, 3, 4, &m));
}

TEST(a_grids_triangles_face_the_way_its_normals_point) {
  br::PatchMesh m;
  CHECK(br::build_patch_mesh(arch(128, 256), {}, 3, 3, 4, &m));
  std::vector<uint32_t> idx;
  br::patch_mesh_indices(m.cols, m.rows, 0, &idx);
  CHECK(idx.size() == size_t(m.cols - 1) * size_t(m.rows - 1) * 6);
  for (size_t t = 0; t + 2 < idx.size(); t += 3) {
    const float* a = m.vertices[idx[t]].pos;
    const float* b = m.vertices[idx[t + 1]].pos;
    const float* c = m.vertices[idx[t + 2]].pos;
    const double e1[3] = {double(b[0]) - a[0], double(b[1]) - a[1], double(b[2]) - a[2]};
    const double e2[3] = {double(c[0]) - a[0], double(c[1]) - a[1], double(c[2]) - a[2]};
    const double n[3] = {e1[1] * e2[2] - e1[2] * e2[1], e1[2] * e2[0] - e1[0] * e2[2],
                         e1[0] * e2[1] - e1[1] * e2[0]};
    const float* vn = m.vertices[idx[t]].nrm;
    CHECK(n[0] * vn[0] + n[1] * vn[1] + n[2] * vn[2] > 0);
  }
}

TEST(a_46_maps_patch_reads_as_its_grid_with_a_colour_a_vertex) {
  std::vector<uint8_t> bytes;
  std::string error;
  CHECK_MSG(br::write_bsp(br::sample_fixture(), br::Family::v46, &bytes, &error), error);
  br::Map m;
  CHECK_MSG(br::read_bsp(bytes, &m, &error), error);
  CHECK(m.vertex_rgba.size() == m.vertices.size() * 4);
  CHECK(m.patch_grids.size() == 1);
  if (m.patch_grids.size() != 1) return;
  const br::PatchGrid& g = m.patch_grids[0];
  const br::Surface& s = m.surfaces[g.surface];
  CHECK(s.kind == br::SurfaceKind::patch && s.fog == -1);
  CHECK(g.cols >= 2 && g.rows >= 2);
  CHECK(s.count == uint32_t(g.cols - 1) * uint32_t(g.rows - 1) * 6);
  CHECK(size_t(g.mesh_vertex) + size_t(g.cols) * g.rows <= m.vertices.size());
  CHECK(size_t(g.fine) + g.cols + g.rows <= m.patch_fine.size());
  CHECK(m.indices[s.first] == g.mesh_vertex);
  // A coarser error draws it with fewer triangles; one out of range is refused.
  br::ReadOptions o;
  o.patch_error = 64;
  br::Map coarse;
  CHECK_MSG(br::read_bsp(bytes, &coarse, &error, o), error);
  CHECK(coarse.surfaces[g.surface].count <= s.count);
  o.patch_error = 0;
  br::Map none;
  CHECK(!br::read_bsp(bytes, &none, &error, o));
  CHECK(error.find("patch_error") != std::string::npos);
  CHECK(error.find("next:") != std::string::npos);
}

TEST(an_archs_grid_holds_golden) {
  br::PatchMesh m;
  std::vector<uint8_t> rgba(36);
  for (size_t i = 0; i < rgba.size(); ++i) rgba[i] = uint8_t(i * 37 + 11);
  CHECK(br::build_patch_mesh(arch(96, 144), rgba, 3, 3, 4, &m));
  const auto bits = [](float f) {
    uint32_t u;
    std::memcpy(&u, &f, 4);
    return uint64_t(u);
  };
  std::vector<std::vector<uint64_t>> rows;
  rows.push_back({uint64_t(m.cols), uint64_t(m.rows)});
  std::vector<uint64_t> fine;
  fine.reserve(m.col_fine.size() + m.row_fine.size());
  for (const float f : m.col_fine) fine.push_back(bits(f));
  for (const float f : m.row_fine) fine.push_back(bits(f));
  rows.push_back(fine);
  for (size_t i = 0; i < m.vertices.size(); ++i) {
    const br::Vertex& v = m.vertices[i];
    std::vector<uint64_t> row;
    for (const float x : v.pos) row.push_back(bits(x));
    for (const float x : v.st) row.push_back(bits(x));
    for (const float x : v.lm) row.push_back(bits(x));
    for (const float x : v.nrm) row.push_back(bits(x));
    row.push_back((uint64_t(m.rgba[i * 4]) << 24) | (uint64_t(m.rgba[i * 4 + 1]) << 16) |
                  (uint64_t(m.rgba[i * 4 + 2]) << 8) | m.rgba[i * 4 + 3]);
    rows.push_back(row);
  }
  std::string table =
      "# columns rows; the lines' levels of detail (columns, then rows); then a vertex a line: "
      "place-xyz texture-st lightmap-st normal-xyz colour (brush_patch_mesh_test)\n";
  for (const auto& row : rows) {
    for (size_t k = 0; k < row.size(); ++k) {
      char word[24];
      std::snprintf(word, sizeof word, "%llx", static_cast<unsigned long long>(row[k]));
      table += (k ? " " : "") + std::string(word);
    }
    table += "\n";
  }
  const char* write = std::getenv("GE_GOLDEN_WRITE");
  if (write && *write) {
    std::ofstream(ge::test::root_path(kGolden)) << table;
    std::printf("  wrote %s\n", kGolden);
    return;
  }
  const auto golden = ge::test::golden_rows(kGolden);
  CHECK(golden.size() == rows.size());
  for (size_t r = 0; r < golden.size() && r < rows.size(); ++r) CHECK(golden[r] == rows[r]);
}

}  // namespace
