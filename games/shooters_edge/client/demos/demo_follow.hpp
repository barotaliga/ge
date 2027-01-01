// WHO A WATCHER'S PICTURE IS ON, CHOSEN BY HAND OR LEFT TO THE ACTION: the words a page's button
// and its scores (web/viewer.cpp) and the window's keys say it in, for every game's recordings and
// broadcasts.
//
//   const bool many = many_eyes(t.demo) || live_eye;     // a broadcast read one eye at a time
//   auto_track_of(p, t, many);                           // what the button shows
//   auto_track(p, t, true);                              // pressed: the camera on the action
//   follow_slot(p, t, slot);                             // a key's next player
//   follow_name(p, t, name);                             // a name pressed in the scores
//
// A player followed by hand turns auto tracking off, `cam_hightrack` with it; turned off on its
// own, the picture stays on whoever it is on. The console's `autotrack` and `demo_track` are the
// same choice (demo_playback.hpp).
//
// ge:summary A watcher's choice of player: auto tracking on or off, a player by slot or name
// ge:keywords demo-follow auto-track autotrack auto_track follow_name follow_slot many_eyes
// ge:keywords follow-player scores-click web page watch
// ge:skill shooter net
// ge:test tests/shooters_edge_demo_replays_test.cpp
#pragma once

#include <cstdint>
#include <string_view>

#include "shooters_edge/client/demos/demo_playback.hpp"

namespace shooters_edge::client {

// `none`: this recording is one player's own, and there is nobody else to go to.
enum class AutoTrack : uint8_t { none, off, on };

// Whether `d` holds every player's view: a multiview recording, or one read an eye at a time.
bool many_eyes(const Demo& d);

// `many`: the picture can go to another player (`many_eyes`, or a broadcast with a live eye).
AutoTrack auto_track_of(const DemoPlayback& p, const Timedemo& t, bool many);
void auto_track(DemoPlayback& p, Timedemo& t, bool on);

// The picture on the player in `slot` from here. False when he cannot be followed (he left, or he
// only watches): then nothing changes.
bool follow_slot(DemoPlayback& p, Timedemo& t, int slot);
// The same by his name as the wire has it, colours and all (`followed_name`); failing that, by its
// plain letters. Of several with one name, the one after him who is followed now.
bool follow_name(DemoPlayback& p, Timedemo& t, std::string_view name);

}  // namespace shooters_edge::client
