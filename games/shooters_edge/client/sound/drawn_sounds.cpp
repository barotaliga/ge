// Sounds only the drawing knows (drawn_sounds.hpp).
//
// ge:summary The box drawn effects tell their sounds into, and the voices their hums play on
// ge:keywords drawn-sounds effect-sound hum drawn-hum voices louder
// ge:skill audio shooter
// ge:test tests/shooters_edge_drawn_sounds_test.cpp
#include "shooters_edge/client/sound/drawn_sounds.hpp"

#include <algorithm>
#include <utility>

namespace shooters_edge::client {

namespace au = ge::audio;

namespace {

constexpr float kUnitsPerAttenuation = 1000;  // a sound of attenuation 1 dies out at this range
constexpr float kFaint = 0.004f;              // no voice is begun for less
constexpr float kLouder = 1.25f;              // a waiting hum takes a voice this much quieter
constexpr double kFastest = 4000;             // units a second; past it a hum was put, not flown

}  // namespace

void DrawnSounds::once(const DemoSound& sound) {
  if (once_.size() >= kDrawnOnceKept) once_.erase(once_.begin());
  once_.push_back(sound);
}

void DrawnSounds::hum(const DrawnHum& hum) {
  for (DrawnHum& h : hums_)
    if (h.id == hum.id) {
      h = hum;
      return;
    }
  if (hums_.size() >= kDrawnHumsKept) hums_.erase(hums_.begin());
  hums_.push_back(hum);
}

std::vector<DemoSound> DrawnSounds::take_once() { return std::exchange(once_, {}); }
std::vector<DrawnHum> DrawnSounds::take_hums() { return std::exchange(hums_, {}); }

DrawnSounds& drawn_sounds() {
  thread_local DrawnSounds box;
  return box;
}

DrawnHums::DrawnHums(au::Synth& synth, int bus, int voices) : voices_(synth, voices, bus) {}

void DrawnHums::set_doppler(float strength, float sound_speed) {
  doppler_ = strength > 0 && sound_speed > 0;
  voices_.set_doppler(strength, sound_speed);
}

bool DrawnHums::sounding(const Held& h) const {
  const auto& slots = voices_.slots();
  return std::any_of(slots.begin(), slots.end(), [&](const au::Channels::Slot& s) {
    return s.voice.valid() && s.entity == h.voice;
  });
}

void DrawnHums::begin(const Held& h) {
  float quietest = -1;
  bool full = true;
  for (const au::Channels::Slot& s : voices_.slots()) {
    if (!s.voice.valid()) full = false;
    if (quietest < 0 || s.heard.gain < quietest) quietest = s.heard.gain;
  }
  if (full && h.gain < quietest * kLouder) return;
  au::Emit e;
  e.entity = h.voice;
  e.at = h.at;
  e.vel = h.vel;
  e.volume = h.volume;
  e.attenuation = h.attenuation;
  e.loop = au::Loop::whole;
  if (voices_.play(*h.pcm, e).valid()) started_++;
}

void DrawnHums::step(std::span<const DrawnHum> told, const au::Listener& listener, float volume,
                     float dt, const Open& open) {
  for (Held& h : hums_) {
    h.quiet_s += dt;
    h.vel = {0, 0, 0};
  }
  for (const DrawnHum& t : told) {
    if (t.name == nullptr) continue;
    auto it = std::find_if(hums_.begin(), hums_.end(), [&](const Held& h) { return h.id == t.id; });
    const bool fresh = it == hums_.end();
    if (fresh) {
      it = hums_.emplace(hums_.end());
      it->id = t.id;
      it->voice = next_voice_--;
    }
    Held& h = *it;
    if (h.name != t.name) {  // it hums another tune now
      voices_.stop(h.voice);
      h.name = t.name;
      h.pcm = open(t.name);
    }
    const bool own = t.entity >= 0 && t.entity == listener.entity;
    const ge::core::Vec3 at = own ? listener.at : ge::core::Vec3{t.at.x, t.at.y, t.at.z};
    if (doppler_ && !fresh && !own && dt > 0) {
      const ge::core::Vec3 v{(at.x - h.at.x) / dt, (at.y - h.at.y) / dt, (at.z - h.at.z) / dt};
      if (v.x * v.x + v.y * v.y + v.z * v.z < kFastest * kFastest) h.vel = v;
    }
    h.at = at;
    h.volume = t.volume * volume;
    h.attenuation = t.attenuation / kUnitsPerAttenuation;
    h.quiet_s = 0;
  }
  std::erase_if(hums_, [&](const Held& h) {
    if (h.quiet_s <= kHumHeldS) return false;
    voices_.stop(h.voice, 0, kHumFadeS);
    return true;
  });
  for (Held& h : hums_) {
    h.gain = au::hear(listener, h.at, h.volume, h.attenuation).gain;
    voices_.move(h.voice, h.at, h.vel);
    voices_.level(h.voice, 0, h.volume, h.attenuation);
  }
  voices_.update(listener);
  waiting_.clear();
  for (const Held& h : hums_)
    if (h.pcm != nullptr && h.gain >= kFaint && !sounding(h)) waiting_.push_back(&h);
  std::stable_sort(waiting_.begin(), waiting_.end(),
                   [](const Held* a, const Held* b) { return a->gain > b->gain; });
  for (const Held* h : waiting_) begin(*h);
}

void DrawnHums::silence() {
  for (const Held& h : hums_) voices_.stop(h.voice);
  hums_.clear();
}

}  // namespace shooters_edge::client
