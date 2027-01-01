// The synth's render side: the voice pool (claimed, stolen, enveloped, filtered), the layers
// steered toward their targets, the sampled voices and the streams, each rendered a block at a
// time, then the block mixed through the buses, the echo, the room, the muffle and the limiter.
// The state is synth_internal.hpp's; the API that feeds it, synth.cpp's.
//
// ge:summary The synth's render: one-shot envelopes, layers, streams, buses, echo and limiter
// ge:keywords synth render envelope attack hold decay voice-pool steal layer bus echo limiter
// ge:keywords soft-knee gain-reduction resample catmull-rom cubic-interpolation fixed-point loop
// ge:keywords starved muffle room
// ge:skill audio
// ge:test tests/audio_synth_test.cpp
#include "audio/synth_internal.hpp"

namespace ge::audio {

SampleVoice* Synth::Impl::sample_of(uint32_t id) {
  for (SampleVoice& s : samples) {
    if (s.live && s.id == id) return &s;
  }
  return nullptr;
}

// A free slot, or the quietest voice's (the oldest among equals): a far sound gives way first, and
// a voice kept (music) only once it is fading out or every other is kept too.
SampleVoice& Synth::Impl::claim_sample() {
  SampleVoice* pick = &samples[0];
  for (SampleVoice& s : samples) {
    if (!s.live) return s;
    const bool held = s.keep && !s.stopping, pick_held = pick->keep && !pick->stopping;
    if (held != pick_held) {
      if (pick_held) pick = &s;
      continue;
    }
    if (s.t_gain < pick->t_gain || (s.t_gain == pick->t_gain && s.order < pick->order)) {
      pick = &s;
    }
  }
  stolen.fetch_add(1, std::memory_order_relaxed);
  return *pick;
}

void Synth::Impl::start_sample(const Command& c) {
  SampleVoice& s = claim_sample();
  const int64_t start = frame + (c.play.delay_ms > 0 ? frames_of(c.play.delay_ms) : 0);
  begin_sample(s, *c.pcm, c.play, c.id, ++order, c.bus, start);
  // The slot's id before the applied mark, so `sample_live` never sees a gap between them.
  sample_pcms[static_cast<size_t>(&s - samples.data())].store(c.pcm, std::memory_order_release);
  sample_ids[static_cast<size_t>(&s - samples.data())].store(c.id, std::memory_order_relaxed);
  applied_sample.store(c.id, std::memory_order_release);
}

Voice& Synth::Impl::claim() {
  Voice* oldest = &voices[0];
  for (Voice& v : voices) {
    if (!v.live) return v;
    if (v.order < oldest->order) oldest = &v;
  }
  stolen.fetch_add(1, std::memory_order_relaxed);
  return *oldest;
}

// The gain curve: from the floor to the peak over the attack (never under kMinAttackMs, never
// over half the voice), the hold, then back to the floor at the end.
void Synth::Impl::envelope(Voice& v, float peak, float duration_ms, float attack_ms, float hold_ms,
                           bool exp_curve) {
  const int64_t n = v.end - v.start;
  float rise_ms = attack_ms > kMinAttackMs ? attack_ms : kMinAttackMs;
  if (rise_ms > duration_ms * 0.5f) rise_ms = duration_ms * 0.5f;
  int64_t rise = frames_of(rise_ms);
  rise = rise < 1 ? 1 : rise > n ? n : rise;
  int64_t hold = 0;
  if (hold_ms > 0) {
    int64_t until = rise + frames_of(hold_ms);
    const int64_t last = n - frames_of(5);
    if (until > last) until = last;
    if (until > rise) hold = until - rise;
  }
  v.exp_attack = v.exp_decay = exp_curve;
  v.floor = exp_curve ? kEnvFloor : 0;
  v.peak = exp_curve ? (peak > 1e-5f ? peak : 1e-5f) : peak;
  v.env = v.floor;
  v.attack_end = v.start + rise;
  v.hold_end = v.attack_end + hold;
  const int64_t decay = v.end - v.hold_end;
  if (exp_curve) {
    v.attack_step = ramp_ratio(v.floor, v.peak, rise);
    v.decay_step = ramp_ratio(v.peak, v.floor, decay);
  } else {
    v.attack_step = (v.peak - v.floor) / static_cast<float>(rise);
    v.decay_step = decay > 0 ? (v.floor - v.peak) / static_cast<float>(decay) : 0;
  }
}

void Synth::Impl::place(Voice& v, float delay_ms, float duration_ms) {
  v.live = true;
  v.order = ++order;
  v.start = frame + (delay_ms > 0 ? frames_of(delay_ms) : 0);
  int64_t n = frames_of(duration_ms);
  v.end = v.start + (n < 1 ? 1 : n);
}

void Synth::Impl::filter(Voice& v, const Filter& f) {
  svf_init(v.svf, f.type, f.q);
  v.cut = safe_cutoff(f.hz);
  v.cut_mul = f.to_hz > 0 ? ramp_ratio(v.cut, safe_cutoff(f.to_hz), v.end - v.start) : 1;
  v.ctl = 0;
  if (f.type != FilterType::none) svf_tune(v.svf, v.cut);
}

void Synth::Impl::start_tone(const Tone& t, int bus) {
  if (t.duration_ms <= 0 || t.volume <= 0) return;
  Voice& v = claim();
  v = Voice{};
  place(v, t.delay_ms, t.duration_ms);
  v.tone = true;
  v.bus = bus;
  v.wave = t.wave;
  v.oscs = t.detune_cents > 0 ? 2 : 1;
  if (v.oscs == 2) {
    v.detune[0] = static_cast<float>(libm::exp(t.detune_cents * 0.000577622650466621));
    v.detune[1] = 1 / v.detune[0];
  }
  v.hz = t.from_hz > 1 ? t.from_hz : 1;
  const float to = t.to_hz > 0 ? (t.to_hz > 1 ? t.to_hz : 1) : v.hz;
  v.hz_mul = ramp_ratio(v.hz, to, v.end - v.start);
  if (t.vibrato.rate_hz > 0 && t.vibrato.depth_cents != 0) {
    v.lfo_dt = t.vibrato.rate_hz / kRate;
    v.vib_depth = t.vibrato.depth_cents;
    v.vib_from = v.start + frames_of(t.vibrato.delay_ms);
    v.vib_full = v.vib_from + frames_of(80);
    if (v.vib_full > v.end) v.vib_full = v.end;
  }
  if (t.drive > 0) {
    v.curve = curve_for(tables, t.drive);
    v.push = shaper_push(t.drive);
  }
  filter(v, t.filter);
  envelope(v, v.oscs == 2 ? t.volume * kPairShare : t.volume, t.duration_ms, t.attack_ms, t.hold_ms,
           true);
  pan_gains(t.pan, v.gl, v.gr);
  v.echo = clamp01(t.echo);
}

void Synth::Impl::start_noise(const Noise& n, int bus) {
  if (n.duration_ms <= 0 || n.volume <= 0) return;
  Voice& v = claim();
  v = Voice{};
  place(v, n.delay_ms, n.duration_ms);
  v.tone = false;
  v.bus = bus;
  v.color = static_cast<int>(n.color);
  v.pos = static_cast<uint32_t>(core::next(rng) * kPoolFrames);
  filter(v, n.filter);
  envelope(v, n.volume, n.duration_ms, n.attack_ms, n.hold_ms, n.attack_ms > 0 || n.hold_ms > 0);
  pan_gains(n.pan, v.gl, v.gr);
  v.echo = clamp01(n.echo);
}

void Synth::Impl::start_layer(LayerVoice& l, const LayerSpec& spec, int bus) {
  l = LayerVoice{};
  l.live = true;
  l.bus = bus;
  l.spec = spec;
  l.oscs = spec.kind == LayerSpec::Kind::tone && spec.detune_cents > 0 ? 2 : 1;
  if (l.oscs == 2) {
    l.detune[0] = static_cast<float>(libm::exp(spec.detune_cents * 0.000577622650466621));
    l.detune[1] = 1 / l.detune[0];
  }
  if (spec.vibrato.rate_hz > 0) l.lfo_dt = spec.vibrato.rate_hz / kRate;
  if (spec.kind == LayerSpec::Kind::tone && spec.drive) l.curve = curve_for(tables, kLayerDrive);
  if (spec.kind == LayerSpec::Kind::noise) {
    l.pos = static_cast<uint32_t>(core::next(rng) * kPoolFrames);
  }
  svf_init(l.svf, spec.filter, spec.q);
  if (spec.filter != FilterType::none) svf_tune(l.svf, l.cut);
}

void Synth::Impl::steer(LayerVoice& l, const LayerTarget& t, float glide) {
  if (!l.live || l.stopping) return;
  const float c = glide_coeff(glide);
  l.t_level = t.level > 0 ? t.level : 0;
  l.c_level = c;
  l.t_hz = t.hz > 1 ? t.hz : 1;
  l.c_hz = glide_coeff(glide * 0.5f);
  l.t_cut = safe_cutoff(t.cutoff);
  l.c_cut = c;
  l.t_push = kGritFloor + (kGritPush - kGritFloor) * clamp01(t.grit);
  l.c_push = c;
  l.t_pan = t.pan < -1 ? -1 : t.pan > 1 ? 1 : t.pan;
  l.c_pan = c;
  if (l.fresh) {
    l.fresh = false;
    l.hz = l.t_hz;
    l.cut = l.t_cut;
    l.push = l.t_push;
    l.pan = l.t_pan;
    if (l.spec.filter != FilterType::none) svf_tune(l.svf, l.cut);
    pan_gains(l.pan, l.gl, l.gr);
  }
}

void Synth::Impl::render_voice(Voice& v, int64_t b0, int count) {
  const int64_t b1 = b0 + count;
  const int64_t s = v.start > b0 ? v.start : b0;
  const int64_t e = v.end < b1 ? v.end : b1;
  const float* bus = bus_gain[v.bus].data();
  const float* pool = tables.noise[v.color].data();
  const bool filtered = v.svf.type != FilterType::none;
  for (int64_t f = s; f < e; f++) {
    // the envelope
    if (f < v.attack_end) {
      v.env = v.exp_attack ? v.env * v.attack_step : v.env + v.attack_step;
      if (f + 1 == v.attack_end) v.env = v.peak;
    } else if (f >= v.hold_end) {
      v.env = v.exp_decay ? v.env * v.decay_step : v.env + v.decay_step;
      if (v.env < 0) v.env = 0;
    }
    float x;
    if (v.tone) {
      float vib = 1;
      if (v.lfo_dt > 0 && f >= v.vib_from) {
        const float depth = f >= v.vib_full ? v.vib_depth
                                            : v.vib_depth * static_cast<float>(f - v.vib_from) /
                                                  static_cast<float>(v.vib_full - v.vib_from);
        vib = cents_ratio(depth * sine_at(tables, v.lfo_phase));
        v.lfo_phase = advance(v.lfo_phase, v.lfo_dt);
      }
      x = 0;
      for (int j = 0; j < v.oscs; j++) {
        const float dt = v.hz * v.detune[j] * vib / kRate;
        x += oscillate(tables, v.wave, v.phase[j], dt);
        v.phase[j] = advance(v.phase[j], dt);
      }
      v.hz *= v.hz_mul;
      if (v.curve) x = shape(v.curve, x * v.push);
    } else {
      x = pool[v.pos];
      if (++v.pos == kPoolFrames) v.pos = 0;
    }
    if (filtered) {
      v.cut *= v.cut_mul;
      if (++v.ctl == kControl) {
        v.ctl = 0;
        svf_tune(v.svf, v.cut);
      }
      x = svf_tick(v.svf, x);
    }
    const int i = static_cast<int>(f - b0);
    x *= v.env * bus[i];
    mix_l[i] += x * v.gl;
    mix_r[i] += x * v.gr;
    mix_e[i] += x * v.echo;
  }
  if (v.end <= b1) v.live = false;
}

void Synth::Impl::render_layer(LayerVoice& l, int64_t b0, int count) {
  if (l.stopping && b0 >= l.free_at) {
    l.live = false;
    return;
  }
  if (l.level < kSilent && l.t_level <= 0) {
    l.level = 0;
    return;
  }
  const float* bus = bus_gain[l.bus].data();
  const bool tone = l.spec.kind == LayerSpec::Kind::tone;
  const bool filtered = l.svf.type != FilterType::none;
  const float* pool = tables.noise[static_cast<int>(l.spec.color)].data();
  const float share = l.oscs == 2 ? kPairShare : 1;
  for (int i = 0; i < count; i++) {
    l.level += (l.t_level - l.level) * l.c_level;
    float x;
    if (tone) {
      l.hz += (l.t_hz - l.hz) * l.c_hz;
      float vib = 1;
      if (l.lfo_dt > 0) {
        vib = cents_ratio(l.spec.vibrato.depth_cents * sine_at(tables, l.lfo_phase));
        l.lfo_phase = advance(l.lfo_phase, l.lfo_dt);
      }
      x = 0;
      for (int j = 0; j < l.oscs; j++) {
        const float dt = l.hz * l.detune[j] * vib / kRate;
        x += oscillate(tables, l.spec.wave, l.phase[j], dt);
        l.phase[j] = advance(l.phase[j], dt);
      }
      if (l.curve) {
        l.push += (l.t_push - l.push) * l.c_push;
        x = shape(l.curve, x * l.push) * kGritTrim;
      }
    } else {
      x = pool[l.pos];
      if (++l.pos == kPoolFrames) l.pos = 0;
    }
    if (++l.ctl == kControl) {
      l.ctl = 0;
      // The cutoff and the pan move a control step at a time: their glides are tenths of a
      // second, a control step a third of a millisecond.
      for (int k = 0; k < kControl; k++) {
        l.cut += (l.t_cut - l.cut) * l.c_cut;
        l.pan += (l.t_pan - l.pan) * l.c_pan;
      }
      if (filtered) svf_tune(l.svf, l.cut);
      pan_gains(l.pan, l.gl, l.gr);
    }
    if (filtered) x = svf_tick(l.svf, x);
    x *= l.level * share * bus[i];
    mix_l[i] += x * l.gl;
    mix_r[i] += x * l.gr;
    mix_e[i] += x * l.spec.echo;
  }
}

// A stream's samples off its ring; what is not there is silence, counted as starved.
void Synth::Impl::render_stream(int slot, int64_t b0, int count) {
  StreamVoice& v = streams[slot];
  StreamRing& r = *rings[slot];
  if (v.stopping && b0 >= v.free_at) {
    v.live = false;
    r.tail.store(r.head.load(std::memory_order_acquire), std::memory_order_release);
    stream_free[slot].store(true, std::memory_order_release);
    return;
  }
  const float* bus = bus_gain[v.bus].data();
  const uint32_t fed = r.head.load(std::memory_order_acquire);
  uint32_t read = r.tail.load(std::memory_order_relaxed);
  const float* data = r.data.get();
  const uint32_t mask = r.size - 1;
  const bool stereo = r.channels == 2;
  uint64_t silent = 0;
  for (int i = 0; i < count; i++) {
    v.gain += ((v.held ? 0 : v.t_gain) - v.gain) * v.c_gain;
    if (v.held && v.gain < 1e-4f) continue;  // faded: what is queued waits
    if (++v.ctl == kControl) {
      v.ctl = 0;
      for (int k = 0; k < kControl; k++) v.pan += (v.t_pan - v.pan) * v.c_pan;
      pan_gains(v.pan, v.gl, v.gr);
    }
    if (read == fed) {
      ++silent;
      continue;
    }
    const float level = v.gain * bus[i];
    const float x = data[read++ & mask] * level;
    const float y = stereo ? data[read++ & mask] * level : x;
    mix_l[i] += x * v.gl;
    mix_r[i] += y * v.gr;
    mix_e[i] += (stereo ? 0.5f * (x + y) : x) * v.echo;
  }
  r.tail.store(read, std::memory_order_release);
  if (silent && !v.stopping) starved.fetch_add(silent, std::memory_order_relaxed);
}

void Synth::Impl::block(float* out, int count) {
  drain();
  for (int i = 0; i < count; i++) mix_l[i] = mix_r[i] = mix_e[i] = 0;
  for (int b = 0; b < kBuses; b++) {
    Bus& bus = buses[b];
    for (int i = 0; i < count; i++) {
      bus.gain += (bus.target - bus.gain) * bus.coeff;
      bus_gain[b][i] = bus.gain;
    }
  }
  uint32_t live = 0;
  for (Voice& v : voices) {
    if (!v.live || v.start >= frame + count) continue;
    render_voice(v, frame, count);
    live += v.live;
  }
  uint32_t built = 0;
  for (LayerVoice& l : layers) {
    if (!l.live) continue;
    render_layer(l, frame, count);
    built += l.live;
  }
  uint32_t sounding = 0;
  for (int k = 0; k < kMaxSamples; k++) {
    SampleVoice& s = samples[k];
    if (s.live && s.start < frame + count) {
      render_sample(s, frame, count, bus_gain[s.bus].data(), mix_l.data(), mix_r.data(),
                    mix_e.data(), two_ears);
    }
    sounding += s.live;
    sample_ids[k].store(s.live ? s.id : 0, std::memory_order_relaxed);
    // Released after the block read it: the producer that sees null may free the recording.
    sample_pcms[k].store(s.live ? s.pcm : nullptr, std::memory_order_release);
  }
  samples_live.store(sounding, std::memory_order_relaxed);
  for (int k = 0; k < kMaxStreams; k++)
    if (streams[k].live) render_stream(k, frame, count);
  // The room (reverb.hpp): only while one is set, so a synth with none keeps its bits.
  const bool room = reverb.active();
  if (room) {
    for (int i = 0; i < count; i++) room_l[i] = room_r[i] = 0;
    reverb.process(mix_e.data(), room_l.data(), room_r.data(), count);
  }
  const float echo_share = room ? reverb.echo_share() : 1.0f;
  const int size = static_cast<int>(line.size());
  for (int i = 0; i < count; i++) {
    int read = line_write - line_delay;
    if (read < 0) read += size;
    echo_damp += (line[read] - echo_damp) * echo_coeff;
    line[line_write] = mix_e[i] + echo_feedback * echo_damp;
    if (++line_write == size) line_write = 0;
    float l = mix_l[i] + echo_damp * echo_share;
    float r = mix_r[i] + echo_damp * echo_share;
    if (room) {
      l += room_l[i];
      r += room_r[i];
    }
    if (muffling) {  // the treble over the corner cut to the muffle's gain
      muffle_gain += (muffle_target - muffle_gain) * muffle_coeff;
      const float cut = 1 - muffle_gain;
      l -= cut * svf_tick(shelf_l, l);
      r -= cut * svf_tick(shelf_r, r);
    }
    // The limiter: a soft-knee gain computer on the louder channel, smoothed in dB.
    const float a = l < 0 ? -l : l, b = r < 0 ? -r : r;
    const float peak = a > b ? a : b;
    float want = 0;
    if (peak > limit_below) {
      const float x = db_of(peak);
      const float over = x - kLimitThresholdDb;
      float y;
      if (2 * over < -kLimitKneeDb) {
        y = x;
      } else if (2 * (over < 0 ? -over : over) <= kLimitKneeDb) {
        const float d = over + kLimitKneeDb / 2;
        y = x + (1 / kLimitRatio - 1) * d * d / (2 * kLimitKneeDb);
      } else {
        y = kLimitThresholdDb + over / kLimitRatio;
      }
      want = y - x;
    }
    limit_g += (want - limit_g) * (want < limit_g ? limit_attack : limit_release);
    if (limit_g < -1e-4f) {
      const float g = gain_of_db(limit_g);
      l *= g;
      r *= g;
    }
    if (swapped) std::swap(l, r);  // the speakers wired the other way round
    const size_t at = 2 * static_cast<size_t>(i);
    out[at] = l < -1 ? -1 : l > 1 ? 1 : l;
    out[at + 1] = r < -1 ? -1 : r > 1 ? 1 : r;
  }
  // Back at the dry mix: the shelf is left out again, so a synth never muffled keeps its bits.
  if (muffling && muffle_target >= 1 && muffle_gain > 0.9999f) muffling = false;
  frame += count;
  frames.store(static_cast<uint64_t>(frame), std::memory_order_release);
  voices_live.store(live, std::memory_order_relaxed);
  layers_live.store(built, std::memory_order_relaxed);
  reduction.store(limit_g, std::memory_order_relaxed);
}

}  // namespace ge::audio
