// A player's voice as the protocol sends it (voice_out.hpp).
//
// ge:summary The voice message cut: frames gathered, encoded while talking, the sequence kept
// ge:keywords voice voice-out microphone opus frame
// ge:skill net audio shooter
#include "shooters_edge/net/voice_out.hpp"

#include <string>

namespace shooters_edge::net {

namespace {

bool same(const ge::net::VoiceCodecConfig& a, const ge::net::VoiceCodecConfig& b) {
  return a.bitrate == b.bitrate && a.fec == b.fec && a.loss_percent == b.loss_percent &&
         a.complexity == b.complexity;
}

}  // namespace

ge::net::VoiceCodecConfig& voice_codec() {
  static ge::net::VoiceCodecConfig codec;
  return codec;
}

bool voice_out_open(VoiceOut& v) {
  v.codec = voice_codec();
  v.encoder = std::make_unique<ge::net::VoiceEncoder>();
  std::string error;
  if (!v.encoder->open(v.codec, error)) v.encoder.reset();
  return v.encoder != nullptr;
}

int voice_out_cut(VoiceOut& v, std::span<const float> samples, bool talking,
                  std::vector<uint8_t>& data, int& first_seq) {
  data.clear();
  first_seq = v.seq;
  if (v.encoder && !same(v.codec, voice_codec())) voice_out_open(v);
  v.mic.insert(v.mic.end(), samples.begin(), samples.end());
  int frames = 0;
  size_t at = 0;
  for (; v.mic.size() - at >= static_cast<size_t>(ge::net::kVoiceFrame);
       at += ge::net::kVoiceFrame) {
    if (!talking || !v.encoder) continue;
    uint8_t frame[ge::net::kVoiceMaxBytes];
    const int n = v.encoder->encode(v.mic.data() + at, frame, sizeof frame);
    if (n <= 0) continue;
    data.push_back(static_cast<uint8_t>(n & 0xFF));
    data.push_back(static_cast<uint8_t>(n >> 8));
    data.insert(data.end(), frame, frame + n);
    frames++;
  }
  v.mic.erase(v.mic.begin(), v.mic.begin() + static_cast<std::ptrdiff_t>(at));
  v.seq = (v.seq + frames) & 0xFF;
  v.sent += frames;
  return frames;
}

void voice_out_said(std::vector<float>& mic, const std::vector<float>& speech, size_t& at,
                    bool live, bool talking, int samples, std::vector<float>& said) {
  said.clear();
  if (live) {
    said.swap(mic);
    return;
  }
  said.resize(static_cast<size_t>(samples), 0.0f);
  for (float& x : said) {
    if (!talking || speech.empty()) break;
    x = speech[at];
    at = (at + 1) % speech.size();
  }
}

}  // namespace shooters_edge::net
