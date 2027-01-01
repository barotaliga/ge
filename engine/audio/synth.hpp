// THE INSTRUMENT every sound is played on: a fixed-capacity DSP graph that renders 48 kHz stereo
// float. A sound is a list of numbers (`sound.hpp`) played here, or, for a game that ships
// recordings, a `Pcm` (`pcm.hpp`) played as a SAMPLED VOICE beside them.
//
// THE GRAPH, per block of `kBlock` frames:
//   one-shots (`tone`, `noise`)  oscillators or a noise window -> drive -> filter -> envelope
//   layers (`layer`, `set`)      a steered source -> drive -> filter -> level
//   samples (`sample`)           a recording read at its own rate (cubic interpolation, so
//                                22 kHz plays at 48 kHz without its steps), looped where its
//                                loop is, -> a steered gain
//        each -> pan -> its BUS's gain -> the mix, with a send into the shared ECHO
//   the send -> the ROOM's reverb (reverb.hpp), while a room is set
//   the mix + the echo + the room -> the MUFFLE (a high shelf, while set) -> the LIMITER -> out
//
// THE BUSES are the faders: every voice and layer is played on one of `kBuses`, and a bus's gain
// (`bus_gain`) is applied as it renders, so a fader moved mid-sound is heard at once and a bus at
// zero mutes its echo too. Which bus is which is the game's (its `mix_of`).
//
// THE ECHO is one filtered feedback delay every voice can send into, so overlapping sounds sit in
// the same place: outdoors what answers is a treeline a few hundred metres off, short and damped.
//
// THE ROOM is the space round the listener (`room`, a RoomSound: the walls' early echoes and a
// reverberant tail, room.hpp probes it from the level), fed by the same send; it also sets how
// much of the outdoor echo is heard, so a closed room silences the treeline.
//
// THE STREAMS are sound made elsewhere (a talker's voice off the network, engine/net/voice.hpp):
// mono samples the producer `feed`s into a stream's own single-producer single-consumer ring,
// played on a bus with a gain and a pan like a layer, through the echo send and the limiter.
// A stream rendered with nothing fed plays silence and counts it (`Stats::starved`): a producer
// keeps `queued` a few frames ahead (`voice_listener_mix` keeps two voice frames). A stereo stream
// (music read as it plays) is one ring, so its sides never part.
//
// THE LIMITER keeps a stack of sounds out of the clip: a soft-knee compressor at -10 dBFS, ratio
// 12, 5 ms attack (slower would let a landing through; faster would distort the bass inside a
// cycle) and 250 ms release. Single sounds (-34 to -20 dBFS) pass untouched.
//
// A SAMPLED VOICE is steered like a layer (`sample_set`: a gain and a pan on a glide, which is
// how `channels.hpp` places a moving source each frame) and ends on its own when a recording
// that does not loop runs out. Its `Pcm` is read in place, never copied: the caller keeps it
// alive until the synth is gone, or until `reads` says no voice reads it any more (a voice
// stopped still fades for a while on the render thread, so a recording freed at its
// `sample_stop` is read after it was freed). `kMaxSamples` sound at once; a new one past that
// steals the quietest (`Stats::stolen`), so a far sound gives way before a near one.
//
// THREADS: the game thread is the PRODUCER (`tone`, `noise`, `layer`, `set`, `stop`, `bus_gain`)
// and the render thread is the CONSUMER (`render`): calls travel through a single-producer
// single-consumer ring and are applied at the start of the next block, so `render` never locks
// and never allocates. Offline (a test, a lab) both are the same thread: call, then render. A
// full ring drops the call and counts it (`Stats::dropped`); a full voice pool steals the oldest
// one-shot (`Stats::stolen`).
//
// DETERMINISTIC: the same calls before the same `render`s give the same bytes on every platform
// (`dsp.hpp`), which is what makes a sound's buffer a golden and a lab digest.
//
// ge:summary The synth: one-shots, steered layers, buses, echo, limiter; the producer/render ring
// ge:keywords synth instrument dsp-graph render block one-shot layer bus fader echo delay
// ge:keywords limiter compressor ring spsc command producer consumer render-thread device
// ge:keywords voice-pool steal stats offline-render room reverb stream feed queued starved pcm
// ge:keywords stereo-stream stream-ring stream-spec hold
// ge:keywords reads pcm-lifetime use-after-free free-recording muffle high-shelf underwater-sound
// ge:keywords swap_stereo s_swapstereo
// ge:skill audio
// ge:test tests/audio_synth_test.cpp
#pragma once

#include <atomic>
#include <cstdint>
#include <memory>

#include "audio/pcm.hpp"
#include "audio/reverb.hpp"
#include "audio/voice.hpp"

namespace ge::audio {

inline constexpr int kBlock = 128;           // frames a block: the unit calls are applied at
inline constexpr int kBuses = 4;             // faders
inline constexpr int kMaxVoices = 96;        // one-shots sounding at once
inline constexpr int kMaxLayers = 48;        // layers built at once
inline constexpr int kMaxSamples = 32;       // sampled voices sounding at once
inline constexpr int kRingSize = 1024;       // calls in flight between two blocks
inline constexpr int kMaxStreams = 32;       // streams built at once (a talker each)
inline constexpr int kStreamFrames = 16384;  // mono frames a stream's ring holds (0.34 s)

// A layer, as `layer` handed it out. Invalid when the synth had no free slot.
struct LayerId {
  int16_t slot = -1;
  bool valid() const { return slot >= 0; }
};

// A sampled voice, as `sample` handed it out: an id never reused (0: none, as when the ring was
// full). It stays valid to steer and stop after the voice has ended; those calls do nothing.
struct SampleId {
  uint32_t id = 0;
  bool valid() const { return id != 0; }
};

// How a sampled voice loops.
enum class Loop : uint8_t {
  file,   // where the recording's own loop says (`Pcm::loops`), else once
  once,   // never, whatever the file says
  whole,  // the whole recording, over and over
};

// One play of a recording.
struct SamplePlay {
  float gain = 1;   // linear, on the recording's own level
  float pan = 0;    // -1 left .. 1 right
  float pitch = 1;  // a rate multiplier: 2 is an octave up and half as long
  float echo = 0;   // the send into the shared echo, 0..1
  float delay_ms = 0;
  Loop loop = Loop::file;
  int64_t from = 0;   // the recording's frame it starts at (a paused track played on), clamped
  bool keep = false;  // never stolen for a new voice while another could be (music)
};

// A stream, as `stream` handed it out. Invalid when the synth had no free slot.
struct StreamId {
  int16_t slot = -1;
  bool valid() const { return slot >= 0; }
};

// ONE STREAM's ring: the producer writes at `head`, the render thread reads at `tail`, both in
// samples. It outlives the stream and the synth for as long as a producer holds it.
struct StreamRing {
  explicit StreamRing(int frames, bool stereo);
  // Queue `frames` after those already queued (left and right in turn for a stereo stream): how
  // many fit. One thread at a time; never blocks.
  int feed(const float* samples, int frames);
  int queued() const;  // frames fed and not yet rendered
  int room() const;    // frames that would fit now

  const int channels;
  const uint32_t size;  // samples, a power of two
  const std::unique_ptr<float[]> data;
  std::atomic<uint32_t> head{0}, tail{0};
};

// How a stream is built.
struct StreamSpec {
  int bus = 0;
  float echo = 0;              // the send into the shared echo, 0..1
  bool stereo = false;         // left and right fed in turn; its pan is a balance
  int frames = kStreamFrames;  // what its ring holds at least
};

// The shared echo's room.
struct EchoRoom {
  float delay_s = 0.21f;
  float feedback = 0.24f;
  float damp_hz = 1800;
};

struct Stats {
  uint64_t frames = 0;     // rendered since creation
  uint32_t voices = 0;     // one-shots sounding after the last block
  uint32_t layers = 0;     // layers built
  uint32_t dropped = 0;    // calls lost to a full ring
  uint32_t samples = 0;    // sampled voices sounding after the last block
  uint32_t stolen = 0;     // one-shots and sampled voices cut short for a new one
  float reduction_db = 0;  // the limiter's gain reduction after the last block (<= 0)
  uint64_t starved = 0;    // stream frames rendered as silence, nothing fed
  uint64_t overfed = 0;    // stream frames refused by a full ring
};

class Synth {
 public:
  // `seed` draws the noise pools and every noise window's offset.
  explicit Synth(uint32_t seed = 1, EchoRoom room = {});
  ~Synth();
  Synth(const Synth&) = delete;
  Synth& operator=(const Synth&) = delete;

  // --- the producer (the game thread) ---
  void tone(const Tone& tone, int bus = 0);
  void noise(const Noise& noise, int bus = 0);
  // Build a layer, silent until steered. Invalid when all `kMaxLayers` are built.
  LayerId layer(const LayerSpec& spec, int bus = 0);
  // Steer it: every field of `target` is reached on the one-pole `glide_s` (a pitch on half
  // of it). A target within 1e-4 of the last one sent is not sent again.
  void set(LayerId id, const LayerTarget& target, float glide_s);
  // Fade it out over a few hundredths and free its slot.
  void stop(LayerId id);
  // A fader: the bus's gain, reached on `glide_s` (0: set at once, as before a sound plays).
  void bus_gain(int bus, float gain, float glide_s = 0.05f);
  // THE MUFFLE: the whole mix's treble over `corner_hz` (a high shelf, 12 dB an octave into it)
  // at `treble` of itself (0.001..1; 1 the dry mix, as a synth starts), reached on `glide_s` (0:
  // at once). A listener under water hears the world through it (Quake II's 0.25 at 5 kHz).
  void muffle(float treble, float corner_hz = 5000, float glide_s = 0.05f);
  // The left and right channels swapped at the output (speakers wired the other way round), or
  // back. A synth starts unswapped.
  void swap_stereo(bool on);
  // THE TWO EARS (headphones): every sampled voice's pan heard as a head hears it, the far ear
  // later (up to 0.66 ms), quieter and duller (sample_voice.hpp's far_ear), rather than by level
  // alone; a centred voice is heard as before. A synth starts without.
  void binaural(bool on);
  // The listener's room, glided to over `glide_s` (0: at once). A synth starts with none.
  void room(const RoomSound& room, float glide_s = 0.3f);
  // Play a recording. `pcm` is read in place and must outlive the synth. Invalid when the ring
  // was full or the recording is empty.
  SampleId sample(const Pcm& pcm, const SamplePlay& play, int bus = 0);
  // Steer a sampled voice: its gain and pan reached on the one-pole `glide_s`.
  void sample_set(SampleId id, float gain, float pan, float glide_s = 0.02f);
  // Its rate `ratio` times the one it began with (its play's pitch kept under it): a Doppler
  // shift, at once, never glided.
  void sample_pitch(SampleId id, float ratio);
  // Fade it out over `fade_s` and free its slot.
  void sample_stop(SampleId id, float fade_s = 0.01f);
  // Every sampled voice faded out over `fade_s` (a player's `stopsound`) but those on `keep_bus`
  // (the music's; -1 none); layers and streams play on.
  void sample_stop_all(float fade_s = 0.01f, int keep_bus = -1);
  // Whether it is still sounding (or waiting for its first block). Safe from the producer.
  bool sample_live(SampleId id) const;
  // Whether a sampled voice reads `pcm`: one sounding, fading out, or sent and not yet applied.
  // A recording may be freed once this is false (and no `sample` of it is sent after). Producer.
  bool reads(const Pcm& pcm) const;
  // Build a stream at gain 1, centred, with `echo` of it sent to the echo. Invalid when all
  // `kMaxStreams` are built or a stopped one has not finished fading. Its ring is allocated the
  // first time its slot is used, here, on the producer's thread.
  StreamId stream(const StreamSpec& spec);
  StreamId stream(int bus = 0, float echo = 0) {
    return stream(StreamSpec{.bus = bus, .echo = echo});
  }
  // Its ring, for a producer on a thread of its own (music.hpp's reader): fed from that thread and
  // no other, and never after `stop`. Null for an invalid stream.
  std::shared_ptr<StreamRing> ring(StreamId id) const;
  // Silent over `glide_s` with what is queued kept, or playing on from there (a pause).
  void hold(StreamId id, bool held, float glide_s = 0.02f);
  // Queue `frames` samples (pairs for a stereo stream) to play after those already queued: how many
  // fit (the rest are dropped and counted in `Stats::overfed`). Never blocks.
  int feed(StreamId id, const float* samples, int frames);
  // Frames fed and not yet rendered: the producer's lead.
  int queued(StreamId id) const;
  // Its gain and pan, reached on the one-pole `glide_s`.
  void steer(StreamId id, float gain, float pan, float glide_s);
  // Fade it out over a few hundredths, drop what is still queued, and free its slot.
  void stop(StreamId id);

  // --- the consumer (the render thread) ---
  // Render `frames` of interleaved stereo (L, R, L, R, ...) into `out`, applying every call
  // that arrived since the last block at the start of each block.
  void render(float* out, int frames);

  // The synth's clock: frames rendered over the rate, s. Safe from either thread.
  double now_s() const;
  Stats stats() const;

  struct Impl;

 private:
  std::unique_ptr<Impl> impl_;
};

}  // namespace ge::audio
