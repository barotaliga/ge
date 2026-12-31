// The loops a game's entities carry, heard by the law the game states (classic/loop_law.hpp)
// through the window's own playback (client/demos/demo_sound.hpp): how loud at each distance, every
// copy of one recording one voice, followed as it comes nearer. Quake III Arena's curve is the one
// read off the original game's mixer.
//
// ge:summary Tests: looping sounds fall off by their game's law, copies of one are one voice
// ge:keywords test loop-law looping-sounds fall-off merged-loop q3 speaker fire doppler
// ge:skill audio testing
#include <algorithm>
#include <cmath>
#include <span>
#include <string>
#include <utility>
#include <vector>

#include "audio/synth.hpp"
#include "audio/wav.hpp"
#include "check.hpp"
#include "shooters_edge/classic/loop_law.hpp"
#include "shooters_edge/client/content/files.hpp"
#include "shooters_edge/client/demos/demo_sound.hpp"
#include "shooters_edge/client/module/game_adapter.hpp"
#include "vfs/pak.hpp"

namespace {

namespace au = ge::audio;
namespace cl = shooters_edge::client;

// A playback of Quake III Arena's over a pack of one recording, the listener at the origin.
struct Room {
  cl::SearchPath files;
  au::Synth synth;
  cl::DemoSounds sounds;
  cl::DemoState s;

  explicit Room(const cl::GameAdapter& game) : sounds(synth, files, 0.1f, au::kBusEffects, game) {
    std::vector<float> tone(4410);
    for (size_t i = 0; i < tone.size(); i++) tone[i] = (i / 20) % 2 == 0 ? 0.3f : -0.3f;
    std::vector<uint8_t> pak;
    std::string error;
    CHECK(ge::vfs::write_pak({{"sound/loop.wav", au::wav_bytes(tone, 1, 22050)}}, &pak, &error));
    CHECK_MSG(cl::add_archive(files, "pak0.pak", std::move(pak), error), error);
    s.sounds = {"", "loop.wav"};
    s.entities.resize(80);
    sounds.level(s, nullptr);
  }
  void loop(size_t n, ge::shooter::Vec3f at) {
    s.entities[n].present = true;
    s.entities[n].loop = 1;
    s.entities[n].origin = at;
  }
  // The root mean square of each ear, once a change has settled.
  struct Ears {
    double left = 0, right = 0;
    double both() const { return std::sqrt(left * left + right * right); }
  };
  Ears hear() {
    Ears e;
    std::vector<float> out(size_t{2} * 480);
    for (int i = 0; i < 60; i++) {
      sounds.frame(s, {}, {}, 1, 0.01f);
      synth.render(out.data(), 480);
      if (i < 40) continue;
      for (size_t k = 0; k < out.size(); k += 2) {
        e.left += double(out[k]) * double(out[k]);
        e.right += double(out[k + 1]) * double(out[k + 1]);
      }
    }
    return {std::sqrt(e.left), std::sqrt(e.right)};
  }
};

const cl::GameAdapter& q3() { return cl::adapter_of("q3"); }

}  // namespace

TEST(a_loop_of_quake_iiis_is_as_loud_at_each_distance_as_in_the_original) {
  if (q3().loops == nullptr) ge::test::skip("this build has no Quake III Arena (SE_GAMES)");
  Room r(q3());
  r.loop(5, {40, 0, 0});
  const double whole = r.hear().both();
  CHECK(whole > 0);
  constexpr struct {
    float away;
    double part;
  } kCurve[] = {{80, 1}, {330, 0.8}, {580, 0.6}, {830, 0.4}, {1080, 0.2}, {1280, 0.04}, {1340, 0}};
  for (const auto& [away, part] : kCurve) {
    r.loop(5, {away, 0, 0});
    const double got = r.hear().both() / whole;
    CHECK_MSG(std::abs(got - part) < 0.01, std::to_string(away) + ": " + std::to_string(got));
  }
  CHECK(r.sounds.stats().entity_loops == 1);  // one voice all the way, never begun again
  r.loop(5, {80, 0, 0});                      // and back into earshot
  CHECK(std::abs(r.hear().both() / whole - 1) < 0.01);
}

TEST(copies_of_one_loop_are_one_voice_as_loud_as_they_are_together) {
  if (q3().loops == nullptr) ge::test::skip("this build has no Quake III Arena (SE_GAMES)");
  Room r(q3());
  r.loop(5, {60, 0, 0});
  const double one = r.hear().both();
  r.loop(6, {60, 0, 0});
  CHECK(std::abs(r.hear().both() / one - 2) < 0.02);
  for (size_t n = 7; n < 70; n++) r.loop(n, {60, 0, 0});  // an ear hears no more than its most
  CHECK(std::abs(r.hear().both() / one - 2 * q3().loops->ear_most) < 0.05);
  CHECK(r.sounds.stats().entity_loops == 1);
  // The many to the left, one to the right: heard from both sides, more from the left.
  for (size_t n = 5; n < 70; n++) r.s.entities[n].present = n < 8;
  r.loop(5, {0, 500, 0}), r.loop(6, {0, 500, 0}), r.loop(7, {0, -500, 0});
  const Room::Ears e = r.hear();
  CHECK_MSG(e.left > 1.2 * e.right && e.right > 0, std::to_string(e.left / e.right));
}

TEST(a_sound_of_quake_iiis_played_once_carries_as_far_as_its_loops) {
  if (q3().once == nullptr) ge::test::skip("this build has no Quake III Arena (SE_GAMES)");
  const auto shot = [](const cl::GameAdapter& game, int entity, float away) {
    Room r(game);
    cl::DemoSound d;
    d.entity = entity, d.sound = 1, d.channel = 2, d.origin = {away, 0, 0};
    r.sounds.frame(r.s, {}, {}, 1, 0.01f);  // where the listener stands, and who it is
    r.sounds.frame(r.s, {&d, 1}, {}, 1, 0.01f);
    std::vector<float> out(size_t{2} * 4800);  // a tenth of a second, half of the recording
    r.synth.render(out.data(), 4800);
    double sum = 0;
    for (const float v : out) sum += double(v) * double(v);
    return std::sqrt(sum);
  };
  const double whole = shot(q3(), 1, 0);  // the listener's own
  CHECK(whole > 0);
  CHECK(std::abs(shot(q3(), 1, 700) / whole - 1) < 0.01);
  for (const auto& [away, part] :
       {std::pair{80.f, 1.0}, {330.f, 0.8}, {830.f, 0.4}, {1280.f, 0.04}}) {
    const double got = shot(q3(), 5, away) / whole;
    CHECK_MSG(std::abs(got - part) < 0.01, std::to_string(away) + ": " + std::to_string(got));
  }
  CHECK(shot(q3(), 5, 1340) < 1e-6);
  // A game that states no law keeps the sound message's: half at 500 units.
  cl::GameAdapter plain = q3();
  plain.once = nullptr;
  CHECK(std::abs(shot(plain, 5, 500) / whole - 0.5) < 0.01);
}

TEST(the_law_shares_a_loop_between_the_ears_and_ends_at_its_reach) {
  constexpr ge::classic::LoopLaw kLaw{.full_units = 80, .fall_per_unit = 0.0008, .ear_most = 2};
  CHECK(std::abs(ge::classic::loop_reach(kLaw) - 1330) < 1e-9);
  const ge::classic::LoopEars ahead = ge::classic::loop_ear(kLaw, 1, 80, 0);
  CHECK(ahead.left == 0.5 && ahead.right == 0.5);
  const ge::classic::LoopEars right = ge::classic::loop_ear(kLaw, 0.5, 705, 1);
  CHECK(right.left == 0 && std::abs(right.right - 0.25) < 1e-12);
  CHECK(ge::classic::loop_merge(kLaw, ge::classic::loop_ear(kLaw, 1, 1331, 0)).gain == 0);
  const ge::classic::LoopVoice v = ge::classic::loop_merge(kLaw, {5, 1});
  CHECK(v.gain == 3 && std::abs(v.pan + 1.0 / 3) < 1e-12);  // the left held to 2
}
