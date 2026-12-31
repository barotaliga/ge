// THE SERVER'S PART OF ONE RETURN TO CASTLE WOLFENSTEIN ENTITY, beside what clients are told.
//
// - **What clients are told** (`s`, games/rtcw/defs/rtcw_state.hpp): the record the wire sends.
// - **What the server reads** (`r`, `RtcwShared`): whether the entity is linked into the entity
//   space, who may be sent it (`sv_flags`, `single_client`), its box and contents, its place as
//   the rules know it this frame, the absolute box the space keeps, the owner a trace passes with
//   it, and the server time of its last event (an event a single player client hears even from
//   an entity it cannot see).
//
// The rules' own part of an entity (its spawn keys, scripts, thinking) is theirs; it sits beside
// this one by the same number.
//
// ge:summary Return to Castle Wolfenstein's entity as the server reads it: wire state, links,
// ge:summary flags, box, contents, owner
// ge:keywords rtcw rtcw-entity entity-shared sv-flags linked contents absmin absmax owner
// ge:keywords vis-dummy capsule single-client broadcast portal event-time rtcwtrace
// ge:skill shooter classic
// ge:test tests/rtcw_space_test.cpp
#pragma once

#include <cstdint>

#include "shooter/vec.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_contents.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_state.hpp"

namespace shooters_edge::server {

namespace gc = ge::classic;
namespace sh = ge::shooter;

// Who an entity is sent to, and how the server treats it (`RtcwShared::sv_flags`).
inline constexpr int32_t kRtcwSvNoClient = 0x1,  // sent to no client, whatever its effects
    kRtcwSvVisDummy = 0x4,    // never sent; when seen, the entity it names (`s.other_entity`) is
    kRtcwSvBot = 0x8,         // a bot's player
    kRtcwSvCast = 0x10,       // single player: one of the cast the rules run
    kRtcwSvBroadcast = 0x20,  // sent to every client
    kRtcwSvPortal = 0x40,     // a second view from `s.origin2` joins a snapshot
    kRtcwSvUseCurrentOrigin = 0x80,   // culled by `r.origin`, not `s.origin`
    kRtcwSvNoFootsteps = 0x100,       // its steps make no sound
    kRtcwSvCapsule = 0x200,           // traced as a capsule in its box, not as the box
    kRtcwSvVisDummyMultiple = 0x400,  // never sent; when seen, every entity naming it is
    kRtcwSvSingleClient = 0x800,      // sent to `single_client` alone
    kRtcwSvNoServerInfo = 0x1000,     // a player told no change of the server info
    kRtcwSvNotSingleClient = 0x2000;  // sent to all but `single_client`

// `s.solid` of an entity whose box is a brush model's.
inline constexpr int32_t kRtcwSolidBrushModel = 0xffffff;

struct RtcwShared {
  bool linked = false;     // in the entity space
  int32_t link_count = 0;  // times linked
  int32_t sv_flags = 0;
  int32_t single_client = 0;
  bool brush_model = false;  // its box is inline model `s.model`'s brushes, not `mins`/`maxs`
  sh::Vec3f mins, maxs;
  int32_t contents = 0;
  sh::Vec3f absmin, absmax;  // set by the link: the box in the world, a unit wider each way
  sh::Vec3f origin, angles;  // where it is this frame
  int32_t owner = gc::kRtcwEntityNone;
  int32_t event_time = 0;  // ms: the server time its last event was made
};

struct RtcwEnt {
  gc::RtcwEntityState s;
  RtcwShared r;
};

// A trace through the map and the entities.
struct RtcwTrace {
  bool all_solid = false, start_solid = false;
  float fraction = 1;
  sh::Vec3f end;
  sh::Vec3f normal;  // the plane hit
  int32_t surface_flags = 0;
  int32_t contents = 0;
  int32_t entity = gc::kRtcwEntityNone;  // the entity hit: kRtcwEntityWorld for the map
};

}  // namespace shooters_edge::server
