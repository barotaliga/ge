// The players' votes in a multiplayer match of Return to Castle Wolfenstein: one calls for a
// restart, another map or a player's removal, the others say yes or no within half a minute, and
// more yeses than half the players carry it out three seconds later. The same yes or no answers
// whether the victim of a teammate complains; a player complained of often enough is removed.
//
// ge:summary Return to Castle Wolfenstein's votes called, cast and carried out, and complaints
// ge:keywords rtcw match vote callvote kick-vote map-vote complaint teamkill vote-flags
// ge:skill shooter
// ge:test tests/rtcw_match_votes_test.cpp
#pragma once

#include <string_view>
#include <vector>

#include "shooters_edge/games/rtcw/server/rtcw_match.hpp"

namespace shooters_edge::server {

// `callvote` and `vote`; false when `words` say something else.
bool rtcw_match_vote_typed(RtcwGameRules& r, int slot, const std::vector<std::string_view>& words);
void rtcw_match_votes_frame(RtcwGameRules& r);
// `victim` fell to its teammate `killer` and is asked whether it complains.
void rtcw_match_may_complain(RtcwGameRules& r, int32_t victim, int32_t killer);
// `slot` leaves: nobody complains of it any more.
void rtcw_match_complaints_dropped(RtcwGameRules& r, int slot);

}  // namespace shooters_edge::server
