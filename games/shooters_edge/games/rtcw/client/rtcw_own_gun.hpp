// OUR OWN WEAPON IN THE PLAYER'S HAND (`cr_items se`, rtcw_own_things.hpp): the window's shared
// hand holds and moves it (client/held/held.hpp), told here what this game's rules do with it.
//
//   rtcw_tell_own_hand(state);           // each frame, once the hand of its view is worked out
//   rtcw_tell_own_shot(state, shot_ms);  // and when the player last fired
//   .demo_weapon = &rtcw_demo_weapon,    // the client module's row: which of ours is held
//   .demo_reload = &rtcw_demo_reload,    // and how far it is through loading
//
// - **Asked for by the server.** Its info says `cr_items_look se`; without it nothing is told and
//   the game's own hand is drawn as ever. A scope hides ours with the game's (RtcwHeldTold::shown).
// - **A shot** is the last one the player's events told, on the game's clock.
// - **A reload** lasts as long as the rules say: the hand's own time runs down from the weapon's
//   `reload_ms` to nothing, so how far it has come is read off that, evenly between snapshots.
//
// ge:summary What the window's hand is told when it holds one of our weapons: which, shots, reload
// ge:keywords rtcw rtcw_own_gun rtcw_tell_own_hand rtcw_demo_weapon rtcw_reload_share cr_items_look
// ge:keywords reload-clip demo_weapon own-weapons shot-time
// ge:skill classic shooter
// ge:test tests/rtcw_own_things_test.cpp
#pragma once

#include <cstdint>

#include "shooters_edge/games/rtcw/client/rtcw_demo_play.hpp"

namespace shooters_edge::client {

// Whether the server of `s` has the game's things look as ours.
bool rtcw_own_told(const DemoState& s);
// The hand of the view `s` now has is seen or not; and its last shot was at `shot_ms`, 0 none.
void rtcw_tell_own_hand(DemoState& s);
void rtcw_tell_own_shot(DemoState& s, int32_t shot_ms);

// When the weapon `ps` holds will be loaded, by the player's own clock, and how long loading it
// takes; 0 for both while it is not being loaded.
void rtcw_reload_told(ge::classic::RtcwRelease release, const ge::classic::RtcwPlayerState& ps,
                      RtcwHeldTold& out);
// How far through loading the weapon held is at the view's time, 0..1; below 0: not loading.
double rtcw_reload_share(const RtcwDemoView& v);
double rtcw_demo_reload(const DemoState& s);

// The place of what is held in the set of ours (rtcw_own_held); 0 with none of them, when
// `rtcw_tell_own_hand` told that no hand is seen.
int rtcw_demo_weapon(const DemoState& s);

}  // namespace shooters_edge::client
