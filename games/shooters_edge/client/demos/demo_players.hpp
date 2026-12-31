// WHO STANDS WHERE IN A RECORDING'S FRAME, asked of the shared state alone, for whatever shows the
// players from outside them (the live map). The games tell of a player in their own ways: some by
// a model on his entity, some by a player with no model whose look comes apart (his parts put
// together by the game's own scene), and some leave the player whose eye it is out of the frame
// altogether. One answer covers them all, so a newly ported game's players are found with no code
// of its own:
//
// - a player with a model stands where his entity does;
// - one with none stands there when the frame marks him present, unless his game says that a player
//   without a model is hidden (`ClientModule::modelless_is_hidden`);
// - the one whose eye it is, when the frame lists him nowhere, stands under his own eye.
//
// A spectator never stands. HELD FOR EVERY GAME by tests/shooters_edge_live_map_games_test.cpp,
// which plays each client module's `sample_recording`.
//
// ge:summary Where each player of a recording's frame stands, for any game, model or none
// ge:keywords demo-players player_stands can_follow present no-model own-eye live-map followed
// ge:keywords followed_name scores-row page_following
// ge:keywords modelless_is_hidden sample_recording port-contract
// ge:skill replay shooter
// ge:test tests/shooters_edge_live_map_games_test.cpp tests/shooters_edge_watched_player_test.cpp
#pragma once

#include <string>

#include "shooters_edge/client/demos/demo.hpp"

namespace shooters_edge::client {

// The player in `slot` as he stands in the frame, into `e`; false when he is not to be shown.
bool player_stands(const DemoState& s, int slot, DemoEntity& e);

// Whether a watcher can be handed to the player in `slot`: named and playing. One out of the
// followed player's sight counts too, where his game hides nobody by his model.
bool can_follow(const DemoState& s, int slot);

// The player the picture is seen through (the one who plays, in a game joined), by his name as the
// wire has it, colours and all; "" when it is nobody's: a spectator looking about on his own, or a
// recording that names no one. A hub's page marks his row in the scores by it (web/browser.hpp's
// `page_following`).
std::string followed_name(const DemoState& s);

}  // namespace shooters_edge::client
