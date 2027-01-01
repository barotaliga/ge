// When the player's microphone is sent (talk_gate.hpp).
//
// ge:summary The talk gate: the samples' loudest stretch against the threshold, then the hold
// ge:keywords talk-gate voice-activation rms hangover voice_threshold
// ge:skill net audio
// ge:test tests/shooters_edge_talk_gate_test.cpp
#include "shooters_edge/client/chat/talk_gate.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>

namespace shooters_edge::client {

namespace {

float loudest_db(std::span<const float> heard) {
  double most = 0;
  for (size_t at = 0; at < heard.size(); at += ge::net::kVoiceFrame) {
    const auto part = heard.subspan(at, std::min<size_t>(ge::net::kVoiceFrame, heard.size() - at));
    double sum = 0;
    for (const float x : part) sum += static_cast<double>(x) * x;
    most = std::max(most, sum / static_cast<double>(part.size()));
  }
  return most > 1e-12 ? static_cast<float>(10 * std::log10(most)) : -120.0f;
}

}  // namespace

bool talk_gate(TalkGate& g, const ge::net::VoiceConfig& c, std::span<const float> heard, bool key) {
  if (!heard.empty()) g.level_db = loudest_db(heard);
  if (c.mode == ge::net::VoiceMode::activity && !heard.empty()) {
    const float to_stay = std::min(c.close_db, c.open_db);
    if (g.level_db >= c.open_db || (g.hang_s > 0 && g.level_db >= to_stay))
      g.hang_s = std::max(c.hangover_s, 0.02f);
    else
      g.hang_s = std::max(0.0f, g.hang_s - static_cast<float>(heard.size()) / ge::net::kVoiceRate);
  }
  if (c.mode != ge::net::VoiceMode::activity) g.hang_s = 0;
  return key || c.mode == ge::net::VoiceMode::open || g.hang_s > 0;
}

bool route_back(TalkGate& g, bool key_routes, bool sent) {
  if (key_routes) g.routed = true;
  if (key_routes || !sent || !g.routed) return false;
  g.routed = false;
  return true;
}

}  // namespace shooters_edge::client
