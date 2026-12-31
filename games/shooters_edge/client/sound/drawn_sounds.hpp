// WHAT ONLY THE DRAWING KNOWS, HEARD: a brick that lands, a body on fire, a thing that flies past.
// No server told of these and no recording holds them, so whatever draws them says how they sound,
// into this thread's box, and the playback (demo_sound.hpp) takes it on its next frame:
//
//   drawn_sounds().once(landing);                       a DemoSound, by name: played once
//   drawn_sounds().hum({.id = hum_id(kJet, holder),     a hum: told again every drawn frame for as
//                       .name = "ambience/fire1.wav",   long as it lasts, each time where it is
//                       .at = nearest, .volume = 0.4f});  and how loud it is now
//
// A HUM is one voice for as long as its `id` is told: it begins the first time, goes where it is
// told, swells and fades with its volume without starting over, and fades out once it has not been
// told for `kHumHeldS`. Two fires of one recording are two ids. Told twice in a frame, the last
// word stands.
//
// THE VOICES (`DrawnHums`) are a few of their own on the effects' bus, so hums never silence a
// shot, a torch or a machine; with more hums than voices the loudest where the listener stands
// have them, and one that waits takes a voice only by being clearly louder, so two alike never
// trade one back and forth. A hum too faint to hear waits for one.
//
// A drawer with no playback (a lab, a server) fills a box nobody empties: it keeps the last few.
//
// ge:summary Sounds only the drawing knows: told once, or hummed while told, and their voices
// ge:keywords drawn-sounds effect-sound hum drawn-hum debris-landing burning-sound once
// ge:keywords drawn_sounds hum_id take_once take_hums loop-loudness sound-of-an-effect
// ge:skill audio shooter
// ge:test tests/shooters_edge_drawn_sounds_test.cpp
#pragma once

#include <cstddef>
#include <cstdint>
#include <functional>
#include <span>
#include <string_view>
#include <vector>

#include "audio/channels.hpp"
#include "audio/faders.hpp"
#include "audio/pcm.hpp"
#include "audio/synth.hpp"
#include "core/quat.hpp"
#include "shooter/vec.hpp"
#include "shooters_edge/client/demos/demo.hpp"

namespace shooters_edge::client {

inline constexpr size_t kDrawnOnceKept = 16, kDrawnHumsKept = 64;  // told and not yet taken
inline constexpr int kDrawnHumVoices = 4;
inline constexpr float kHumHeldS = 0.1f;  // a hum not told for this long is over
inline constexpr float kHumFadeS =
    0.04f;  // the fade's time constant: silent, and its voice free, in 0.3 s

// A hum's identity: what kind of thing hums (a number the teller picks for it, unlike any other
// teller's of its game) and which one of them.
constexpr uint64_t hum_id(uint32_t kind, int which) {
  return (static_cast<uint64_t>(kind) << 32) | static_cast<uint32_t>(which);
}

struct DrawnHum {
  uint64_t id = 0;
  const char* name = nullptr;  // under the sounds' folder; static text
  sh::Vec3f at{};              // units
  float volume = 1;            // 0..1, as it is now
  float attenuation = 1;       // the sound message's factor (DemoSound::attenuation)
  int entity = -1;             // whose it is: the listener's own is heard centred (-1: nobody's)
};

// What a game asks of this. Each is off until the game turns it on, by a setting of its own or for
// good (GameAdapter::drawn), so a game that asks for nothing sounds as it always did.
struct DrawnSwitches {
  bool hums = false;          // the drawn effects' hums are heard
  bool loops_follow = false;  // an entity's loop follows a loudness that changes while it plays
};

class DrawnSounds {
 public:
  void once(const DemoSound& sound);
  void hum(const DrawnHum& hum);
  // What was told since the last take, in the order it was.
  std::vector<DemoSound> take_once();
  std::vector<DrawnHum> take_hums();

 private:
  std::vector<DemoSound> once_;
  std::vector<DrawnHum> hums_;
};

// This thread's box: what is drawn on a thread is heard by the playback on it, and by no other.
DrawnSounds& drawn_sounds();

class DrawnHums {
 public:
  explicit DrawnHums(ge::audio::Synth& synth, int bus = ge::audio::kBusEffects,
                     int voices = kDrawnHumVoices);
  // The recording a hum's name asks for (null: none, and it stays silent).
  using Open = std::function<const ge::audio::Pcm*(const char* name)>;
  // One frame of `dt` s: `told` begun, moved and made as loud as told times `volume`, those no
  // longer told ended, all of it heard by `listener`.
  void step(std::span<const DrawnHum> told, const ge::audio::Listener& listener, float volume,
            float dt, const Open& open);
  void silence();
  void set_doppler(float strength, float sound_speed);
  int64_t started() const { return started_; }
  // Hums still told, and the voices they have.
  size_t held() const { return hums_.size(); }
  const ge::audio::Channels& voices() const { return voices_; }

 private:
  struct Held {
    uint64_t id = 0;
    std::string_view name;
    const ge::audio::Pcm* pcm = nullptr;
    int voice = 0;  // the entity its voice plays as
    ge::core::Vec3 at{0, 0, 0}, vel{0, 0, 0};
    float volume = 0, attenuation = 0;
    float quiet_s = 0;  // since it was last told
    float gain = 0;     // as the listener would hear it now
  };
  bool sounding(const Held& h) const;
  void begin(const Held& h);

  ge::audio::Channels voices_;
  std::vector<Held> hums_;
  std::vector<const Held*> waiting_;
  int next_voice_ = -2;
  bool doppler_ = false;
  int64_t started_ = 0;
};

}  // namespace shooters_edge::client
