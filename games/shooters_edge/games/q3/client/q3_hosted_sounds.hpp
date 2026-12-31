// THE SOUNDS A MOD'S OWN CLIENT GAME STARTS: while a mod's client game draws the screen
// (q3_game_screen.hpp's hosted HUD), the sounds it starts are heard in place of ours, so its own
// event sounds and announcer are what the player hears and none is heard twice. The screen hands
// each frame's sounds over by the stream they belong to; the stream's reader (q3_demo_play.cpp)
// takes them with its next frame and, while the stream is hosted, starts none of its own for
// events and the announcer. A stream is hosted for a second after the screen last drew it, so a
// mod that stops (or a screen that goes) gives the sounds back to ours. Locked: a server's hot
// spot worker reads recordings beside the window.
//
// ge:summary The sounds a hosted Quake III Arena client game starts, heard in place of ours
// ge:keywords q3 hosted-sounds mod-sounds cgame-sounds start-sound start-local-sound announcer
// ge:keywords q3_hosted_sounds_give q3_hosted_sounds_take q3_hosted_sounds_on mod-hud
// ge:skill audio shooter
// ge:test tests/shooters_edge_q3_hosted_sounds_test.cpp
#pragma once

#include <chrono>
#include <cstdint>
#include <span>
#include <string>
#include <vector>

#include "shooter/vec.hpp"

namespace ge::gen3 {
template <class Records>
struct ServerStream;
}  // namespace ge::gen3
namespace shooters_edge::net {
struct Q3Records;
using Q3ServerStream = ge::gen3::ServerStream<Q3Records>;
}  // namespace shooters_edge::net

namespace shooters_edge::client {

// One sound the module started: a file under `sound/`, on an entity or at a place, or the
// listener's own (heard everywhere).
struct Q3HostedSound {
  std::string name;  // e.g. "weapons/rocket/rocklf1a.wav"
  int32_t entity = 0, channel = 0;
  bool local = false, placed = false;  // placed: at `origin`, else at the entity
  ge::shooter::Vec3f origin;
};

using Q3HostedClock = std::chrono::steady_clock;

// The screen drew `stream` with a mod's client game at `now`: the stream is hosted, and
// `sounds` wait for its reader.
void q3_hosted_sounds_give(const net::Q3ServerStream* stream, std::span<const Q3HostedSound> sounds,
                           Q3HostedClock::time_point now = Q3HostedClock::now());
// The screen drew `stream` with our own HUD: it is no longer hosted, and what waited is dropped.
void q3_hosted_sounds_end(const net::Q3ServerStream* stream);
// Whether `stream` is hosted at `now` (drawn by a mod's client game within the last second).
bool q3_hosted_sounds_on(const net::Q3ServerStream* stream,
                         Q3HostedClock::time_point now = Q3HostedClock::now());
// The sounds waiting for `stream`, handed over once.
std::vector<Q3HostedSound> q3_hosted_sounds_take(const net::Q3ServerStream* stream);

}  // namespace shooters_edge::client
