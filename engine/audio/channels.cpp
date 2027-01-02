// Sounds in a world: the hearing law and the channel table over the synth's sampled voices.
//
// ge:summary Sounds in a world: the distance gain, the pan, the channel table's replace and steal
// ge:keywords sound-rules give-way importance
// ge:keywords spatial hear listener attenuation pan channels steal replace update
// ge:skill audio
// ge:test tests/audio_channels_test.cpp
#include "audio/channels.hpp"

#include "core/math.hpp"

namespace ge::audio {

namespace {

// Nearer than this a source is on the listener: centred.
constexpr double kOnListener = 1e-3;
// A heard gain under this is silence (-100 dB).
constexpr float kInaudible = 1e-5f;

}  // namespace

Heard hear(const Listener& listener, core::Vec3 at, float volume, float attenuation, float width,
           const SoundRules& rules) {
  if (rules.law) {
    Heard h = rules.law(rules.law_self, listener, at, volume, attenuation);
    h.pan = static_cast<float>(core::clamp(static_cast<double>(h.pan * width), -1, 1));
    return h;
  }
  const double dx = at.x - listener.at.x, dy = at.y - listener.at.y, dz = at.z - listener.at.z;
  const double d = core::hypot3(dx, dy, dz);
  Heard h;
  const double near = static_cast<double>(rules.near), far = static_cast<double>(rules.far);
  const double fall = far <= 0    ? 1 - d * static_cast<double>(attenuation)
                      : d <= near ? 1
                      : d >= far  ? 0
                                  : (far - d) / (far - near);
  const float share = fall > 0 ? static_cast<float>(fall) : 0;
  h.gain = volume * (share > rules.least ? share : rules.least);
  if (d > kOnListener) {
    const double side = (dx * listener.right.x + dy * listener.right.y + dz * listener.right.z) / d;
    h.pan = static_cast<float>(core::clamp(side * width * rules.side, -1, 1));
  }
  return h;
}

Heard heard_by_ears(float left, float right) {
  if (left == right) return {left, 0};
  return left > right ? Heard{left, right / left - 1} : Heard{right, 1 - left / right};
}

float wander_pitch(PitchRange range, float chance) {
  return range.low + (range.high - range.low) * chance;
}

float doppler_ratio(const Listener& l, core::Vec3 at, core::Vec3 vel, float strength,
                    float sound_speed) {
  if (!(strength > 0) || !(sound_speed > 0)) return 1;
  const double dx = at.x - l.at.x, dy = at.y - l.at.y, dz = at.z - l.at.z;
  const double d = core::hypot3(dx, dy, dz);
  if (d <= kOnListener) return 1;
  const double ux = dx / d, uy = dy / d, uz = dz / d;
  const double k = static_cast<double>(strength), c = static_cast<double>(sound_speed);
  const double toward = (l.vel.x * ux + l.vel.y * uy + l.vel.z * uz) * k;  // listener to it
  const double away = (vel.x * ux + vel.y * uy + vel.z * uz) * k;          // it from listener
  const double below = c + away;
  if (below <= 0) return 2;
  return static_cast<float>(core::clamp((c + toward) / below, 0.5, 2.0));
}

void add_spatial_cvars(console::Cvars& cvars, SpatialSettings& s) {
  namespace cn = console;
  cvars.bind({.name = "s_separation",
              .fallback = "1",
              .flags = cn::kArchive,
              .help = "How far apart the two ears hear a sound to one side.",
              .kind = cn::CvarKind::number,
              .min = 0,
              .max = 1,
              .values = "0: both ears alike, mono; 1: a sound to the right only in the right ear "
                        "(the default)"},
             &s.separation);
  cvars.bind({.name = "s_doppler",
              .fallback = "0",
              .flags = cn::kArchive,
              .help = "How much a sound's pitch rises as it comes closer and falls as it goes.",
              .kind = cn::CvarKind::number,
              .min = 0,
              .max = 2,
              .values = "0: never (the default); 1: as in the air; 2: twice that"},
             &s.doppler);
}

Channels::Channels(Synth& synth, int limit, int bus, float width)
    : synth_(synth), bus_(bus), width_(width) {
  slots_.resize(static_cast<size_t>(limit < 1 ? 1 : limit > kMaxSamples ? kMaxSamples : limit));
}

Heard Channels::heard_of(int entity, core::Vec3 at, float volume, float attenuation,
                         bool middle) const {
  const bool own = entity >= 0 && entity == listener_.entity;
  if (own && !rules_.law) return Heard{volume, 0};
  Heard h = hear(listener_, own ? listener_.at : at, volume, attenuation, width_, rules_);
  if (middle) h.pan = 0;
  return h;
}

// The slot a new sound takes when none is free, or nullptr: it is refused.
Channels::Slot* Channels::gives_way(int importance, float gain) {
  if (rules_.give_way == GiveWay::importance) {
    for (Slot& s : slots_) {
      if (s.importance <= importance) return &s;
    }
    return nullptr;
  }
  Slot* quiet = &slots_[0];
  for (Slot& s : slots_) {
    if (s.heard.gain < quiet->heard.gain ||
        (s.heard.gain == quiet->heard.gain && s.order < quiet->order)) {
      quiet = &s;
    }
  }
  return quiet->heard.gain > gain ? nullptr : quiet;
}

SampleId Channels::play(const Pcm& pcm, const Emit& e) {
  const bool loops = e.loop == Loop::whole || (e.loop == Loop::file && pcm.loops());
  const Heard h = heard_of(e.entity, e.at, e.volume, e.attenuation, e.middle);
  // A sound that ends before anyone could walk into earshot is not worth a slot.
  if ((!loops || rules_.far_ends) && h.gain < kInaudible) {
    skipped_++;
    return SampleId{};
  }
  Slot* pick = nullptr;
  if (e.channel != 0 && e.entity >= 0) {
    for (Slot& s : slots_) {
      if (s.voice.valid() && s.entity == e.entity && s.channel == e.channel) pick = &s;
    }
  }
  if (!pick) {
    for (Slot& s : slots_) {
      if (!s.voice.valid()) {
        pick = &s;
        break;
      }
    }
  }
  if (!pick) {
    pick = gives_way(e.importance, h.gain);
    if (!pick) {
      skipped_++;
      return SampleId{};
    }
    stolen_++;
  }
  if (pick->voice.valid()) synth_.sample_stop(pick->voice);
  SamplePlay play;
  play.gain = h.gain;
  play.pan = h.pan;
  play.pitch = e.pitch;
  play.echo = e.echo;
  play.loop = e.loop;
  Slot s;
  s.voice = synth_.sample(pcm, play, bus_);
  s.entity = e.entity;
  s.channel = e.channel;
  s.at = e.at;
  s.vel = e.vel;
  s.volume = e.volume;
  s.attenuation = e.attenuation;
  s.loops = loops;
  s.importance = e.importance;
  s.middle = e.middle;
  s.order = ++order_;
  s.heard = h;
  *pick = s;
  if (e.entity < 0 || e.entity != listener_.entity) {
    const float shift = doppler_ratio(listener_, e.at, e.vel, doppler_, sound_speed_);
    if (shift != 1) {
      synth_.sample_pitch(pick->voice, shift);
      pick->shift = shift;
    }
  }
  return s.voice;
}

void Channels::move(int entity, core::Vec3 at, core::Vec3 vel) {
  for (Slot& s : slots_) {
    if (s.voice.valid() && s.entity == entity) {
      s.at = at;
      s.vel = vel;
    }
  }
}

void Channels::level(int entity, int channel, float volume, float attenuation) {
  for (Slot& s : slots_) {
    if (!s.voice.valid() || s.entity != entity || s.channel != channel) continue;
    s.volume = volume;
    s.attenuation = attenuation;
  }
}

void Channels::stop(int entity, int channel, float fade_s) {
  for (Slot& s : slots_) {
    if (!s.voice.valid() || s.entity != entity || (channel != 0 && s.channel != channel)) continue;
    synth_.sample_stop(s.voice, fade_s);
    s = Slot{};
  }
}

void Channels::update(const Listener& listener, float glide_s) {
  listener_ = listener;
  for (Slot& s : slots_) {
    if (!s.voice.valid()) continue;
    if (!synth_.sample_live(s.voice)) {
      s = Slot{};
      continue;
    }
    s.heard = heard_of(s.entity, s.at, s.volume, s.attenuation, s.middle);
    if (rules_.far_ends && s.heard.gain < kInaudible) {
      synth_.sample_stop(s.voice);
      s = Slot{};
      continue;
    }
    synth_.sample_set(s.voice, s.heard.gain, s.heard.pan, glide_s);
    // The listener's own sounds never shift; a change under a thousandth is not sent.
    const float shift = s.entity >= 0 && s.entity == listener_.entity
                            ? 1.0f
                            : doppler_ratio(listener_, s.at, s.vel, doppler_, sound_speed_);
    if (shift > s.shift * 1.001f || shift < s.shift * 0.999f) {
      synth_.sample_pitch(s.voice, shift);
      s.shift = shift;
    }
  }
}

int Channels::playing() const {
  int n = 0;
  for (const Slot& s : slots_) n += s.voice.valid();
  return n;
}

}  // namespace ge::audio
