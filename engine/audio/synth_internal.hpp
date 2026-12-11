// The synth's insides, shared by its three files: the command the producer rings to the render
// thread, the voices, layers, buses and streams the render thread plays, and `Synth::Impl` that
// holds them. Not part of the API: only engine/audio/synth*.cpp include it.
//
// ge:summary The synth's internal state: commands, voices, layers, buses, streams, Synth::Impl
// ge:keywords synth impl command ring voice-pool layer bus stream-ring internal
// ge:skill audio
// ge:test tests/audio_synth_test.cpp
#pragma once

#include <array>
#include <atomic>
#include <memory>
#include <utility>
#include <vector>

#include "audio/dsp.hpp"
#include "audio/reverb.hpp"
#include "audio/sample_voice.hpp"
#include "audio/synth.hpp"
#include "core/libm/libm.hpp"
#include "core/num.hpp"
#include "core/prng.hpp"

namespace ge::audio {

namespace synth_detail {

namespace libm = core::libm;

// The limiter (see synth.hpp).
constexpr float kLimitThresholdDb = -10;
constexpr float kLimitKneeDb = 12;
constexpr float kLimitRatio = 12;
constexpr float kLimitAttackS = 0.005f;
constexpr float kLimitReleaseS = 0.25f;

// An exponential envelope may not reach zero, so it starts from and ends on this (-80 dB).
constexpr float kEnvFloor = 0.0001f;
// A layer under this level with a target of silence renders nothing.
constexpr float kSilent = 1e-6f;
// How long a stopped layer fades before its slot is free, s.
constexpr float kStopFadeS = 0.02f;
constexpr float kStopFreeS = 0.15f;
constexpr float kSetEpsilon = 1e-4f;

inline int64_t frames_of(float ms) {
  return static_cast<int64_t>(core::num::round(static_cast<double>(ms) * kRate / 1000));
}

inline float db_of(float x) {  // 20 log10 x, for x > 0
  return static_cast<float>(8.68588963806503655 * libm::log(static_cast<double>(x)));
}
inline float gain_of_db(float db) {
  return static_cast<float>(libm::exp(0.11512925464970229 * db));
}

enum class Cmd : uint8_t {
  tone,
  noise,
  layer_new,
  layer_set,
  layer_stop,
  bus,
  room,
  muffle,
  swap,
  binaural,
  sample_new,
  sample_set,
  sample_pitch,
  sample_stop,
  stream_new,
  stream_set,
  stream_stop
};

struct Command {
  Cmd kind = Cmd::tone;
  uint8_t bus = 0;
  int16_t slot = -1;
  Tone tone;
  Noise noise;
  LayerSpec spec;
  LayerTarget target;
  RoomSound room;
  float glide = 0;
  float gain = 0;
  float pan = 0;
  uint32_t id = 0;  // a sampled voice's
  const Pcm* pcm = nullptr;
  SamplePlay play;
  float echo = 0;
};

// ONE ONE-SHOT, from its first frame to its last.
struct Voice {
  bool live = false;
  bool tone = true;
  int64_t start = 0, end = 0;  // absolute frames, [start, end)
  int64_t attack_end = 0, hold_end = 0;
  uint64_t order = 0;  // for stealing the oldest
  float env = 0, peak = 0, floor = 0;
  bool exp_attack = true, exp_decay = true;
  float attack_step = 0, decay_step = 0;  // a multiplier (exp) or an increment (lin)
  // the tone
  Wave wave = Wave::sine;
  int oscs = 1;
  float phase[2] = {0, 0};
  float detune[2] = {1, 1};
  float hz = 440, hz_mul = 1;
  float lfo_phase = 0, lfo_dt = 0, vib_depth = 0;
  int64_t vib_from = 0, vib_full = 0;
  const float* curve = nullptr;
  float push = 1;
  // the noise
  int color = 0;
  uint32_t pos = 0;
  // the filter
  Svf svf;
  float cut = 1000, cut_mul = 1;
  int ctl = 0;
  // the output
  float gl = 1, gr = 1, echo = 0;
  int bus = 0;
};

// ONE LAYER, from `layer` to the end of its fade after `stop`.
struct LayerVoice {
  bool live = false;
  bool fresh = true;  // not steered yet: the first target is taken at once, but for the level
  bool stopping = false;
  int64_t free_at = 0;
  int bus = 0;
  LayerSpec spec;
  float level = 0, t_level = 0, c_level = 1;
  float hz = 100, t_hz = 100, c_hz = 1;
  float cut = 1000, t_cut = 1000, c_cut = 1;
  float push = kGritFloor, t_push = kGritFloor, c_push = 1;
  float pan = 0, t_pan = 0, c_pan = 1;
  int oscs = 1;
  float phase[2] = {0, 0};
  float detune[2] = {1, 1};
  float lfo_phase = 0, lfo_dt = 0;
  const float* curve = nullptr;
  uint32_t pos = 0;
  Svf svf;
  int ctl = 0;
  float gl = 1, gr = 1;
};

struct Bus {
  float gain = 1, target = 1, coeff = 1;
};

// ONE STREAM's ring: the producer writes at `head`, the render thread reads at `tail`.
struct StreamRing {
  std::unique_ptr<float[]> data;  // kStreamFrames, allocated on the slot's first use
  std::atomic<uint32_t> head{0}, tail{0};
};

// ONE STREAM as the render thread plays it, from `stream` to the end of its fade after `stop`.
struct StreamVoice {
  bool live = false;
  bool stopping = false;
  int64_t free_at = 0;
  int bus = 0;
  float echo = 0;
  float gain = 1, t_gain = 1, c_gain = 1;
  float pan = 0, t_pan = 0, c_pan = 1;
  float gl = 1, gr = 1;
  int ctl = 0;
};

}  // namespace synth_detail

using namespace synth_detail;  // the three synth files only

struct Synth::Impl {
  Tables tables;
  core::Rng rng;
  // the ring
  std::vector<Command> ring;
  std::atomic<uint32_t> head{0}, tail{0};
  // the producer's side
  std::array<bool, kMaxLayers> used{};
  std::array<LayerTarget, kMaxLayers> sent{};
  std::array<bool, kMaxLayers> has_sent{};
  std::array<bool, kMaxStreams> stream_used{};
  std::atomic<uint32_t> dropped{0};
  std::atomic<uint64_t> overfed{0};
  // the streams' rings, shared; `stream_free` is set by the render thread once a slot's fade ends
  std::array<StreamRing, kMaxStreams> rings{};
  std::array<std::atomic<bool>, kMaxStreams> stream_free{};
  // the render side
  std::array<Voice, kMaxVoices> voices{};
  std::array<LayerVoice, kMaxLayers> layers{};
  std::array<SampleVoice, kMaxSamples> samples{};
  std::array<StreamVoice, kMaxStreams> streams{};
  std::array<Bus, kBuses> buses{};
  uint64_t order = 0;
  int64_t frame = 0;  // the first frame of the next block
  std::array<float, kBlock> mix_l{}, mix_r{}, mix_e{};
  std::array<std::array<float, kBlock>, kBuses> bus_gain{};
  // the echo
  std::vector<float> line;
  int line_write = 0, line_delay = 1;
  float echo_feedback = 0, echo_coeff = 1, echo_damp = 0;
  // the room
  Reverb reverb;
  std::array<float, kBlock> room_l{}, room_r{};
  // the muffle: a high shelf on the mix (`Synth::muffle`), off (and skipped) while its gain is 1
  bool muffling = false;
  bool swapped = false;   // the channels swapped at the output (`Synth::swap_stereo`)
  bool two_ears = false;  // the sampled voices heard by two ears (`Synth::binaural`)
  float muffle_gain = 1, muffle_target = 1, muffle_coeff = 1;
  Svf shelf_l, shelf_r;
  // the limiter
  float limit_g = 0, limit_attack = 1, limit_release = 1, limit_below = 0;
  // the sampled voices' ids, for `sample_live`: the producer's next, the render side's
  // highest applied and each slot's sounding id (0: free)
  uint32_t next_sample = 1;
  std::atomic<uint32_t> applied_sample{0};
  std::array<std::atomic<uint32_t>, kMaxSamples> sample_ids{};
  // each slot's recording while it sounds (null: free), for `reads`, and the producer's
  // sampled voices sent and not yet applied (id, recording), pruned as they apply
  std::array<std::atomic<const Pcm*>, kMaxSamples> sample_pcms{};
  std::vector<std::pair<uint32_t, const Pcm*>> sent_samples;
  // the stats, read from any thread
  std::atomic<uint64_t> frames{0};
  std::atomic<uint32_t> voices_live{0}, layers_live{0}, samples_live{0}, stolen{0};
  std::atomic<uint64_t> starved{0};
  std::atomic<float> reduction{0};

  Impl(uint32_t seed, const EchoRoom& room) : tables(make_tables(seed)), rng(core::make_rng(seed)) {
    ring.resize(kRingSize);
    line.assign(static_cast<size_t>(kRate) + 1, 0);
    int d = static_cast<int>(core::num::round(static_cast<double>(room.delay_s) * kRate));
    line_delay = d < 1 ? 1 : d > kRate ? kRate : d;
    echo_feedback = room.feedback;
    echo_coeff = static_cast<float>(1 - libm::exp(-2 * kPi * room.damp_hz / kRate));
    limit_attack = glide_coeff(kLimitAttackS);
    limit_release = glide_coeff(kLimitReleaseS);
    limit_below = gain_of_db(kLimitThresholdDb - kLimitKneeDb / 2);
    for (auto& f : stream_free) f.store(true, std::memory_order_relaxed);
    for (auto& p : sample_pcms) p.store(nullptr, std::memory_order_relaxed);
    sent_samples.reserve(kRingSize);
  }

  // The producer's sent list without the voices the render side has applied.
  void prune_sent();

  bool push(const Command& c);

  void drain();

  void apply(const Command& c);

  SampleVoice* sample_of(uint32_t id);

  // A free slot, or the quietest voice's (the oldest among equals): a far sound gives way first.
  SampleVoice& claim_sample();

  void start_sample(const Command& c);

  Voice& claim();

  // The gain curve: from the floor to the peak over the attack (never under kMinAttackMs, never
  // over half the voice), the hold, then back to the floor at the end.
  static void envelope(Voice& v, float peak, float duration_ms, float attack_ms, float hold_ms,
                       bool exp_curve);

  void place(Voice& v, float delay_ms, float duration_ms);

  void filter(Voice& v, const Filter& f);

  void start_tone(const Tone& t, int bus);

  void start_noise(const Noise& n, int bus);

  void start_layer(LayerVoice& l, const LayerSpec& spec, int bus);

  static void steer(LayerVoice& l, const LayerTarget& t, float glide);

  void render_voice(Voice& v, int64_t b0, int count);

  void render_layer(LayerVoice& l, int64_t b0, int count);

  // A stream's samples off its ring; what is not there is silence, counted as starved.
  void render_stream(int slot, int64_t b0, int count);

  void block(float* out, int count);
};

}  // namespace ge::audio
