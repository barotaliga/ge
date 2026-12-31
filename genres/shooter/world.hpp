// THE SOLIDS OF ONE MOVE and the three questions the move asks of them: where does the player's
// box stop (`player_trace`), is the box free at a point (`box_free`), and what is at a point
// (`water_contents`, `brush_contents`).
//
// A move's list holds at most `kMaxSolids`: index 0 is the world, then the solid entities near
// the player (brush models such as doors, boxes, other players' boxes) in the order the server
// listed them; choosing them is the server's (M18o2). A brush model is traced through its
// player clip hull (hull 1) offset by its origin; a box is grown by the player's box (its mins
// minus the player's maxs, its maxs minus the player's mins) into a six-plane hull.
//
// `player_trace` traces each solid in turn, skipping (all but the world) those whose grown
// bounds miss the swept segment's bounds padded by 1; a trace that started in a solid counts as
// fraction 0; the smallest fraction wins, ties keeping the earlier solid, and the winner's
// index is the trace's `ent` (-1 when nothing was hit). Pure and allocation-free.
//
// A third kind, `brushes`, is a model of a map of the version 38 or 46 family traced through its
// brushes and curved patches (`ge::bsp::BrushTracer`) rather than a clip hull: the same player
// box, colliding with what a living player's box does (`kSqMaskPlayerSolid` but monsters' bodies,
// which the list holds as boxes), and its contents bits read back as the hull family's numbers
// (solid, lava, slime, water, empty). So the move, the nav and the bots ask one list whichever
// family the map is (M18v2c). The tracer is the caller's and outlives the list; a trace through
// it allocates nothing. WHOSE COLLISION RULES the trace follows (how far short of a wall the box
// stops, how the box is held: `ge::bsp::TraceRules`) is the tracer's, set by the game whose
// physics is on (`BrushTracer::set_rules`), not the map's: a game's collision goes with its
// physics onto another game's maps. The hit's contents bits and surface flags come back in
// `HullTrace::brush_bits` and `HullTrace::surface_flags`.
//
// ge:summary The solids of one move: the player box trace, the free-box test, point contents
// ge:keywords physent solid solids world brush-model box player_trace box_free water_contents
// ge:keywords brush_contents hull1 offset bounds touch brushes version-38 version-46 one-trace
// ge:keywords point_trace trace-rules surface-flags
// ge:skill shooter
// ge:test tests/shooter_world_test.cpp
#pragma once

#include <cstdint>

#include "shooter/hull.hpp"

namespace ge::bsp {
class BrushTracer;
}  // namespace ge::bsp

namespace ge::shooter {

constexpr int kMaxSolids = 64;

enum class SolidKind : uint8_t { brush, box, brushes };

struct Solid {
  SolidKind kind = SolidKind::brush;
  Vec3f origin;
  Vec3f mins, maxs;  // a box's extent about its origin; a brush model's bounds
  Hull point_hull;   // a brush model's hull 0
  Hull clip_hull;    // a brush model's hull 1 (the player's box)
  ge::bsp::BrushTracer* tracer = nullptr;  // `brushes`: the map's tracer
  uint32_t model = 0;                      // `brushes`: the map's model (0 the world)
  Vec3f angles;                            // `brushes`: turned so (`mins`/`maxs` the turned box's)
};

struct MoveWorld {
  Solid solids[kMaxSolids];
  int count = 0;  // solids[0] is the world
};

// Sweeps the player's box from `start` to `end` through every solid of the list.
HullTrace player_trace(const MoveWorld& world, Vec3f start, Vec3f end);
// Whether the player's box at `p` is outside every solid of the list.
bool box_free(const MoveWorld& world, Vec3f p);
// The same for a box of another size (another game's body, a crouch: shooter/body_boxes.hpp). A
// clip hull is cut for the player's box alone, so a hull solid answers as for that box; boxes and
// brush maps take the size asked.
HullTrace player_trace(const MoveWorld& world, Vec3f start, Vec3f end, Vec3f mins, Vec3f maxs);
bool box_free(const MoveWorld& world, Vec3f p, Vec3f mins, Vec3f maxs);
// The world's point hull at `p` (the water level's three samples read it alone).
int water_contents(const MoveWorld& world, Vec3f p);
// Every brush model's point hull at `p`: solid if any is solid, else the first answer that is
// not empty, else empty (the water jump's two samples).
int brush_contents(const MoveWorld& world, Vec3f p);
// The contents bits (brush_contents.hpp) of every brush map's model at `p`, all of them, a player
// clip's leaf too; 0 where a hull map is all there is.
int32_t brush_bits_at(const MoveWorld& world, Vec3f p);
// A point (a line, no box) traced through the world alone: sight and the floor under a point.
HullTrace point_trace(const MoveWorld& world, Vec3f start, Vec3f end);
// A box (`mins`..`maxs` about the line) swept from `start` to `end` through a `brushes` solid,
// colliding with what a shot does (solid and windows, not the player clip); world positions.
HullTrace solid_box_trace(const Solid& s, Vec3f start, Vec3f mins, Vec3f maxs, Vec3f end);
// What is at `p` in a solid of any brush kind, as the hull family's contents number.
int solid_point_contents(const Solid& s, Vec3f p);
// A solid of a brush map (38 or 46): its model `model` traced by `tracer`, bounds from
// `mins`/`maxs`.
Solid brushes_solid(ge::bsp::BrushTracer& tracer, uint32_t model, Vec3f origin, Vec3f mins,
                    Vec3f maxs);
// The same turned by `angles` about its origin (a door that turns down into a ramp), its bounds
// those of the turned box. The player's box stays upright, as in the move's own traces.
Solid turned_brushes_solid(ge::bsp::BrushTracer& tracer, uint32_t model, Vec3f origin, Vec3f mins,
                           Vec3f maxs, Vec3f angles);

}  // namespace ge::shooter
