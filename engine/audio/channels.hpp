// SOUNDS IN A WORLD: recordings placed at points, heard by a listener, and how many may sound at
// once. A game says "entity 7 fired, here" (`Channels::play`), moves its sources as they move,
// and once a frame hands the listener over (`update`); everything else (how loud, which side,
// which sound gives way) is decided here and steered on the synth's sampled voices.
//
// HEARING (`hear`) is two numbers, both pure:
//
//   the GAIN  falls linearly with distance, `volume * (1 - distance * attenuation)`, silent past
//             1 / attenuation: an attenuation of 1/1000 a unit is heard a thousand units away,
//             0 is heard everywhere at full level (an announcer, the player's own sounds)
//   the PAN   is the source's direction against the listener's right, `dot(right, to source)`
//             over the distance, times `width`; a source on the listener is centred
//
// THE CHANNELS are a fixed number of sounding slots, each a sampled voice and who made it:
//
//   * a sound on an entity's numbered channel (channel != 0) REPLACES what that entity's channel
//     was playing: a weapon's next shot cuts its last, a voice's next line its first;
//   * channel 0 never replaces, so overlapping footsteps or ricochets stack;
//   * when every slot is taken the new sound STEALS the slot heard most quietly right now (the
//     oldest among equals), and is dropped instead when it would be quieter still;
//   * a sound that does not loop and is out of earshot when played is never started.
//
// THE DOPPLER SHIFT (`set_doppler`, off until a game sets a speed of sound): a source closing on
// the listener sounds higher, one leaving lower, by `(c + d * v_listener.u) / (c + d * v_source.u)`
// where u is the way from the listener to the source, c the speed of sound in world units a second
// and d the strength (`s_doppler`: 1 real, 0 off), held to half and twice the pitch. The
// velocities are the game's (`Emit::vel`, `move`, `Listener::vel`), never guessed from places.
// STEREO SEPARATION (`set_width`, `s_separation`) is the pan's width: 0 is mono, 1 a source to the
// right only in the right ear.
//
// The listener's own entity (`Listener::entity`) is heard at its volume, centred, wherever its
// sources are: a player's own gun is not to one side of his head.
//
// Deterministic like the synth: the same plays and updates give the same steering calls.
//
// ge:summary Sounds in a world: hear (distance gain, pan) and Channels (entity channels, stealing)
// ge:keywords loudness-while-playing
// ge:keywords spatial 3d positional listener attenuation distance pan channel
// ge:keywords channel-limit steal replace entity loop source move update hear heard
// ge:keywords doppler doppler_ratio s_doppler s_separation stereo-separation set_width
// ge:keywords set_doppler spatial-settings add_spatial_cvars sound-speed
// ge:skill audio
// ge:test tests/audio_channels_test.cpp
#pragma once

#include <cstdint>
#include <vector>

#include "audio/pcm.hpp"
#include "audio/synth.hpp"
#include "console/cvar.hpp"
#include "core/quat.hpp"

namespace ge::audio {

struct Listener {
  core::Vec3 at{0, 0, 0};
  core::Vec3 right{1, 0, 0};  // unit length
  core::Vec3 vel{0, 0, 0};    // world units a second (the Doppler shift)
  int entity = -1;            // whose sounds are the listener's own (-1: nobody's)
};

struct Heard {
  float gain = 0;
  float pan = 0;
};

// How a source at `at` is heard (see the header). `width` scales the pan (1: a source square to
// the right is only in the right ear).
Heard hear(const Listener& listener, core::Vec3 at, float volume, float attenuation,
           float width = 1);

// The Doppler ratio of a source at `at` moving at `vel` (world units a second) for `listener`:
// the pitch's multiplier, 1 when `strength` or `sound_speed` is 0 or the source is on the
// listener, held to 0.5..2.
float doppler_ratio(const Listener& listener, core::Vec3 at, core::Vec3 vel, float strength,
                    float sound_speed);

// The player's spatial sound settings, read each frame by a game that applies them to its channels
// (`set_width`, `set_doppler`): `s_separation` and `s_doppler` (`add_spatial_cvars`).
struct SpatialSettings {
  float separation = 1;  // the pan's width: 0 mono, 1 full
  float doppler = 0;     // the Doppler shift's strength: 0 off, 1 real
};
// Both settings bound to `s`, a player's (kArchive).
void add_spatial_cvars(console::Cvars& cvars, SpatialSettings& s);

// A sound in the world, as a game plays it.
struct Emit {
  int entity = -1;  // who made it (-1: the world, never replaced)
  int channel = 0;  // the entity's channel: != 0 replaces, 0 stacks
  core::Vec3 at{0, 0, 0};
  core::Vec3 vel{0, 0, 0};  // world units a second (the Doppler shift; 0: still)
  float volume = 1;
  float attenuation = 0.001f;  // per world unit
  float pitch = 1;
  float echo = 0;
  Loop loop = Loop::file;
};

class Channels {
 public:
  // `limit` slots (at most kMaxSamples), played on the synth's `bus`; the pan's `width`.
  Channels(Synth& synth, int limit = 16, int bus = 0, float width = 1);

  // Play `pcm` (kept alive by the caller while it may sound). Returns the voice, or an invalid
  // id when it was out of earshot or quieter than every slot.
  SampleId play(const Pcm& pcm, const Emit& emit);
  // Move every sound `entity` is making (a rocket's flight, a player running while he fires).
  void move(int entity, core::Vec3 at, core::Vec3 vel = {0, 0, 0});
  // What `entity` plays on `channel` is as loud as `volume` from the next update, falling off by
  // `attenuation`: a fire that grows, a machine winding down. The voice goes on where it is.
  void level(int entity, int channel, float volume, float attenuation);
  // The pan's width from now on (`s_separation`: 0 mono, 1 full).
  void set_width(float width) { width_ = width; }
  // The Doppler shift from the next update: `strength` (`s_doppler`, 0 off) at `sound_speed` world
  // units a second (0: off; a game whose unit is an inch says 13 500).
  void set_doppler(float strength, float sound_speed) {
    doppler_ = strength;
    sound_speed_ = sound_speed;
  }
  // Stop what `entity` plays on `channel` (0: everything it plays).
  void stop(int entity, int channel = 0, float fade_s = 0.02f);
  // The listener this frame: every sounding slot is heard again and steered over `glide_s`,
  // and slots whose voice has ended are freed.
  void update(const Listener& listener, float glide_s = 0.03f);

  int playing() const;  // slots taken
  int stolen() const { return stolen_; }
  int skipped() const { return skipped_; }  // plays dropped as out of earshot or too quiet

  struct Slot {
    SampleId voice;
    int entity = -1;
    int channel = 0;
    core::Vec3 at{0, 0, 0};
    core::Vec3 vel{0, 0, 0};
    float volume = 1, attenuation = 0;
    float shift = 1;  // the Doppler ratio last sent
    bool loops = false;
    uint64_t order = 0;
    Heard heard;
  };
  const std::vector<Slot>& slots() const { return slots_; }

 private:
  Heard heard_of(int entity, core::Vec3 at, float volume, float attenuation) const;

  Synth& synth_;
  int bus_;
  float width_;
  float doppler_ = 0, sound_speed_ = 0;
  Listener listener_;
  std::vector<Slot> slots_;
  uint64_t order_ = 0;
  int stolen_ = 0, skipped_ = 0;
};

}  // namespace ge::audio
