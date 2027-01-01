// WHEN THE PLAYER'S MICROPHONE IS SENT, as `voice_mode` says: while a talk key is held, when he
// speaks (louder than `voice_threshold`, and for `voice_hangover` after), or always. A held key
// sends in every mode. Whom it reaches is the held key's route; once a microphone that opens by
// itself is let go of a route, it speaks to everyone again (`TalkGate::routed`).
//
// Plain numbers, no device: the window feeds it what the microphone heard each frame.
//
// ge:summary Whether the microphone is sent now: the talk key, the voice's own level, or always
// ge:keywords talk-gate voice_mode voice_threshold voice_hangover push-to-talk voice-activation
// ge:keywords open-microphone when-speaking hangover voice-route
// ge:skill net audio
// ge:test tests/shooters_edge_talk_gate_test.cpp
#pragma once

#include <span>

#include "net/voice.hpp"

namespace shooters_edge::client {

struct TalkGate {
  float level_db = -120;  // the loudest 20 ms of the last samples
  float hang_s = 0;       // how long it stays open though nothing is said
  bool routed = false;    // the last thing sent had a talk key's route
};

// Whether the microphone is wanted without a key: then it is open wherever voice is carried.
inline bool talks_by_itself(const ge::net::VoiceConfig& c) {
  return c.mode != ge::net::VoiceMode::push_to_talk;
}

// `heard` (48 kHz mono), what the microphone gave since the last call, under the settings `c`:
// whether it is sent.
bool talk_gate(TalkGate& g, const ge::net::VoiceConfig& c, std::span<const float> heard, bool key);

// Whether the server must be told "everyone" now: the microphone speaks by itself, with no key, and
// was last sent along a key's route.
bool route_back(TalkGate& g, bool key_routes, bool sent);

}  // namespace shooters_edge::client
