// WHAT A SINGLE PLAYER CHARACTER SEES: whether one body is in another's sight this check.
//
// - **The view's width.** A character looks with its field-of-view attribute widened by its mood
//   (relaxed 1, query and alert 1.5, combat 2). No attribute (the player) is a half turn. A zoomed
//   sniper narrows it to 0.8; anyone who has fought before sees at least three quarters of a turn
//   otherwise; an alert character that saw the body at its last check sees all round.
// - **In the view.** Pitch and yaw are each taken on the 65536 steps an angle is sent in, and the
//   direction to the body's middle must lie within half the width either way of the view on both.
// - **In range.** A character (not the player) sees no farther than its alertness attribute, from
//   its eye to the body's middle.
// - **Just loaded.** For two seconds after a save is loaded the player goes unseen by anyone who
//   has never seen them.
// - **Line of sight.** From the viewer's eye (its origin raised by its view height) up to five
// lines
//   are tried, and any one that gets through is enough: to the body's middle, its bottom, its top,
//   then to its middle from the eye moved sideways by the body's half width less half a unit, to
//   one side and then the other. Only solid and the brushes marked against sight stop a line. A
//   line that crosses into water, lava or slime is traced on through it; when the eye is in a
//   liquid the target is not, the line is traced from the target back to the eye. A viewer that is
//   a client (the player or a character) gates the first three lines on the map's potential
//   visibility between the eye and the point, and skips the side lines when none of the three
//   passed it. A body marked not to be targeted is never seen.
//
// The world answers the traces, contents and visibility through `RtcwSightWorld`; where the
// viewer's eye is and which way it looks (its head, or its origin and view) is the caller's.
//
// ge:summary Return to Castle Wolfenstein's character sight:
// ge:summary field of view by mood, range, the load grace, five lines of sight through liquids
// ge:keywords rtcw cast sight field-of-view fov alertness line-of-sight visibility ai-nosight
// ge:keywords pvs water-sight notarget zoom
// ge:skill shooter
// ge:test tests/rtcw_cast_sight_test.cpp
#pragma once

#include "shooter/vec.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_cast_table.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_entity.hpp"

#include <cstdint>

namespace shooters_edge::server {

// What the map and its entities answer for a sight check.
struct RtcwSightWorld {
  const void* ctx = nullptr;
  // A line from `a` to `b` stopped by `mask`, passing through entity `pass` (none: no entity).
  RtcwTrace (*trace)(const void* ctx, ge::shooter::Vec3f a, ge::shooter::Vec3f b, int32_t pass,
                     int32_t mask) = nullptr;
  // The contents at a point, entity `pass` left out.
  int32_t (*contents)(const void* ctx, ge::shooter::Vec3f p, int32_t pass) = nullptr;
  // Whether the map's potential visibility joins the two points.
  bool (*joined)(const void* ctx, ge::shooter::Vec3f a, ge::shooter::Vec3f b) = nullptr;
};

// One body as a sight check sees it.
struct RtcwSightBody {
  int32_t number = 0;
  ge::shooter::Vec3f origin;
  ge::shooter::Vec3f mins, maxs;
  float view_height = 0;  // the eye above the origin
  bool not_target = false;
};

// The viewer's state of mind that sets the view's width.
struct RtcwSightMood {
  float fov = 0;  // the field-of-view attribute (0: the player)
  ge::classic::RtcwCastState state = ge::classic::RtcwCastState::kRelaxed;
  bool zooming = false;
  bool fought = false;    // has had an enemy before
  bool saw_last = false;  // the body was seen at the last check
};

float rtcw_sight_width(const RtcwSightMood& mood);

// Whether `toward` (angles) lies within `width` degrees centred on `view` (angles).
bool rtcw_sight_in_view(ge::shooter::Vec3f view, float width, ge::shooter::Vec3f toward);

// Whether any of the lines of sight from `viewer`'s eye reaches `target`. `gate` asks the map's
// potential visibility first (a character looking, not a thrown thing).
bool rtcw_sight_lines(const RtcwSightWorld& world, const RtcwSightBody& viewer,
                      const RtcwSightBody& target, bool gate);

// One whole check of a character looking.
struct RtcwSightLook {
  RtcwSightMood mood;
  ge::shooter::Vec3f eye;   // where the viewer looks from (its head)
  ge::shooter::Vec3f view;  // the angles it looks along
  float alertness = 0;      // the farthest it sees (0: no limit, the player)
  bool target_is_player = false;
  bool target_ever_seen = false;
  int32_t since_load_ms = -1;  // ms since a save was loaded (negative: none)
};

bool rtcw_sight_check(const RtcwSightWorld& world, const RtcwSightLook& look,
                      const RtcwSightBody& viewer, const RtcwSightBody& target);

}  // namespace shooters_edge::server
