// Copyright (C) 1999-2005 Id Software, Inc. (GPL-2.0-or-later)
// Changed for gameengine2: rewritten in C++ in this engine's structure, names and number rules.
//
// Cuts a patch into its grid (patch_mesh.hpp says what each step is for). The grid is a list of
// lines, each a list of points: `cut` halves along the list, `turned` gives the same grid as
// lines the other way. A line's mark (its level of detail, or that it is flat) sits at the
// line's place in the list: halving a piece clears the mark at the piece's far end, which is how
// a piece halved twice leaves its first new end always drawn.
//
// Every sum and product is one float operation in the order written, so the same control points
// give the same grid on every machine (tests/golden/brush_patch_mesh.txt).
//
// ge:summary Cuts a patch's control grid into its drawn grid: lines halved, thinned, normals
// ge:keywords patch mesh grid lines cut halve stray flat mark fine turned onto-curve normals seam
// ge:skill brush
// ge:test tests/brush_patch_mesh_test.cpp
#include "brush/patch_mesh.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <utility>

namespace ge::brush {

namespace {

constexpr float kFlat = 0.1f;  // a curve this near its chord is a straight piece

struct Point {
  float pos[3] = {}, st[2] = {}, lm[2] = {};
  uint8_t rgba[4] = {};
};
using Line = std::vector<Point>;

struct Mark {
  float fine = 0;
  bool flat = false;
};

Point mean(const Point& a, const Point& b) {
  Point m;
  for (int k = 0; k < 3; ++k) m.pos[k] = 0.5f * (a.pos[k] + b.pos[k]);
  for (int k = 0; k < 2; ++k) {
    m.st[k] = 0.5f * (a.st[k] + b.st[k]);
    m.lm[k] = 0.5f * (a.lm[k] + b.lm[k]);
  }
  for (int k = 0; k < 4; ++k) m.rgba[k] = uint8_t((unsigned(a.rgba[k]) + b.rgba[k]) >> 1);
  return m;
}

float dot(const float a[3], const float b[3]) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }

// `v` at length 1; false (and zero) when it has no length.
bool unit(float v[3]) {
  const float len = std::sqrt(dot(v, v));
  if (len == 0) {
    v[0] = v[1] = v[2] = 0;
    return false;
  }
  const float inv = 1 / len;
  for (int k = 0; k < 3; ++k) v[k] *= inv;
  return true;
}

// The square of how far the middle of the curve `a`, `b`, `c` shape stands from the straight
// line through `a` and `c`.
float stray_sq(const Point& a, const Point& b, const Point& c) {
  float mid[3], along[3], off[3];
  for (int k = 0; k < 3; ++k) {
    mid[k] = (a.pos[k] + b.pos[k] * 2 + c.pos[k]) * 0.25f - a.pos[k];
    along[k] = c.pos[k] - a.pos[k];
  }
  unit(along);
  const float d = dot(mid, along);
  for (int k = 0; k < 3; ++k) off[k] = mid[k] - along[k] * d;
  return dot(off, off);
}

// Halves along `lines` until every piece is flat or within `error`, marking each piece's middle.
void cut(std::vector<Line>& lines, std::vector<Mark>& marks, float error) {
  marks.assign(lines.size(), Mark{});
  const size_t points = lines.front().size();
  size_t at = 0;
  while (at + 2 < lines.size()) {
    float worst = 0;
    for (size_t p = 0; p < points; ++p) {
      const float s = stray_sq(lines[at][p], lines[at + 1][p], lines[at + 2][p]);
      if (s > worst) worst = s;
    }
    const float gap = std::sqrt(worst);
    if (gap < kFlat) {
      marks[at + 1].flat = true;
      at += 2;
      continue;
    }
    if (lines.size() + 2 > size_t(kPatchMeshLines) || gap <= error) {
      marks[at + 1].fine = 1.0f / gap;
      at += 2;
      continue;
    }
    Line early(points), middle(points), late(points);
    for (size_t p = 0; p < points; ++p) {
      early[p] = mean(lines[at][p], lines[at + 1][p]);
      late[p] = mean(lines[at + 1][p], lines[at + 2][p]);
      middle[p] = mean(early[p], late[p]);
    }
    lines[at + 1] = std::move(early);
    lines.insert(lines.begin() + ptrdiff_t(at) + 2, {std::move(middle), std::move(late)});
    marks[at + 2] = Mark{};
    marks.insert(marks.begin() + ptrdiff_t(at) + 1, {Mark{}, Mark{1.0f / gap, false}});
    // The first half is measured again from the same place.
  }
}

std::vector<Line> turned(const std::vector<Line>& lines) {
  std::vector<Line> out(lines.front().size(), Line(lines.size()));
  for (size_t i = 0; i < lines.size(); ++i) {
    for (size_t j = 0; j < out.size(); ++j) out[j][i] = lines[i][j];
  }
  return out;
}

// A control point moved to the middle of the curve it shapes between its two neighbours.
Point onto_curve(const Point& before, const Point& at, const Point& after) {
  return mean(mean(at, after), mean(at, before));
}

// The grid as it is handed out: rows of `cols` points.
struct Grid {
  int cols = 0, rows = 0;
  std::vector<Point> points;
  std::vector<float> col_fine, row_fine;
  const Point& at(int c, int r) const { return points[size_t(r) * size_t(cols) + size_t(c)]; }
};

// Whether the grid's first and last columns (or, with `down`, rows) lie within a unit of each
// other all along.
bool closes(const Grid& g, bool down) {
  const int n = down ? g.cols : g.rows;
  for (int i = 0; i < n; ++i) {
    const Point& a = down ? g.at(i, 0) : g.at(0, i);
    const Point& b = down ? g.at(i, g.rows - 1) : g.at(g.cols - 1, i);
    const float d[3] = {a.pos[0] - b.pos[0], a.pos[1] - b.pos[1], a.pos[2] - b.pos[2]};
    if (dot(d, d) > 1.0f) return false;
  }
  return true;
}

// `at` moved `by` places along a line of `n`; past an end it comes round a closed line (whose
// two ends are one point), else −1.
int moved(int at, int by, int n, bool closed) {
  int to = at + by;
  if (closed && to < 0) {
    to += n - 1;
  } else if (closed && to >= n) {
    to -= n - 1;
  }
  return to >= 0 && to < n ? to : -1;
}

// The eight ways from a point to its neighbours are numbered round it: way 0 a row on, each next
// one an eighth of a turn further. One way's step along the columns; along the rows it is the
// step of the way a quarter turn before it.
constexpr int column_step(int way) {
  const int eighth = ((way % 8) + 8) % 8;
  if (eighth % 4 == 0) return 0;
  return eighth < 4 ? 1 : -1;
}

// The unit way from the point at (c, r) toward its neighbour along `way`: the nearest of up to
// three steps off that is not on the same spot. False when the grid ends first or none is.
bool spoke_toward(const Grid& g, int c, int r, const int way[2], const bool round[2],
                  float spoke[3]) {
  const float* here = g.at(c, r).pos;
  for (int steps = 1; steps <= 3; ++steps) {
    const int x = moved(c, way[0] * steps, g.cols, round[0]);
    const int y = moved(r, way[1] * steps, g.rows, round[1]);
    if (x < 0 || y < 0) return false;
    const float* there = g.at(x, y).pos;
    for (int a = 0; a < 3; ++a) spoke[a] = there[a] - here[a];
    if (unit(spoke)) return true;
  }
  return false;
}

// Each point's normal from the facets round it, in the order of its eight neighbours.
void normals(const Grid& g, std::vector<Vertex>* out) {
  const bool round[2] = {closes(g, false), closes(g, true)};
  Vertex* vertex = out->data();
  for (int r = 0; r < g.rows; ++r) {
    for (int c = 0; c < g.cols; ++c, ++vertex) {
      float spoke[8][3] = {};
      bool found[8];
      for (int k = 0; k < 8; ++k) {
        const int way[2] = {column_step(k), column_step(k + 2)};
        found[k] = spoke_toward(g, c, r, way, round, spoke[k]);
      }
      // A facet between each two spokes that follow one another, square to both.
      float normal[3] = {};
      for (int k = 0; k < 8; ++k) {
        const int next = (k + 1) % 8;
        if (!found[k] || !found[next]) continue;
        const float* p = spoke[next];
        const float* q = spoke[k];
        float facet[3] = {p[1] * q[2] - p[2] * q[1], p[2] * q[0] - p[0] * q[2],
                          p[0] * q[1] - p[1] * q[0]};
        if (!unit(facet)) continue;
        for (int a = 0; a < 3; ++a) normal[a] += facet[a];
      }
      unit(normal);
      std::copy(normal, normal + 3, vertex->nrm);
    }
  }
}

}  // namespace

bool build_patch_mesh(std::span<const Vertex> control, std::span<const uint8_t> rgba, int width,
                      int height, float error, PatchMesh* out) {
  if (width < 3 || height < 3 || width % 2 == 0 || height % 2 == 0 || width > kPatchMeshLines ||
      height > kPatchMeshLines || control.size() != size_t(width) * size_t(height) ||
      !(error > 0) || (!rgba.empty() && rgba.size() != control.size() * 4)) {
    return false;
  }
  // The columns as lines, cut; then the rows.
  const auto wide = size_t(width), tall = size_t(height);
  std::vector<Line> lines(wide, Line(tall));
  for (int y = 0; y < height; ++y) {
    for (int x = 0; x < width; ++x) {
      const size_t i = size_t(y) * size_t(width) + size_t(x);
      Point& p = lines[size_t(x)][size_t(y)];
      for (int k = 0; k < 3; ++k) p.pos[k] = control[i].pos[k];
      for (int k = 0; k < 2; ++k) p.st[k] = control[i].st[k], p.lm[k] = control[i].lm[k];
      for (int k = 0; k < 4 && !rgba.empty(); ++k) p.rgba[k] = rgba[i * 4 + size_t(k)];
    }
  }
  std::vector<Mark> col_marks, row_marks;
  cut(lines, col_marks, error);
  lines = turned(lines);
  cut(lines, row_marks, error);

  const size_t rows = lines.size(), cols = lines.front().size();
  for (size_t x = 0; x < cols; ++x) {
    for (size_t y = 1; y + 1 < rows; y += 2) {
      lines[y][x] = onto_curve(lines[y - 1][x], lines[y][x], lines[y + 1][x]);
    }
  }
  for (size_t y = 0; y < rows; ++y) {
    for (size_t x = 1; x + 1 < cols; x += 2) {
      lines[y][x] = onto_curve(lines[y][x - 1], lines[y][x], lines[y][x + 1]);
    }
  }

  // Thinned: the flat lines out.
  Grid g;
  std::vector<size_t> keep_cols, keep_rows;
  for (size_t x = 0; x < cols; ++x) {
    if (!col_marks[x].flat) keep_cols.push_back(x), g.col_fine.push_back(col_marks[x].fine);
  }
  for (size_t y = 0; y < rows; ++y) {
    if (!row_marks[y].flat) keep_rows.push_back(y), g.row_fine.push_back(row_marks[y].fine);
  }
  g.cols = int(keep_cols.size());
  g.rows = int(keep_rows.size());
  g.points.reserve(keep_cols.size() * keep_rows.size());
  for (const size_t y : keep_rows) {
    for (const size_t x : keep_cols) g.points.push_back(lines[y][x]);
  }

  // Turned a quarter when it is taller than wide: the last row becomes the first column.
  if (g.rows > g.cols) {
    Grid t;
    t.cols = g.rows;
    t.rows = g.cols;
    t.points.reserve(g.points.size());
    for (int r = 0; r < t.rows; ++r) {
      for (int c = 0; c < t.cols; ++c) t.points.push_back(g.at(r, g.rows - 1 - c));
    }
    t.col_fine.assign(g.row_fine.rbegin(), g.row_fine.rend());
    t.row_fine = g.col_fine;
    g = std::move(t);
  }

  out->cols = g.cols;
  out->rows = g.rows;
  out->col_fine = g.col_fine;
  out->row_fine = g.row_fine;
  out->vertices.assign(g.points.size(), Vertex{});
  out->rgba.clear();
  for (size_t i = 0; i < g.points.size(); ++i) {
    const Point& p = g.points[i];
    Vertex& v = out->vertices[i];
    for (int k = 0; k < 3; ++k) v.pos[k] = p.pos[k];
    for (int k = 0; k < 2; ++k) v.st[k] = p.st[k], v.lm[k] = p.lm[k];
    if (!rgba.empty()) out->rgba.insert(out->rgba.end(), p.rgba, p.rgba + 4);
  }
  normals(g, &out->vertices);
  return true;
}

bool patch_mesh_insert(PatchMesh* mesh, bool row, int at, int on, const float point[3],
                       float fine) {
  const int lines = row ? mesh->rows : mesh->cols, length = row ? mesh->cols : mesh->rows;
  if (lines >= kPatchMeshLines || at < 1 || at >= lines || on < 0 || on >= length) return false;
  const bool coloured = !mesh->rgba.empty();
  // The grid again with room for the line: every old vertex at its new place.
  const int cols = mesh->cols + (row ? 0 : 1), rows = mesh->rows + (row ? 1 : 0);
  std::vector<Vertex> vertices(size_t(cols) * size_t(rows));
  std::vector<uint8_t> rgba(coloured ? vertices.size() * 4 : 0);
  const auto old_at = [&](int c, int r) { return size_t(r) * size_t(mesh->cols) + size_t(c); };
  const auto new_at = [&](int c, int r) { return size_t(r) * size_t(cols) + size_t(c); };
  for (int r = 0; r < mesh->rows; ++r) {
    for (int c = 0; c < mesh->cols; ++c) {
      const size_t to = new_at(c + (!row && c >= at ? 1 : 0), r + (row && r >= at ? 1 : 0));
      vertices[to] = mesh->vertices[old_at(c, r)];
      if (coloured) std::copy_n(&mesh->rgba[old_at(c, r) * 4], 4, &rgba[to * 4]);
    }
  }
  for (int i = 0; i < length; ++i) {
    const size_t before = row ? old_at(i, at - 1) : old_at(at - 1, i);
    const size_t after = row ? old_at(i, at) : old_at(at, i);
    const size_t to = row ? new_at(i, at) : new_at(at, i);
    const Vertex& a = mesh->vertices[before];
    const Vertex& b = mesh->vertices[after];
    Vertex& made = vertices[to];
    for (int k = 0; k < 3; ++k) made.pos[k] = i == on ? point[k] : 0.5f * (a.pos[k] + b.pos[k]);
    for (int k = 0; k < 2; ++k) {
      made.st[k] = 0.5f * (a.st[k] + b.st[k]);
      made.lm[k] = 0.5f * (a.lm[k] + b.lm[k]);
    }
    for (size_t k = 0; coloured && k < 4; ++k) {
      rgba[to * 4 + k] =
          uint8_t((unsigned(mesh->rgba[before * 4 + k]) + mesh->rgba[after * 4 + k]) >> 1);
    }
  }
  std::vector<float>& fines = row ? mesh->row_fine : mesh->col_fine;
  fines.insert(fines.begin() + at, fine);
  mesh->cols = cols;
  mesh->rows = rows;
  mesh->vertices = std::move(vertices);
  mesh->rgba = std::move(rgba);
  Grid g;
  g.cols = cols;
  g.rows = rows;
  g.points.resize(mesh->vertices.size());
  for (size_t i = 0; i < g.points.size(); ++i) {
    std::copy_n(mesh->vertices[i].pos, 3, g.points[i].pos);
  }
  normals(g, &mesh->vertices);
  return true;
}

void patch_mesh_indices(int cols, int rows, uint32_t base, std::vector<uint32_t>* out) {
  for (int r = 0; r + 1 < rows; ++r) {
    for (int c = 0; c + 1 < cols; ++c) {
      const uint32_t a = base + uint32_t(r * cols + c), b = a + 1;
      const uint32_t d = a + uint32_t(cols), e = d + 1;
      out->insert(out->end(), {a, b, d, b, e, d});
    }
  }
}

void patch_mesh_indices(std::span<const uint16_t> cols_kept, int cols, int rows, uint32_t base,
                        std::vector<uint32_t>* out) {
  for (int r = 0; r + 1 < rows; ++r) {
    const uint32_t line = base + uint32_t(r * cols);
    for (size_t k = 0; k + 1 < cols_kept.size(); ++k) {
      const uint32_t a = line + cols_kept[k], b = line + cols_kept[k + 1];
      const uint32_t d = a + uint32_t(cols), e = b + uint32_t(cols);
      out->insert(out->end(), {a, b, d, b, e, d});
    }
  }
}

}  // namespace ge::brush
