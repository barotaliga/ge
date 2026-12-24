// WINDOWS PLANNED AS PANES. A level keeps its windows as faces: polygons with a picture, some of
// them the two sides and the broken rim of one thick slab, some a picture of a window painted on a
// solid wall. `plan_glass` takes them as they come and says what a drawer needs to know of them as
// GLASS:
//
// - SHEETS: faces of one plane, one picture and one side that touch are one sheet, however
//   the level cut them up. A sheet has a frame of its own (`across`, `up`, metres from its middle).
// - THICKNESS: a sheet with another facing away behind it within `kThickest` is one side of a slab
//   that thick; a sheet on its own is a common pane.
// - RIMS: the sheet's outline, each length of it `free` where the slab's side shows there (a broken
//   or a cut edge standing in the air: it catches the light) or framed (set in a wall: it holds
//   dirt). A slab's narrow sides are sheets of kind `rim`.
// - PAINTED: a window that is a picture on a wall has nothing behind it, and only shines.
// - STANDS: where each window keeps its two rooms from (render/glass.hpp's cubes): points inside
//   the pane, one for every `kStandEvery` of its length, so a ray that leaves the pane starts close
//   to the cube it is looked up in. A painted window's stand a little before its wall. Windows that
//   lie close in one plane share theirs.
//
// - PORTALS: a teleporter's standing water (render/portal_water.hpp) is planned with the windows,
// as
//   sheets of kind `portal`: it stands in a level as a pane does and mirrors by the same rooms.
//
// Deterministic: the same faces in the same order give the same plan, on every platform.
//
// ge:summary A level's window faces planned as panes: sheets, thickness, free and framed rims
// ge:keywords glass window pane plan_glass sheet slab thickness rim broken-edge outline stand
// ge:keywords reflection painted-window portal teleporter column add_column turn_column
// ge:skill render
// ge:test tests/glass_plan_test.cpp
#pragma once

#include <cstdint>
#include <functional>
#include <span>
#include <vector>

#include "core/quat.hpp"

namespace ge::glass {

inline constexpr double kThickest = 0.6;         // m: two faces further apart are two panes
inline constexpr double kCommonPane = 0.012;     // m: a sheet with no other side
inline constexpr double kStandEvery = 2.6;       // m of a window's length for each stand
inline constexpr double kStandShare = 1.6;       // m: windows of one plane this near share stands
inline constexpr double kPaintedStandOff = 0.2;  // m before the wall a painted window's stand is

// A window's face as the level has it: a flat convex polygon, any way round.
struct Face {
  std::vector<core::Vec3> points;
  std::vector<double> uv;  // two a point: its place in the picture, in the picture's widths
  core::Vec3 normal;       // unit, out of the glass, toward who may see this face
  uint32_t picture = 0;    // the caller's
  bool painted = false;    // a picture of a window on a solid wall: nothing behind it
  bool portal = false;     // a teleporter's standing water
};

enum class Kind : uint8_t {
  pane,     // glass seen through its face
  rim,      // a slab's narrow side
  painted,  // a picture of a window on a wall
  portal,   // a teleporter's standing water, seen through its face
};

// A length of a sheet's outline, in the sheet's frame (m).
struct Edge {
  double a[2], b[2];
  bool free = false;  // the slab's side shows here
};

struct Corner {
  core::Vec3 at;
  double uv[2];
  double place[2];  // in the sheet's frame, m
};

struct Sheet {
  Kind kind = Kind::pane;
  uint32_t picture = 0;
  uint32_t window = 0;  // the body of glass it belongs to
  core::Vec3 middle, normal, across, up;
  double half[2] = {0, 0};  // the sheet's half size along `across` and `up`, m
  double thick = kCommonPane;
  uint32_t first_corner = 0, corners = 0;  // of Plan::corners: a triangle list
  uint32_t first_edge = 0, edges = 0;      // of Plan::edges
  uint32_t first_stand = 0, stands = 0;    // of Plan::stands, one after another along the window
  // Where a point lies among the stands: dot(at, stand_way) + stand_from is 0 at the first, 1 at
  // the next.
  core::Vec3 stand_way;
  double stand_from = 0;
  // A column's (add_column): its axis's middle and its radius at the foot and the top; 0: flat.
  core::Vec3 axis;
  double round[2] = {0, 0};
};

struct Plan {
  std::vector<Sheet> sheets;
  std::vector<Corner> corners;
  std::vector<Edge> edges;
  std::vector<core::Vec3> stands;
  uint32_t windows = 0;
};

// Whether the level is solid at a point.
using Solid = std::function<bool(const core::Vec3&)>;

// `solid` tells a rim that stands in the air from one set in a wall (a level often draws both);
// without it a length is free wherever the slab's side has a face.
Plan plan_glass(std::span<const Face> faces, const Solid& solid = {});

// A teleporter that stands as an upright column of water, open at its foot and top.
struct Column {
  core::Vec3 middle;
  double foot = 0.6, top = 0.6;  // m: its radius there
  double half = 1.4;             // m: half its height
};
// The column as one more sheet of the plan, of kind `portal`: a pane through it that always faces
// the eye (turn_column), with a stand in its middle.
void add_column(Plan& plan, const Column& column);
void turn_column(Sheet& sheet, const double eye[3]);

}  // namespace ge::glass
