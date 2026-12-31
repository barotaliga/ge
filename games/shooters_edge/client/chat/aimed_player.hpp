// WHO THE PLAYER AIMS AT AND WHO HURT HIM LAST, in the games whose servers tell neither (Quake,
// QuakeWorld, Quake II): worked out from what the client is sent, for the words that go to them
// (shooters_edge/classic/target_words.hpp). A game whose snapshots name them hands in its own.
//
// - **Aimed at** (`aimed_player`): the player nearest the view's line, in sight, by team chat's
//   pointing (team_point.hpp). A cloaked one is not named: the eyes give no name away.
// - **Hurt by** (`hurt_frame`, once a frame): the killer a death line names (the frag feed's
//   reading), and, where the server says where a blow came from, the player standing there: a
//   shot or a swing comes from its owner's middle. A missile's blow comes from the missile, so it
//   names nobody unless the missile kills.
// - **Said aloud** (`add_aimed_words`): these servers have no private word, so the line goes to
//   everyone, begun with his name.
//
// ge:summary The player aimed at and the last attacker where no server says: for tell_target
// ge:keywords aimed_player hurt_frame attacker last-attacker tell_target tell_attacker blow
// ge:keywords obituary killed_by add_aimed_words chat_target chat_attacker
// ge:skill shooter console
// ge:test tests/shooters_edge_aimed_player_test.cpp
#pragma once

#include <cstdint>
#include <string>

#include "console/view.hpp"
#include "shooter/vec.hpp"
#include "shooters_edge/client/chat/team_chat.hpp"

namespace shooters_edge::hud {
struct Hud;
}

namespace shooters_edge::client {

// How far from a player's middle (his box's, this far over his origin) a blow of his own may be
// said to come from: half his width and what a frame's going on moves him.
inline constexpr float kBlowFromUnits = 24, kBodyMiddle = 4;

// The name of the player aimed at this frame, as it can be said; "": none.
std::string aimed_player(const ge::console::Console& con, const TeamChat& chat);

// This frame's news of who hurt the player, kept as `chat.attacker`: `blows` he took so far, the
// newest `from` there; the killer `hud` read off a death line (taken from it).
void hurt_frame(TeamChat& chat, hud::Hud& hud, int64_t blows, ge::shooter::Vec3f from);

// tell_target, tell_attacker, chat_target and chat_attacker over `chat` (it outlives `con`'s use of
// them).
void add_aimed_words(ge::console::Console& con, const TeamChat& chat,
                     ge::console::ConsoleView* view);

}  // namespace shooters_edge::client
