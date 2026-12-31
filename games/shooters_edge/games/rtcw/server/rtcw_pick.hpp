// WHAT A RETURN TO CASTLE WOLFENSTEIN CLIENT IS SENT: the kit's snapshot pick (gen3/pick.hpp)
// with this game's flag bits, entities and eye. The walk is the kit's; this file says how the
// game's entities read to it and where the client looks from.
//
// - **The eye**: the player's origin raised by the view height, then moved sideways by the lean
//   (the view turned by half the lean about its roll, the eye shifted along its right axis), so
//   doors seen round a corner draw. Both releases lean.
// - **The flags**: nobody, one client, all but one, everyone, portals and the two stand-in kinds.
//   No client mask. A portal is looked through at once, with no range.
// - **Camera mode**: the player's entity carries the viewing-camera flag.
// - **Stand-ins**: a stand-in's master, and the entity a many-kind stand-in names, are both the
//   entity's other-entity number.
// - **Sent unseen**, only in the campaign's game type to the client on this machine: an entity
//   whose event is from this server frame, or a living player, is sent though not seen, and the
//   caller marks its copy in the snapshot not to be drawn (`kRtcwFlagNoDraw`). The server's own
//   entity is left as it is.
// - **The cap**: a snapshot lists at most 2048 entities.
//
// ge:summary What a Return to Castle Wolfenstein client is sent: the kit's pick with the game's
// ge:summary flags, eye, lean, stand-ins, camera mode and unseen sends
// ge:keywords rtcw rtcw-pick snapshot-entities visibility lean eye camera stand-in no-draw
// ge:keywords sent-unseen rtcw_pick rtcw_eye rtcw_pick_rules rtcw_pick_ent
// ge:skill net gen3 classic
// ge:test tests/rtcw_pick_test.cpp
#pragma once

#include <cstdint>
#include <span>

#include "gen3/pick.hpp"
#include "gen3/sight.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_entity.hpp"

namespace shooters_edge::server {

inline constexpr int kRtcwSnapshotCap = 2048;

// Where a client looks from: the view height above the origin, shifted by the lean.
sh::Vec3f rtcw_eye(const gc::RtcwPlayerState& ps);

// The game's flags and rules; `unseen` for the campaign's game type and the client on this machine.
constexpr ge::gen3::PickRules rtcw_pick_rules(bool unseen) {
  ge::gen3::PickRules rules;
  rules.flags.to_nobody = kRtcwSvNoClient;
  rules.flags.to_one = kRtcwSvSingleClient;
  rules.flags.to_all_but_one = kRtcwSvNotSingleClient;
  rules.flags.to_everyone = kRtcwSvBroadcast;
  rules.flags.portal = kRtcwSvPortal;
  rules.flags.stand_in = kRtcwSvVisDummy;
  rules.flags.stand_in_many = kRtcwSvVisDummyMultiple;
  rules.portal_range = false;
  rules.unseen = unseen;
  rules.cap = kRtcwSnapshotCap;
  return rules;
}

// How one entity reads to the walk; `server_time` is this frame's (ms), for the event rule.
ge::gen3::PickEnt rtcw_pick_ent(const RtcwEnt& e, int32_t server_time);

// What one client is sent. `ents` are the game's entities by number, `reach` where each one's box
// lies in the map's sight (kept as each is linked), `self` the client's own entity. The area mask
// is written to `areas` (bits set for the areas hidden, the client's form).
struct RtcwPickView {
  const gc::RtcwPlayerState* ps = nullptr;
  int32_t self = -1;
  bool unseen = false;  // the campaign's game type, the client on this machine
  int32_t server_time = 0;
};
void rtcw_pick(const ge::gen3::Sight& sight, std::span<const RtcwEnt> ents,
               std::span<const ge::gen3::SightReach> reach, const RtcwPickView& view,
               std::span<uint8_t> areas, ge::gen3::Picked& out);

}  // namespace shooters_edge::server
