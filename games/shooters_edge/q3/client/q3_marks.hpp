// THE MARKS A FIGHT LEAVES ON QUAKE III ARENA'S WALLS, and the shadow under whoever stands on
// its floors, as meshes of the classic picture.
//
// - **A mark** (`stamp`): a square of the weapon's size, turned by the caller's chance, cut out
//   of the map's surfaces where the shot ended (brush/mark_cut.hpp), so it bends round a corner
//   and stops at an edge. Surfaces a material calls bare (no impact, no marks) and fog take
//   none. Its pieces are kept: `kQ3MarkPieces` in all, the oldest making way.
// - **Its life** (`q3_mark_colour`): ten seconds, the last of them fading. A hole, a bullet's
//   dent and a burn darken the wall by their picture times their colour, so they fade by their
//   colour falling to nothing; the plasma's mark is laid over the wall, glows for 1.3 seconds,
//   cools to black by its third and fades at the end by growing clear.
// - **A stain** (`stain`): blood where a piece of a body first struck, cut, kept and aged as a
//   mark is; it fades at the end by growing clear.
// - **A shadow** (`q3_shadow_under`): a box 30 units square and 2 high let down 128 units from
//   the figure's place; where it lands, a mark 24 units to a side's half, darker the nearer the
//   floor is. Cut anew each frame and never kept. No floor in reach, or the figure in a solid:
//   none.
// - **A wake** (`q3_wake_on`): a figure with its feet in a liquid and its head out of it rings
//   the surface: a square 32 units to a side's half laid flat where a line from 32 over its
//   place to 24 under first meets the liquid. Made anew each frame, not cut to the map.
//
// One mesh a kind a frame, every piece a fan of its points, in every view of the frame alike.
//
// ge:summary Quake III's wall marks and figures' shadows: cut to the map, kept, faded, as meshes
// ge:keywords q3 marks q3-marks wall-mark bullet-hole burn plasma-mark shadow blob-shadow stamp
// ge:keywords q3_mark_colour q3_shadow_under mark-life fade classic-picture q3_wake_on wake
// ge:keywords water-ring splash-wake
// ge:skill render shooter classic
// ge:test tests/shooters_edge_q3_marks_test.cpp
#pragma once

#include <array>
#include <cstdint>
#include <span>
#include <vector>

#include "brush/app/material_draw.hpp"
#include "brush/map.hpp"
#include "brush/mark_cut.hpp"
#include "brush/trace.hpp"
#include "shooter/vec.hpp"
#include "shooters_edge/classic/app/q3_model_meshes.hpp"
#include "shooters_edge/client/world_things.hpp"
#include "shooters_edge/q3/client/q3_scene.hpp"
#include "shooters_edge/q3/client/q3_thing_read.hpp"

namespace shooters_edge::client {

inline constexpr int32_t kQ3MarkLifeMs = 10000;
inline constexpr uint32_t kQ3MarkPieces = 256;
// A mesh a frame at most: the shadows', one of each kind of mark, the stains', the wakes'.
inline constexpr uint32_t kQ3MarkRows = 7;

// What a mark's vertices are coloured `age_ms` after it was made, from its own colour (0..1).
std::array<uint8_t, 4> q3_mark_colour(Q3Mark kind, int32_t age_ms,
                                      const std::array<float, 3>& colour);

// A stain's, the same way.
std::array<uint8_t, 4> q3_stain_colour(int32_t age_ms);

// Where the shadow of whatever stands at `origin` falls, and how dark (0..1).
struct Q3Shadow {
  ge::shooter::Vec3f at;
  ge::shooter::Vec3f facing;  // the floor's
  float dark = 0;
};
bool q3_shadow_under(ge::brush::BrushTracer& world, const ge::shooter::Vec3f& origin,
                     Q3Shadow* out);

// Where the wake of a figure standing at `origin` lies on the liquid's surface: false when its
// feet are out of every liquid or its head is in one (or in a solid).
bool q3_wake_on(ge::brush::BrushTracer& world, const ge::shooter::Vec3f& origin,
                ge::shooter::Vec3f* at);

// What a frame of marks shows: the kept marks and stains, the shadows, the wakes.
struct Q3MarksShown {
  bool marks = true, shadows = true, wakes = true;
};

class Q3Marks {
 public:
  // At the world's read: the marks' materials join the read's scene.
  void read(const ThingsRead& r);
  // The most a frame's marks and shadows come to.
  Q3ThingSize room() const;

  // A mark of `kind`, `radius` to a side's half and turned `degrees`, pressed at `at` on a
  // surface that faces `facing`, at `now_ms` on the scene's clock.
  void stamp(const ge::brush::Map& map, Q3Mark kind, const ge::shooter::Vec3f& at,
             const ge::shooter::Vec3f& facing, float radius, float degrees,
             const std::array<float, 3>& colour, int32_t now_ms);
  // A stain of blood the same way.
  void stain(const ge::brush::Map& map, const ge::shooter::Vec3f& at,
             const ge::shooter::Vec3f& facing, float radius, float degrees, int32_t now_ms);

  // A figure's place and the way its legs face, degrees.
  struct Stands {
    ge::shooter::Vec3f origin;
    float yaw = 0;
  };
  // A frame's: the kept marks still alive at `now_ms` (the rest are let go), a shadow under
  // each of `standing` and a wake round each one wading (`world` null: neither), as `shown`
  // says, added to `list` while they fit in `most`.
  void add(const ge::brush::Map& map, ge::brush::BrushTracer* world, int32_t now_ms,
           std::span<const Stands> standing, Q3MarksShown shown, ge::classic::app::Q3MeshList& list,
           const ge::brush::app::MeshRoom& most);

  uint32_t kept() const { return uint32_t(pieces_.size()); }

 private:
  // A triangle trimmed to a mark's box has nine corners at most.
  struct Piece {
    int32_t born_ms = 0;
    uint8_t row = 0;  // which of the frame's meshes it goes in
    uint8_t count = 0;
    std::array<float, 3> colour{}, facing{};
    std::array<ge::brush::MarkPoint, 9> points{};
  };
  void press(const ge::brush::Map& map, uint8_t row, const ge::shooter::Vec3f& at,
             const ge::shooter::Vec3f& facing, float radius, float degrees,
             const std::array<float, 3>& colour, int32_t now_ms);
  void keep(const ge::brush::MarkCut& cut, const Piece& like);

  std::vector<Piece> pieces_;
  ge::brush::MarkCut cut_;
  std::vector<Piece> shadows_;  // a frame's shadows and wakes, made anew each time
  int32_t materials_[kQ3MarkRows] = {-1, -1, -1, -1, -1, -1, -1};  // by row
};

}  // namespace shooters_edge::client
