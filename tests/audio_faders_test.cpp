// The faders any game can use (engine/audio/faders.hpp): the master over the effects and the
// ambience but not the music, each fader held to 0..1, `heard` false silences all three, and the
// synth's buses carry the gains (a sound on the ambience bus follows its fader alone). The music's
// own names (`bgmvolume`, `s_volume_music`) are one setting.
//
// ge:summary Tests the faders: master over effects and ambience, music apart, buses, synonyms
// ge:keywords test faders mix_of apply_faders bus effects music ambience bgmvolume s_volume_music
// ge:skill audio testing
#include "audio/faders.hpp"

#include <vector>

#include "audio/music_console.hpp"
#include "check.hpp"
#include "console/console.hpp"

using namespace ge::audio;

namespace {

float peak_of(Synth& s, double seconds) {
  std::vector<float> out(2 * static_cast<size_t>(seconds * kRate));
  s.render(out.data(), static_cast<int>(out.size() / 2));
  float p = 0;
  for (const float v : out) p = v > p ? v : -v > p ? -v : p;
  return p;
}

}  // namespace

TEST(the_master_scales_effects_and_ambience_but_not_the_music) {
  const BusGains g = mix_of({.master = 0.5, .effects = 0.8, .music = 0.6, .ambience = 0.4});
  CHECK(g.effects == 0.5f * 0.8f);
  CHECK(g.ambience == 0.5f * 0.4f);
  CHECK(g.music == 0.6f);  // the classic games' volume never reaches the CD
  const BusGains held = mix_of({.master = 3, .effects = -1, .music = 2, .ambience = 0.5});
  CHECK(held.effects == 0 && held.music == 1 && held.ambience == 0.5f);  // each held to 0..1
  const BusGains quiet = mix_of({.heard = false});
  CHECK(quiet.effects == 0 && quiet.music == 0 && quiet.ambience == 0);
}

TEST(each_fader_reaches_only_its_own_bus) {
  // A held tone on each bus; the ambience fader at zero silences the ambience's tone alone.
  const auto heard_on = [](int bus, const Faders& f) {
    Synth s;
    apply_faders(s, f, 0);
    s.tone({.wave = Wave::sine, .from_hz = 400, .duration_ms = 300, .hold_ms = 300}, bus);
    return peak_of(s, 0.2);
  };
  const Faders no_ambience{.ambience = 0};
  CHECK(heard_on(kBusAmbience, no_ambience) < 1e-6f);
  CHECK(heard_on(kBusEffects, no_ambience) > 0.001f);
  CHECK(heard_on(kBusMusic, no_ambience) > 0.001f);
  const Faders no_master{.master = 0};
  CHECK(heard_on(kBusEffects, no_master) < 1e-6f);
  CHECK(heard_on(kBusMusic, no_master) > 0.001f);  // the music is not under `volume`
}

TEST(bgmvolume_and_s_volume_music_are_one_setting) {
  ge::console::Console con;
  MusicConsole m;
  add_music_commands(con, m);
  con.execute("s_volume_music 0.25");
  CHECK(m.volume == 0.25);
  con.execute("bgmvolume 0.5");
  CHECK(m.volume == 0.5);
  CHECK(con.cvars().find("s_volume_music") == con.cvars().find("bgmvolume"));
}
