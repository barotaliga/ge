// A CHARACTER WAITING FOR A DOOR: a doorway's area names a door and, by the markers that name the
// area, the places to wait beside it.
//
// - **In the area** (`rtcw_campaign_at_door`, called by the game while a character touches it): it
//   opens a shut door that needs no key. When the door does not open for it (it is on its way for
//   another, or shutting, or blocked a moment ago), and unless it is walking away from the door,
//   it takes the first marker that has room for it, that no other character waits at, and that it
//   can walk to in a straight line.
// - **Waiting** (`rtcw_campaign_doorway`): from rest, a chase, a look into something or a fight on
//   its feet it goes to the marker, shooting at its enemy, and stands there until the door has come
//   to rest; then it takes up what it was at (fighting where it stands if it was going after an
//   enemy). With no way to the marker it takes that up at once.
//
// ge:summary Return to Castle Wolfenstein's characters waiting beside a door for it to open
// ge:keywords rtcw campaign doorway ai_marker trigger_aidoor door-marker wait-for-door
// ge:skill shooter
// ge:test tests/rtcw_campaign_company_test.cpp
#pragma once

#include <cstdint>
#include <string_view>

#include "shooters_edge/games/rtcw/server/rtcw_campaign_think.hpp"

namespace shooters_edge::server {

// The door of the area a character is in, as it stands now.
struct RtcwDoorAhead {
  int32_t door = -1;
  std::string_view area{};  // the area's target name, which its markers target
  bool ready = false;       // it stands shut or open
  bool left_alone = false;  // it was blocked a moment ago
  int32_t user = -1;        // whom it last opened for
};
// It uses the door (left in the campaign's `uses`), and may be sent to a marker.
void rtcw_campaign_at_door(const RtcwGame& game, RtcwCampaign& campaign, int32_t slot,
                           const RtcwDoorAhead& ahead);

// Sent to a marker just now, it turns to waiting there: true when it does.
bool rtcw_campaign_turns_to_doorway(const RtcwThinker& t);
void rtcw_campaign_doorway(const RtcwThinker& t);

}  // namespace shooters_edge::server
