// WHOM THE PICTURE FOLLOWS, asked for on the page (docs/hub.md § Whom the picture follows): a press
// on a name in the scores follows that player; the Auto button over the picture hands the choice
// back to the camera. The page only asks: the viewer does it and says what is so, each frame.
//
//   switch (FollowAsk a = page_follow(); a.kind) {...}    what was asked since the last frame
//   page_following(name);                                 whom the picture follows now
//   page_auto_track(AutoTrack::on, true);                 who chooses, and if names can be picked
//
// FOLLOWING BY HAND TURNS AUTO OFF, whichever way it was asked: a name on the page, a name on a
// scoreboard in the picture, the next-player key. A viewer that cannot do either (a match played,
// a server that sends one player's view) says `none, false` or nothing: no button, and names are
// only names.
//
// ge:summary Whom the picture follows, asked for on the hub's page: auto tracking, or one player
// ge:keywords auto-track auto-tracking follow-player read_follow_ask
// ge:keywords page_follow page_auto_track click-name scoreboard spectate camera-chooses
// ge:skill net
// ge:test tests/web_follow_test.cpp
#pragma once

#include <cstdint>
#include <string>
#include <string_view>

namespace ge::web {

enum class AutoTrack : uint8_t {
  none,  // this viewer's camera never chooses: no button
  off,   // somebody was picked by hand
  on,    // the camera chooses
};

struct FollowAsk {
  enum class Kind : uint8_t {
    nothing,
    automatic,  // the camera chooses from now on
    by_hand,    // it does not: who is followed stays
    player,     // `name` is followed, auto off
  };
  Kind kind = Kind::nothing;
  std::string name;  // as the wire has it: what `page_following` and the scores' record say
};

// The page's word for an ask (`Module.geFollow`): "auto", "hand", or the name's bytes in hex.
// Anything else is nothing.
FollowAsk read_follow_ask(std::string_view text);

}  // namespace ge::web
