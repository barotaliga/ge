// WHO IS HEARD AND WHO IS MUTED IN THE GAME PLAYING: the ignore lists (chat_ignore.hpp) and the
// choice of whose voice is heard (shooter/voice_from.hpp) put to the voices a server relayed.
//
// MUTED is one thing for chat and voice: a player named by `ignore`, one whose name `ignorenick`
// holds, or one of a team `ignore_team` holds. His chat to everyone is hidden and his voice is not
// played, and the scoreboard of every game marks him (`muted` of DemoState, Listen and Q2Bar: a bit
// a place; hud/mute_sign.hpp).
//
// A TEAM is the game's (`ClientModule::team_mates`; null: the same `team` key while the server's
// `teamplay` is on). A FRIEND is one of JOIN A GAME's (`sb_friends`), told by his name's plain
// letters. In a broadcast the team is that of the player watched.
//
// ge:summary Muted players and whose voice is heard, off the ignore lists and cl_voice_from
// ge:keywords voices-heard drop_voices muted_places mute voice-from ignore friends sb_friends
// ge:keywords team_mates listen_roster
// ge:skill shooter net
// ge:test tests/shooters_edge_voices_heard_test.cpp
#pragma once

#include <cstdint>
#include <string_view>
#include <vector>

#include "console/chat_ignore.hpp"
#include "shooter/voice_from.hpp"
#include "shooters_edge/client/chat/chat_ignore.hpp"
#include "shooters_edge/client/demos/demo.hpp"
#include "shooters_edge/client/listen/listen.hpp"

namespace shooters_edge::client {

// The places muted now, a bit each (never the player's own). A place newly taken since the last
// look is no longer ignored, as for chat.
uint32_t muted_places(QwIgnore& g, const ge::console::ChatRoster& r);

// Whether a name is one of `friends` (`sb_friends`: names with semicolons between).
bool friend_named(std::string_view friends, std::string_view name);

// The voices of a server joined held to the choice: those not let in taken out of `s.voice`, and
// `s.muted` filled in for the scoreboard.
void drop_voices(QwIgnore& g, const ge::shooter::VoiceFromSettings& from, DemoState& s);
// The same in the window's own match: `l.voices` and `l.muted`.
void drop_voices(QwIgnore& g, const ge::shooter::VoiceFromSettings& from, Listen& l);

// The players of the window's own match, as the ignore lists read them (nobody in a campaign).
ge::console::ChatRoster listen_roster(const Listen& l);

}  // namespace shooters_edge::client
