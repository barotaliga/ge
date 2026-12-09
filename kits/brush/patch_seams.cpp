// Copyright (C) 1999-2005 Id Software, Inc. (GPL-2.0-or-later)
// Changed for gameengine2: rewritten in C++ in this engine's structure, names and number rules.
//
// Patches of one group made to meet (patch_seams.hpp). A grid's four borders are one shape here
// (`Border`: a walk over the grid's vertices and the list of levels its points number into), so
// each pass is one loop over pairs of borders. A pair of grids whose boxes stand apart is never
// walked: no two of their points can lie on each other.
//
// ge:summary Closes seams between patch grids and shares their lines' detail, border by border
// ge:keywords patch seam stitch border walk group box insert-line share detail v46
// ge:skill brush
// ge:test tests/brush_patch_seams_test.cpp
#include "brush/patch_seams.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <cstdint>
#include <map>
#include <vector>

namespace ge::brush {
namespace {

constexpr double kOn = 0.1;     // two points this near each way are one point
constexpr double kSame = 0.01;  // two neighbours this near are no gap to put a line in

// One border of a grid: `count` vertices from `first`, `step` apart. A border along a row
// numbers its points by column, so a line put in across it is a column.
struct Border {
  int first = 0, step = 1, count = 0;
  bool along_row = true;
  bool far = false;  // the last row or column, not the first
};

// The grid's borders in the order they are walked: its first row, last row, first column, last.
std::array<Border, 4> borders(const PatchMesh& m) {
  return {Border{0, 1, m.cols, true, false}, Border{(m.rows - 1) * m.cols, 1, m.cols, true, true},
          Border{0, m.cols, m.rows, false, false}, Border{m.cols - 1, m.cols, m.rows, false, true}};
}

const float* point(const PatchMesh& m, const Border& b, int i) {
  return m.vertices[size_t(b.first) + size_t(b.step) * size_t(i)].pos;
}

// Whether `a` and `b` lie within `reach` of each other along every axis.
bool within(const float a[3], const float b[3], double reach) {
  int near = 0;
  for (int k = 0; k < 3; ++k) near += std::fabs(double(a[k] - b[k])) > reach ? 0 : 1;
  return near == 3;
}

// Whether two neighbours on a border leave no gap to put a line in.
bool no_gap(const float a[3], const float b[3]) {
  int near = 0;
  for (int k = 0; k < 3; ++k) near += std::fabs(double(a[k] - b[k])) < kSame ? 1 : 0;
  return near == 3;
}

// Whether two of the border's inner points lie on each other.
bool folded(const PatchMesh& m, const Border& b) {
  for (int i = 1; i + 1 < b.count; ++i) {
    for (int j = i + 1; j + 1 < b.count; ++j) {
      if (within(point(m, b, i), point(m, b, j), kOn)) return true;
    }
  }
  return false;
}

struct Box {
  float low[3], high[3];
};

Box box_of(const PatchMesh& m) {
  Box box{{1e30f, 1e30f, 1e30f}, {-1e30f, -1e30f, -1e30f}};
  for (const Vertex& v : m.vertices) {
    for (int k = 0; k < 3; ++k) {
      box.low[k] = std::min(box.low[k], v.pos[k]);
      box.high[k] = std::max(box.high[k], v.pos[k]);
    }
  }
  return box;
}

bool apart(const Box& a, const Box& b) {
  for (int k = 0; k < 3; ++k) {
    if (a.low[k] - b.high[k] > 0.25f || b.low[k] - a.high[k] > 0.25f) return true;
  }
  return false;
}

// The map's patches by group, each group's in the map's order; groups too large are left out,
// and a patch whose ball is not a number is in none.
std::vector<std::vector<uint32_t>> grouped(std::span<const PatchGrid> grids) {
  std::map<std::array<uint32_t, 4>, size_t> seen;
  std::vector<std::vector<uint32_t>> groups;
  for (size_t i = 0; i < grids.size(); ++i) {
    const PatchGrid& g = grids[i];
    const float ball[4] = {g.lod_centre[0], g.lod_centre[1], g.lod_centre[2], g.lod_radius};
    std::array<uint32_t, 4> key;
    bool numbers = true;
    for (size_t k = 0; k < 4; ++k) {
      numbers = numbers && ball[k] == ball[k];
      key[k] = std::bit_cast<uint32_t>(ball[k] + 0.0f);  // either zero is one place
    }
    if (!numbers) continue;
    const auto [at, fresh] = seen.try_emplace(key, groups.size());
    if (fresh) groups.emplace_back();
    groups[at->second].push_back(uint32_t(i));
  }
  std::erase_if(groups, [](const std::vector<uint32_t>& g) { return g.size() > kPatchGroupMost; });
  return groups;
}

// One line into `into` where `from`'s borders show it a point short; false when none is.
bool close_one(const PatchMesh& from, PatchMesh* into) {
  const std::array<Border, 4> walked = borders(from);
  for (const int way : {+1, -1}) {
    for (const Border& a : walked) {
      if (folded(from, a)) continue;
      const std::vector<float>& levels = a.along_row ? from.col_fine : from.row_fine;
      // Threes of points: from the first forwards, or from the last backwards.
      for (int k = way > 0 ? 0 : a.count - 1; way > 0 ? k + 2 < a.count : k > 1; k += way * 2) {
        const float* first = point(from, a, k);
        const float* third = point(from, a, k + way * 2);
        for (const Border& b : borders(*into)) {
          if ((b.along_row ? into->cols : into->rows) >= kPatchMeshLines) continue;
          for (int l = 0; l + 1 < b.count; ++l) {
            const float* here = point(*into, b, l);
            const float* next = point(*into, b, l + 1);
            if (!within(first, here, kOn) || !within(third, next, kOn)) continue;
            if (no_gap(here, next)) continue;
            // The level is the line's after the first of the three; walking backwards from the
            // last point there is none, and the line always stays.
            const float level = k + 1 < a.count ? levels[size_t(k) + 1] : 0.0f;
            float through[3];
            std::copy_n(point(from, a, k + way), 3, through);
            const int on = b.far ? (b.along_row ? into->rows : into->cols) - 1 : 0;
            return patch_mesh_insert(into, !b.along_row, l + 1, on, through, level);
          }
        }
      }
    }
  }
  return false;
}

// Gives `to`'s lines the levels of `from`'s wherever inner border points of the two lie on each
// other; whether any did.
bool share_one(const PatchMesh& from, PatchMesh* to) {
  bool touched = false;
  const std::array<Border, 4> theirs = borders(*to);
  bool skip[4];
  for (int b = 0; b < 4; ++b) skip[b] = folded(*to, theirs[size_t(b)]);
  for (const Border& a : borders(from)) {
    if (folded(from, a)) continue;
    const std::vector<float>& levels = a.along_row ? from.col_fine : from.row_fine;
    for (int k = 1; k + 1 < a.count; ++k) {
      for (int b = 0; b < 4; ++b) {
        if (skip[b]) continue;
        const Border& other = theirs[size_t(b)];
        std::vector<float>& taken = other.along_row ? to->col_fine : to->row_fine;
        for (int l = 1; l + 1 < other.count; ++l) {
          if (!within(point(from, a, k), point(*to, other, l), kOn)) continue;
          taken[size_t(l)] = levels[size_t(k)];
          touched = true;
        }
      }
    }
  }
  return touched;
}

}  // namespace

int close_patch_seams(std::span<PatchMesh> meshes, std::span<const PatchGrid> grids) {
  int added = 0;
  std::vector<Box> boxes(meshes.size());
  for (const std::vector<uint32_t>& group : grouped(grids.first(meshes.size()))) {
    for (const uint32_t i : group) boxes[i] = box_of(meshes[i]);
    std::vector<bool> looked(group.size(), false);
    for (bool any = true; any;) {
      any = false;
      for (size_t g = 0; g < group.size(); ++g) {
        if (looked[g]) continue;
        looked[g] = any = true;
        for (size_t other = 0; other < group.size(); ++other) {
          const uint32_t from = group[g], into = group[other];
          // A grid may close a seam with itself: the source is a copy then.
          while (!apart(boxes[from], boxes[into]) &&
                 (from == into ? close_one(PatchMesh(meshes[from]), &meshes[into])
                               : close_one(meshes[from], &meshes[into]))) {
            ++added;
            looked[other] = false;
            boxes[into] = box_of(meshes[into]);
          }
        }
      }
    }
  }
  return added;
}

void share_patch_detail(std::span<PatchMesh> meshes, std::span<const PatchGrid> grids) {
  std::vector<Box> boxes(meshes.size());
  struct Spread {
    size_t from;  // the place in the group of the grid whose levels spread
    size_t next;  // and of the next grid it has yet to be held against
  };
  for (const std::vector<uint32_t>& group : grouped(grids.first(meshes.size()))) {
    for (const uint32_t i : group) boxes[i] = box_of(meshes[i]);
    std::vector<bool> settled(group.size(), false);
    std::vector<Spread> open;
    for (size_t g = 0; g < group.size(); ++g) {
      if (settled[g]) continue;
      settled[g] = true;
      // Every grid after `g` in the map's order, depth first from each grid that takes a level.
      open.push_back({g, g + 1});
      while (!open.empty()) {
        Spread& top = open.back();
        if (top.next >= group.size()) {
          open.pop_back();
          continue;
        }
        const size_t to = top.next++;
        if (settled[to] || apart(boxes[group[top.from]], boxes[group[to]])) continue;
        if (!share_one(meshes[group[top.from]], &meshes[group[to]])) continue;
        settled[to] = true;
        open.push_back({to, g + 1});
      }
    }
  }
}

}  // namespace ge::brush
