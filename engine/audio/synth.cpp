// The synth's producer side: the API a game calls on any one thread (tones, noises, layers,
// sampled voices, streams, buses, the room), each call rung to the render thread as a command, and
// the render thread's drain that applies them a block at a time. The voices, the mix and the
// limiter are synth_render.cpp's; the state both share is synth_internal.hpp's. Everything is
// allocated in the constructor but a stream's ring, allocated once on the producer's thread before
// its slot is first used; `render` only reads and writes what is already there.
//
// ge:summary The synth's API and command ring: calls rung to the render thread and applied there
// ge:keywords synth ring drain command producer layer glide bus sampled-voice stream feed steer
// ge:keywords steal-quietest sample-live
// ge:skill audio
// ge:test tests/audio_synth_test.cpp
#include "audio/synth.hpp"

#include <bit>

#include "audio/synth_internal.hpp"

namespace ge::audio {

// The producer's sent list without the voices the render side has applied.
void Synth::Impl::prune_sent() {
  const uint32_t applied = applied_sample.load(std::memory_order_acquire);
  std::erase_if(sent_samples, [&](const auto& s) { return s.first <= applied; });
}

bool Synth::Impl::push(const Command& c) {
  const uint32_t h = head.load(std::memory_order_relaxed);
  if (h - tail.load(std::memory_order_acquire) >= kRingSize) {
    dropped.fetch_add(1, std::memory_order_relaxed);
    return false;
  }
  ring[h % kRingSize] = c;
  head.store(h + 1, std::memory_order_release);
  return true;
}

void Synth::Impl::drain() {
  uint32_t t = tail.load(std::memory_order_relaxed);
  const uint32_t h = head.load(std::memory_order_acquire);
  while (t != h) {
    apply(ring[t % kRingSize]);
    ++t;
  }
  tail.store(t, std::memory_order_release);
}

void Synth::Impl::apply(const Command& c) {
  switch (c.kind) {
    case Cmd::tone:
      start_tone(c.tone, c.bus);
      break;
    case Cmd::noise:
      start_noise(c.noise, c.bus);
      break;
    case Cmd::layer_new:
      start_layer(layers[c.slot], c.spec, c.bus);
      break;
    case Cmd::layer_set:
      steer(layers[c.slot], c.target, c.glide);
      break;
    case Cmd::layer_stop: {
      LayerVoice& l = layers[c.slot];
      l.stopping = true;
      l.t_level = 0;
      l.c_level = glide_coeff(kStopFadeS);
      l.free_at = frame + frames_of(kStopFreeS * 1000);
      break;
    }
    case Cmd::bus: {
      Bus& b = buses[c.bus];
      b.target = c.gain < 0 ? 0 : c.gain;
      b.coeff = glide_coeff(c.glide);
      if (c.glide <= 0) b.gain = b.target;  // a fader set, not moved: before anything plays
      break;
    }
    case Cmd::room:
      reverb.set(c.room, c.glide);
      break;
    case Cmd::muffle: {
      muffle_target = c.gain < 0.001f ? 0.001f : c.gain > 1 ? 1 : c.gain;
      muffle_coeff = glide_coeff(c.glide);
      if (!muffling && muffle_target < 1) {  // from the dry mix: the filters start at rest
        svf_init(shelf_l, FilterType::highpass, 0);
        svf_init(shelf_r, FilterType::highpass, 0);
        muffle_gain = 1;
        muffling = true;
      }
      svf_tune(shelf_l, c.pan);
      svf_tune(shelf_r, c.pan);
      if (c.glide <= 0) muffle_gain = muffle_target;
      break;
    }
    case Cmd::swap:
      swapped = c.gain != 0;
      break;
    case Cmd::binaural:
      two_ears = c.gain != 0;
      break;
    case Cmd::sample_new:
      start_sample(c);
      break;
    case Cmd::sample_set:
      if (SampleVoice* s = sample_of(c.id)) {
        if (s->stopping) break;
        s->t_gain = c.gain < 0 ? 0 : c.gain;
        s->t_pan = c.pan < -1 ? -1 : c.pan > 1 ? 1 : c.pan;
        s->c_gain = glide_coeff(c.glide);
        s->c_pan = glide_coeff(c.glide);
      }
      break;
    case Cmd::sample_pitch:
      if (SampleVoice* s = sample_of(c.id)) {
        const double step = static_cast<double>(s->base_step) * static_cast<double>(c.gain);
        s->step = step < 1 ? 1 : static_cast<uint64_t>(core::num::round(step));
      }
      break;
    case Cmd::sample_stop:
      // Id 0: every sampled voice but those on the bus kept (`sample_stop_all`; slot -1 none).
      for (SampleVoice& v : samples) {
        SampleVoice* s = c.id == 0 ? (v.live && v.bus != c.slot ? &v : nullptr) : sample_of(c.id);
        if (s != nullptr && !s->stopping) {
          s->stopping = true;
          s->t_gain = 0;
          s->c_gain = glide_coeff(c.glide);
          // Seven and a half time constants: the fade is 65 dB down when the slot is freed.
          s->free_at = frame + frames_of(c.glide * 7500);
        }
        if (c.id != 0) break;
      }
      break;
    case Cmd::stream_new: {
      StreamVoice& v = streams[c.slot];
      v = StreamVoice{};
      v.live = true;
      v.bus = c.bus;
      v.echo = c.echo;
      break;
    }
    case Cmd::stream_set: {
      StreamVoice& v = streams[c.slot];
      v.t_gain = c.gain < 0 ? 0 : c.gain;
      v.t_pan = c.pan;
      v.c_gain = glide_coeff(c.glide);
      v.c_pan = glide_coeff(c.glide);
      if (c.glide <= 0) {
        v.gain = v.t_gain;
        v.pan = v.t_pan;
        pan_gains(v.pan, v.gl, v.gr);
      }
      break;
    }
    case Cmd::stream_hold:
      streams[c.slot].held = c.gain > 0;
      streams[c.slot].c_gain = glide_coeff(c.glide);
      break;
    case Cmd::stream_stop: {
      StreamVoice& v = streams[c.slot];
      v.stopping = true;
      v.t_gain = 0;
      v.c_gain = glide_coeff(kStopFadeS);
      v.free_at = frame + frames_of(kStopFreeS * 1000);
      break;
    }
  }
}

Synth::Synth(uint32_t seed, EchoRoom room) : impl_(std::make_unique<Impl>(seed, room)) {}
Synth::~Synth() = default;

static uint8_t bus_of(int bus) {
  return static_cast<uint8_t>(bus < 0 ? 0 : bus >= kBuses ? kBuses - 1 : bus);
}

void Synth::tone(const Tone& tone, int bus) {
  Command c;
  c.kind = Cmd::tone;
  c.bus = bus_of(bus);
  c.tone = tone;
  impl_->push(c);
}

void Synth::noise(const Noise& noise, int bus) {
  Command c;
  c.kind = Cmd::noise;
  c.bus = bus_of(bus);
  c.noise = noise;
  impl_->push(c);
}

LayerId Synth::layer(const LayerSpec& spec, int bus) {
  for (int i = 0; i < kMaxLayers; i++) {
    if (impl_->used[i]) continue;
    impl_->used[i] = true;
    impl_->has_sent[i] = false;
    Command c;
    c.kind = Cmd::layer_new;
    c.bus = bus_of(bus);
    c.slot = static_cast<int16_t>(i);
    c.spec = spec;
    impl_->push(c);
    return LayerId{static_cast<int16_t>(i)};
  }
  return LayerId{};
}

static bool near(float a, float b) {
  const float d = a > b ? a - b : b - a;
  const float m = a < 0 ? -a : a;
  return d <= kSetEpsilon * (m > 1 ? m : 1);
}

void Synth::set(LayerId id, const LayerTarget& t, float glide_s) {
  if (!id.valid() || !impl_->used[id.slot]) return;
  LayerTarget& last = impl_->sent[id.slot];
  if (impl_->has_sent[id.slot] && near(last.level, t.level) && near(last.hz, t.hz) &&
      near(last.cutoff, t.cutoff) && near(last.grit, t.grit) && near(last.pan, t.pan)) {
    return;
  }
  last = t;
  impl_->has_sent[id.slot] = true;
  Command c;
  c.kind = Cmd::layer_set;
  c.slot = id.slot;
  c.target = t;
  c.glide = glide_s;
  impl_->push(c);
}

void Synth::stop(LayerId id) {
  if (!id.valid() || !impl_->used[id.slot]) return;
  impl_->used[id.slot] = false;
  Command c;
  c.kind = Cmd::layer_stop;
  c.slot = id.slot;
  impl_->push(c);
}

void Synth::bus_gain(int bus, float gain, float glide_s) {
  Command c;
  c.kind = Cmd::bus;
  c.bus = bus_of(bus);
  c.gain = gain;
  c.glide = glide_s;
  impl_->push(c);
}

void Synth::muffle(float treble, float corner_hz, float glide_s) {
  Command c;
  c.kind = Cmd::muffle;
  c.gain = treble;
  c.pan = corner_hz;
  c.glide = glide_s;
  impl_->push(c);
}

void Synth::swap_stereo(bool on) {
  Command c;
  c.kind = Cmd::swap;
  c.gain = on ? 1.0f : 0.0f;
  impl_->push(c);
}

void Synth::binaural(bool on) {
  Command c;
  c.kind = Cmd::binaural;
  c.gain = on ? 1.0f : 0.0f;
  impl_->push(c);
}

void Synth::room(const RoomSound& room, float glide_s) {
  Command c;
  c.kind = Cmd::room;
  c.room = room;
  c.glide = glide_s;
  impl_->push(c);
}

SampleId Synth::sample(const Pcm& pcm, const SamplePlay& play, int bus) {
  if (pcm.samples.empty() || pcm.rate < 1) return SampleId{};
  Command c;
  c.kind = Cmd::sample_new;
  c.bus = bus_of(bus);
  c.id = impl_->next_sample;
  c.pcm = &pcm;
  c.play = play;
  impl_->prune_sent();
  if (!impl_->push(c)) return SampleId{};
  impl_->sent_samples.emplace_back(c.id, &pcm);
  if (++impl_->next_sample == 0) impl_->next_sample = 1;
  return SampleId{c.id};
}

void Synth::sample_set(SampleId id, float gain, float pan, float glide_s) {
  if (!id.valid()) return;
  Command c;
  c.kind = Cmd::sample_set;
  c.id = id.id;
  c.gain = gain;
  c.pan = pan;
  c.glide = glide_s;
  impl_->push(c);
}

void Synth::sample_pitch(SampleId id, float ratio) {
  if (!id.valid() || !(ratio > 0)) return;
  Command c;
  c.kind = Cmd::sample_pitch;
  c.id = id.id;
  c.gain = ratio;  // the rate's multiplier over the one it began with
  impl_->push(c);
}

StreamRing::StreamRing(int frames, bool stereo)
    : channels(stereo ? 2 : 1),
      size(std::bit_ceil(static_cast<uint32_t>((frames < 1 ? 1 : frames) * (stereo ? 2 : 1)))),
      data(std::make_unique<float[]>(size)) {}

int StreamRing::queued() const {
  return static_cast<int>(head.load(std::memory_order_acquire) -
                          tail.load(std::memory_order_acquire)) /
         channels;
}

int StreamRing::room() const { return static_cast<int>(size) / channels - queued(); }

int StreamRing::feed(const float* samples, int frames) {
  const int fits = room(), n = frames < fits ? frames : fits;
  if (n <= 0) return 0;
  const uint32_t at = head.load(std::memory_order_relaxed),
                 count = static_cast<uint32_t>(n * channels);
  for (uint32_t i = 0; i < count; i++) data[(at + i) & (size - 1)] = samples[i];
  head.store(at + count, std::memory_order_release);
  return n;
}

StreamId Synth::stream(const StreamSpec& spec) {
  for (int i = 0; i < kMaxStreams; i++) {
    if (impl_->stream_used[i] || !impl_->stream_free[i].load(std::memory_order_acquire)) continue;
    impl_->stream_used[i] = true;
    impl_->stream_free[i].store(false, std::memory_order_relaxed);
    std::shared_ptr<StreamRing>& r = impl_->rings[i];
    // One that is still somebody's is left to them: theirs may be feeding it yet.
    if (!r || r.use_count() > 1 || r->channels != (spec.stereo ? 2 : 1) ||
        static_cast<int>(r->size) / r->channels < spec.frames)
      r = std::make_shared<StreamRing>(spec.frames, spec.stereo);
    Command c;
    c.kind = Cmd::stream_new;
    c.bus = bus_of(spec.bus);
    c.slot = static_cast<int16_t>(i);
    c.echo = spec.echo;
    impl_->push(c);
    return StreamId{static_cast<int16_t>(i)};
  }
  return StreamId{};
}

std::shared_ptr<StreamRing> Synth::ring(StreamId id) const {
  return id.valid() && impl_->stream_used[id.slot] ? impl_->rings[id.slot] : nullptr;
}

int Synth::feed(StreamId id, const float* samples, int frames) {
  if (!id.valid() || !impl_->stream_used[id.slot] || frames <= 0) return 0;
  const int n = impl_->rings[id.slot]->feed(samples, frames);
  if (n < frames)
    impl_->overfed.fetch_add(static_cast<uint64_t>(frames - n), std::memory_order_relaxed);
  return n;
}

int Synth::queued(StreamId id) const {
  return id.valid() && impl_->rings[id.slot] ? impl_->rings[id.slot]->queued() : 0;
}

void Synth::hold(StreamId id, bool held, float glide_s) {
  if (!id.valid() || !impl_->stream_used[id.slot]) return;
  Command c;
  c.kind = Cmd::stream_hold;
  c.slot = id.slot;
  c.gain = held ? 1.0f : 0.0f;
  c.glide = glide_s;
  impl_->push(c);
}

void Synth::steer(StreamId id, float gain, float pan, float glide_s) {
  if (!id.valid() || !impl_->stream_used[id.slot]) return;
  Command c;
  c.kind = Cmd::stream_set;
  c.slot = id.slot;
  c.gain = gain;
  c.pan = pan;
  c.glide = glide_s;
  impl_->push(c);
}

void Synth::sample_stop(SampleId id, float fade_s) {
  if (!id.valid()) return;
  Command c;
  c.kind = Cmd::sample_stop;
  c.id = id.id;
  c.glide = fade_s > 0.001f ? fade_s : 0.001f;
  impl_->push(c);
}

void Synth::sample_stop_all(float fade_s, int keep_bus) {
  Command c;
  c.kind = Cmd::sample_stop;
  c.id = 0;
  c.slot = static_cast<int16_t>(keep_bus);
  c.glide = fade_s > 0.001f ? fade_s : 0.001f;
  impl_->push(c);
}

bool Synth::sample_live(SampleId id) const {
  if (!id.valid()) return false;
  // Sent and not applied yet: it will sound at the next block.
  if (id.id > impl_->applied_sample.load(std::memory_order_acquire)) return true;
  for (const std::atomic<uint32_t>& s : impl_->sample_ids) {
    if (s.load(std::memory_order_relaxed) == id.id) return true;
  }
  return false;
}

bool Synth::reads(const Pcm& pcm) const {
  impl_->prune_sent();
  for (const auto& s : impl_->sent_samples)
    if (s.second == &pcm) return true;
  for (const std::atomic<const Pcm*>& p : impl_->sample_pcms)
    if (p.load(std::memory_order_acquire) == &pcm) return true;
  return false;
}

void Synth::stop(StreamId id) {
  if (!id.valid() || !impl_->stream_used[id.slot]) return;
  impl_->stream_used[id.slot] = false;
  Command c;
  c.kind = Cmd::stream_stop;
  c.slot = id.slot;
  impl_->push(c);
}

void Synth::render(float* out, int frames) {
  while (frames > 0) {
    const int n = frames < kBlock ? frames : kBlock;
    impl_->block(out, n);
    out += 2 * static_cast<size_t>(n);
    frames -= n;
  }
}

double Synth::now_s() const {
  return static_cast<double>(impl_->frames.load(std::memory_order_acquire)) / kRate;
}

Stats Synth::stats() const {
  Stats s;
  s.frames = impl_->frames.load(std::memory_order_acquire);
  s.voices = impl_->voices_live.load(std::memory_order_relaxed);
  s.layers = impl_->layers_live.load(std::memory_order_relaxed);
  s.samples = impl_->samples_live.load(std::memory_order_relaxed);
  s.dropped = impl_->dropped.load(std::memory_order_relaxed);
  s.stolen = impl_->stolen.load(std::memory_order_relaxed);
  s.reduction_db = impl_->reduction.load(std::memory_order_relaxed);
  s.starved = impl_->starved.load(std::memory_order_relaxed);
  s.overfed = impl_->overfed.load(std::memory_order_relaxed);
  return s;
}

}  // namespace ge::audio
