// The faders any game can use: see faders.hpp.
//
// ge:summary The faders folded into the effects, music and ambience buses' gains
// ge:keywords faders mix_of apply_faders bus effects music ambience volume
// ge:skill audio
// ge:test tests/audio_faders_test.cpp
#include "audio/faders.hpp"

namespace ge::audio {

namespace {

float unit(double v) { return v > 0 ? (v < 1 ? static_cast<float>(v) : 1.0f) : 0.0f; }

}  // namespace

BusGains mix_of(const Faders& f) {
  if (!f.heard) return {0, 0, 0};
  const float master = unit(f.master);
  return {master * unit(f.effects), unit(f.music), master * unit(f.ambience)};
}

void apply_faders(Synth& synth, const Faders& f, float glide_s) {
  const BusGains g = mix_of(f);
  synth.bus_gain(kBusEffects, g.effects, glide_s);
  synth.bus_gain(kBusMusic, g.music, glide_s);
  synth.bus_gain(kBusAmbience, g.ambience, glide_s);
}

}  // namespace ge::audio
