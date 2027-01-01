// When the player's microphone is sent (client/chat/talk_gate.hpp).
//
// ge:summary voice_mode's three ways to talk: a held key, a voice loud enough and its hold, always
// ge:keywords test talk-gate voice_mode voice_threshold voice_hangover voice-route
// ge:skill net audio
#include "shooters_edge/client/chat/talk_gate.hpp"

#include <cstddef>
#include <memory>
#include <string>
#include <vector>

#include "audio/synth.hpp"
#include "check.hpp"
#include "shooters_edge/client/demos/demo_voice.hpp"
#include "shooters_edge/net/voice_out.hpp"

namespace cl = shooters_edge::client;
using ge::net::VoiceMode;

TEST(the_microphone_is_sent_by_key_by_voice_or_always) {
  const std::vector<float> loud(480, 0.1f), low(480, 0.001f);  // -20 and -60 dB, 10 ms each
  ge::net::VoiceConfig c;
  cl::TalkGate g;
  CHECK(!cl::talks_by_itself(c) && !cl::talk_gate(g, c, loud, false));
  CHECK(cl::talk_gate(g, c, low, true));

  c.mode = VoiceMode::activity;
  CHECK(!cl::talk_gate(g, c, low, false) && cl::talk_gate(g, c, low, true));
  CHECK(cl::talk_gate(g, c, loud, false));
  int held = 0;  // the end of a word is not cut: voice_hangover, 0.3 s
  while (held < 100 && cl::talk_gate(g, c, low, false)) held++;
  CHECK_MSG(held >= 28 && held <= 31, std::to_string(held) + " frames of 10 ms after the voice");
  CHECK(!cl::talk_gate(g, c, {}, false));
  c.open_db = -10;
  CHECK(!cl::talk_gate(g, c, loud, false));

  c.mode = VoiceMode::open;
  CHECK(cl::talk_gate(g, c, low, false));
}

TEST(after_a_team_key_an_open_microphone_speaks_to_everyone_again) {
  cl::TalkGate g;
  CHECK(!cl::route_back(g, false, true));  // no key yet: the server's own start
  CHECK(!cl::route_back(g, true, true));
  CHECK(!cl::route_back(g, false, false));  // let go, and silent
  CHECK(cl::route_back(g, false, true));
  CHECK(!cl::route_back(g, false, true));  // told once
}

TEST(a_voice_held_up_is_cut_to_voice_jitter_and_a_recordings_is_not) {
  if (!ge::net::voice_codec_available()) return;
  shooters_edge::net::voice_codec().bitrate = 16000;  // voice_bitrate: taken by the voice sent
  shooters_edge::net::VoiceOut out;
  CHECK(shooters_edge::net::voice_out_open(out));
  shooters_edge::net::voice_codec() = {};
  const std::vector<float> speech(std::size_t{10} * ge::net::kVoiceFrame, 0.1f);
  cl::DemoVoice v{};
  v.sender = 3;
  v.gen = cl::kVoiceOpus << 4;
  CHECK(shooters_edge::net::voice_out_cut(out, speech, true, v.data, v.seq) == 10);
  CHECK(out.codec.bitrate == ge::net::VoiceCodecConfig{}.bitrate);
  for (const float most_s : {0.0f, 0.1f}) {  // ten frames at once, 0.2 s
    const auto synth = std::make_unique<ge::audio::Synth>();
    cl::DemoVoices voices(*synth);
    voices.hear_at(0.5f, most_s);
    voices.play(v);
    CHECK_MSG(voices.stats().late == (most_s > 0 ? 5 : 0), std::to_string(voices.stats().late));
  }
}
