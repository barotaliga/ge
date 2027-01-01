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
// WHICH WAY HE FACES is asked here too (`player_look`, `player_turn`): each game sends another
// thing, and of the one whose view it is mostly nothing at all.
//
// ge:summary Where each player of a recording's frame stands and looks, for any game, model or none
// ge:keywords player_look player_turn face_player player_sent facing view-pitch body-lean
// ge:keywords recorder-direction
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

// Where the player in `slot`, `e` in the frame, looks: degrees, the pitch down positive. He whose
// view the frame is looks along that view, which no game sends as his body's turn; of anyone else
// the games send his view (QuakeWorld) or his body, which leans by a third of it (Quake, Quake II).
sh::Vec3f player_look(const DemoState& s, int slot, const DemoEntity& e);

// The angles his figure is drawn with, in the game's own sense of a model's pitch: turned where he
// looks and leaning by a third of it, as the games have it; fallen, as his body lies.
sh::Vec3f player_turn(const DemoState& s, int slot, const DemoEntity& e);

// The angles a frame holds for a player who looks `look`: what `player_look` reads back.
sh::Vec3f player_sent(const DemoState& s, const sh::Vec3f& look);

// The body of the player in `slot` in the frame, null when it has none for him.
DemoEntity* player_body(DemoState& s, int slot);

// The player in `slot` turned to look `look` in the frame: his figure, and the view when it is his.
// False when he is not turned: one who has fallen lies as he did.
bool face_player(DemoState& s, int slot, const sh::Vec3f& look);

// Whether a watcher can be handed to the player in `slot`: named and playing. One out of the
// followed player's sight counts too, where his game hides nobody by his model.
bool can_follow(const DemoState& s, int slot);

// The player the picture is seen through (the one who plays, in a game joined), by his name as the
// wire has it, colours and all; "" when it is nobody's: a spectator looking about on his own, or a
// recording that names no one. A hub's page marks his row in the scores by it (web/browser.hpp's
// `page_following`).
std::string followed_name(const DemoState& s);

}  // namespace shooters_edge::client
