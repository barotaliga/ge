// RETURN TO CASTLE WOLFENSTEIN'S ENTITY SPACE: the kit's space (kits/gen3/space.hpp) over the
// server's entity (`RtcwEnt`) and trace, and the map's half over the kit's brush tracer
// (gen3/brush_collide.hpp). The sectors, linking, the box query, the traces and the contents at a
// point are the kit's; rtcw_space.cpp instantiates them, and callers call the kit's functions on
// a `RtcwSpace` (the pattern of a game on the kit: a contract, the types named, nothing wrapped).
//
// The player's move traces its box as the capsule it stands for (`space_trace_capsule`) against
// the map and brush models; other entities stay boxes, as the capsule flag changes no clip in
// either release. A sweep that never leaves a brush, and a position test inside a patch, leave
// the trace's contents unset (`rtcw_brush_collide` tells the tracer so).
//
// ge:summary Return to Castle Wolfenstein's entity space: the kit's space over the server's entity
// ge:keywords rtcw rtcw-space entity-space sector link trace point-contents brush-collide
// ge:keywords rtcwspacegame rtcw_brush_collide
// ge:skill shooter classic gen3
// ge:test tests/rtcw_space_test.cpp
#pragma once

#include <cstdint>

#include "gen3/space.hpp"
#include "shooters_edge/rtcw/server/rtcw_entity.hpp"

namespace ge::brush {
struct Map;
class BrushTracer;
enum class TraceRules : uint8_t;
}  // namespace ge::brush

namespace shooters_edge::server {

// What the kit's space reads of the server.
struct RtcwSpaceGame {
  using Ent = RtcwEnt;
  using Trace = RtcwTrace;
  static constexpr int kMaxEntities = gc::kRtcwMaxEntities;
  static constexpr int kEntityNone = gc::kRtcwEntityNone;
  static constexpr int kEntityWorld = gc::kRtcwEntityWorld;
  static constexpr int32_t kBody = gc::kRtcwBody;
  static constexpr int32_t kSolid = gc::kRtcwSolid;
  static constexpr int32_t kSolidBrushModel = shooters_edge::server::kRtcwSolidBrushModel;
  static sh::Vec3f sent_origin(const RtcwEnt& e) {
    return {e.s.origin[0], e.s.origin[1], e.s.origin[2]};
  }
  static sh::Vec3f sent_angles(const RtcwEnt& e) {
    return {e.s.angles[0], e.s.angles[1], e.s.angles[2]};
  }
};

// The map's half, and the map itself where it was read from one: the rules ask it what can be seen
// from where (rtcw_sight.hpp).
struct RtcwCollide : ge::gen3::Collide<RtcwTrace> {
  const ge::brush::Map* level = nullptr;
  ge::brush::BrushTracer* tracer = nullptr;  // what sweeps it
};
using RtcwSpace = ge::gen3::Space<RtcwSpaceGame>;

// The map's half over `tracer`, which (and its map) must outlive what it is given to.
RtcwCollide rtcw_brush_collide(ge::brush::BrushTracer& tracer);

// A map traced by another game's rules for as long as this lives: one player's move under that
// game's movement, the map's own rules again after it. Null: a map with no brushes to trace.
class RtcwRulesHeld {
 public:
  RtcwRulesHeld(ge::brush::BrushTracer* tracer, ge::brush::TraceRules rules);
  ~RtcwRulesHeld();
  RtcwRulesHeld(const RtcwRulesHeld&) = delete;
  RtcwRulesHeld& operator=(const RtcwRulesHeld&) = delete;

 private:
  ge::brush::BrushTracer* tracer_;
  ge::brush::TraceRules was_{};
};

}  // namespace shooters_edge::server
