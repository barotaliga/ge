// THE FEATURES THAT KEEP ORDER on a server whose players sit in the core's session (feature.hpp):
// the idle warned and removed (idle.hpp), talk held to a debt (talk_debt.hpp), lives that leaving
// does not give back (lives.hpp), and caps on who plays (play_caps.hpp). Each is one setting, off
// by default, read again when it changes. The session knows seats, not bodies or sides, so the
// game tells and asks the rest:
//
//   order_moved       a player's command: what his idle watch counts as activity
//   order_join_side   may he play on that side (he is told when not); he then plays on it
//   order_watch       he only watches
//   order_round       a new round: every life back
//   order_spawn       one life for a body; false: he has none left and watches
//
// A server on its own protocol holds its clients by the same rules from its endpoint and uses none
// of this. `order_features` gives all four; `order_talk_feature` alone needs nothing from the game,
// so the dedicated process has it for every game on the core's session.
//
// ge:summary The features that keep order: idle, talk debt, lives and playing caps on the session
// ge:keywords server feature order order-features idle talk-debt lives play-caps order_features
// ge:keywords order_moved order_join_side order_watch order_round order_spawn order_talk_feature
// ge:skill net
// ge:test tests/server_order_test.cpp
#pragma once

#include <string>
#include <string_view>
#include <vector>

#include "server/feature.hpp"
#include "server/idle.hpp"
#include "server/lives.hpp"
#include "server/play_caps.hpp"
#include "server/server.hpp"
#include "server/talk_debt.hpp"

namespace ge::server {

constexpr int kWatching = -1;  // the side of a player who only watches

struct OrderSeat {
  IdleWatch idle;
  TalkDebt talk;
  int side = kWatching;
  int lives = -1;  // his handle in the book
};

struct OrderFeatures {
  // The settings as text (`sv_idlekick_time`, `sv_talkdebt`, `sv_lives`, `sv_playcaps`), and as
  // last read.
  std::string idle_text, talk_text, lives_text, caps_text;
  std::string idle_read, talk_read, lives_read, caps_read;
  IdleRule idle;
  TalkRule talk;
  LivesRule lives;
  CapRule caps;
  // Set by the game before the server opens: its sides, and their names as a player reads them.
  std::vector<std::string> sides{"The match"};
  // State.
  OrderSeat seats[kMaxClients];
  LivesBook book;
  int warned = 0, removed = 0, refused_lines = 0, refused_sides = 0;
};

// Each over `o`, which must outlive the list.
std::vector<Feature> order_features(OrderFeatures& o);
Feature order_talk_feature(OrderFeatures& o);

void order_moved(OrderFeatures& o, const Features& f, int player, uint32_t buttons, int forward,
                 int side, int up);
bool order_join_side(OrderFeatures& o, Features& f, int player, int side);
void order_watch(OrderFeatures& o, int player);
void order_round(OrderFeatures& o);
bool order_spawn(OrderFeatures& o, Features& f, int player);

}  // namespace ge::server
