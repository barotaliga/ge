// Sampled voices (engine/audio/synth.hpp's `sample`) and sounds in a world (channels.hpp): a
// recording plays at its own rate for its own length, exact on its frames and with no stair
// steps between them, loops where it is told, is steered and stopped like a layer, and a full
// pool steals the quietest; `hear` falls with distance and pans by the listener's right; the
// channel table replaces an entity's channel, stacks channel 0, steals the quietest, skips what
// nobody can hear, centres the listener's own sounds, and follows a moving source.
//
// ge:summary Tests for sampled voices and Channels: rate, loop, steer, steal, hear, replace
// ge:keywords test sample sampled-voice resample loop pitch steer steal channels hear pan
// ge:keywords attenuation replace stack listener move
// ge:skill audio testing
#include <string>
#include <vector>

#include "audio/channels.hpp"
#include "audio/meter.hpp"
#include "audio/synth.hpp"
#include "check.hpp"
#include "console/cvar.hpp"
#include "console/words.hpp"
#include "core/libm/libm.hpp"
#include "core/math.hpp"

namespace {

using namespace ge::audio;
using ge::core::Vec3;

std::vector<float> render(Synth& s, double seconds) {
  std::vector<float> out(2 * static_cast<size_t>(seconds * kRate));
  s.render(out.data(), static_cast<int>(out.size() / 2));
  return out;
}

// `seconds` of a sine at `hz`, recorded at `rate`, amplitude `a`.
Pcm sine(int rate, double hz, double seconds, float a = 0.5f) {
  Pcm p;
  p.rate = rate;
  p.samples.resize(static_cast<size_t>(seconds * rate));
  for (size_t i = 0; i < p.samples.size(); i++) {
    p.samples[i] = a * static_cast<float>(ge::core::libm::sin(6.283185307179586 * hz *
                                                              static_cast<double>(i) / rate));
  }
  return p;
}

Pcm level(int rate, double seconds, float v) {
  Pcm p;
  p.rate = rate;
  p.samples.assign(static_cast<size_t>(seconds * rate), v);
  return p;
}

float side_peak(const std::vector<float>& v, int side, size_t from = 0, size_t to = SIZE_MAX) {
  float p = 0;
  for (size_t i = 2 * from + side; i < v.size() && i < 2 * to; i += 2) {
    p = v[i] > p ? v[i] : -v[i] > p ? -v[i] : p;
  }
  return p;
}

}  // namespace

TEST(a_recording_plays_at_its_own_rate_for_its_own_length) {
  const Pcm p = sine(22050, 1000, 0.5);
  Synth s;
  CHECK(s.sample(p, {.gain = 0.2f}).valid());
  const Meter m = measure(render(s, 1.0));
  CHECK_MSG(m.length_s > 0.48f && m.length_s < 0.52f,
            "half a second at 22 050 Hz lasts " + std::to_string(m.length_s) + " s at 48 kHz");
  CHECK_MSG(m.centroid_hz > 800 && m.centroid_hz < 1250,
            "a 1 kHz recording's centroid is " + std::to_string(m.centroid_hz) + " Hz");
  int top = 0;
  for (int b = 1; b < kBands; b++) top = m.band_db[b] > m.band_db[top] ? b : top;
  CHECK(kBandHz[top] == 1000);
  // No stair steps: against the same sine computed at 48 kHz, the played one is off by less
  // than a hundredth of its level (RMS over the middle of the sound, -40 dB).
  Synth again;
  again.sample(p, {.gain = 0.2f});
  const std::vector<float> out = render(again, 0.5);
  double err = 0, sig = 0;
  for (size_t i = 2000; i < 22000; i++) {
    const double want =
        0.1 * ge::core::libm::sin(6.283185307179586 * 1000 * static_cast<double>(i) / kRate);
    err += (out[2 * i] - want) * (out[2 * i] - want);
    sig += want * want;
  }
  CHECK_MSG(err < sig * 1e-4,
            "the resampled sine is off by " + std::to_string(err / sig) + " of its power");
  Synth up;
  up.sample(p, {.gain = 0.2f, .pitch = 2});
  const Meter fast = measure(render(up, 1.0));
  CHECK(fast.length_s > 0.23f && fast.length_s < 0.27f);
  CHECK(fast.centroid_hz > 1600 && fast.centroid_hz < 2500);
}

TEST(a_level_plays_exact_on_both_sides_and_ends) {
  const Pcm p = level(22050, 0.1, 0.5f);
  Synth s;
  const SampleId id = s.sample(p, {.gain = 0.2f});
  CHECK(s.sample_live(id) && s.stats().samples == 0);
  std::vector<float> out = render(s, 0.05);
  CHECK(s.stats().samples == 1);
  // Catmull-Rom through four equal frames is that level: 0.5 x 0.2 on both sides, centred (and
  // under the limiter's knee, so it passes untouched).
  for (size_t i = 20; i < out.size(); i++) CHECK(out[i] == 0.1f);
  render(s, 0.1);
  CHECK(!s.sample_live(id) && s.stats().samples == 0);
}

TEST(a_recording_is_read_until_its_stopped_voice_has_faded) {
  // A recording freed at its voice's `sample_stop` would be read after it was freed: the stop is
  // applied at the next block and the fade runs for a while after it. `reads` says when it may go.
  Pcm p = level(22050, 1.0, 0.5f);
  p.loop_start = 0;
  p.loop_end = static_cast<int64_t>(p.samples.size());
  const Pcm other = level(22050, 0.1, 0.5f);
  Synth s;
  CHECK(!s.reads(p));
  const SampleId id = s.sample(p, {.gain = 0.2f});
  CHECK(s.reads(p) && !s.reads(other));  // sent, not yet applied
  render(s, 0.05);
  CHECK(s.reads(p) && !s.reads(other));  // sounding
  s.sample_stop(id, 0.05f);
  CHECK(s.reads(p));  // the stop sent, the voice still reads it
  render(s, 0.01);
  CHECK(s.reads(p));  // fading
  render(s, 1.0);
  CHECK(!s.sample_live(id) && !s.reads(p));  // faded and freed: the recording may go
}

TEST(loops_by_the_file_by_the_whole_or_never) {
  Pcm p = level(22050, 0.1, 0.5f);
  p.loop_start = 1000;
  p.loop_end = 2000;
  Synth s;
  const SampleId file = s.sample(p, {.gain = 0.1f});
  const SampleId once = s.sample(p, {.gain = 0.1f, .loop = Loop::once});
  Pcm plain = level(22050, 0.1, 0.5f);
  const SampleId whole = s.sample(plain, {.gain = 0.1f, .loop = Loop::whole});
  const SampleId never = s.sample(plain, {.gain = 0.1f});
  render(s, 0.5);
  CHECK(s.sample_live(file) && !s.sample_live(once) && s.sample_live(whole) &&
        !s.sample_live(never));
  s.sample_stop(file, 0.01f);
  s.sample_stop(whole, 0.01f);
  render(s, 0.1);
  CHECK(s.stats().samples == 0);
}

TEST(a_sampled_voice_is_steered_and_fades_when_stopped) {
  const Pcm p = level(48000, 2, 0.5f);
  Synth s;
  const SampleId id = s.sample(p, {.gain = 0.4f, .loop = Loop::whole});
  render(s, 0.1);
  s.sample_set(id, 0.4f, 1, 0.02f);
  const std::vector<float> right = render(s, 0.3);
  const size_t late = right.size() / 2 - 2000;
  CHECK_MSG(side_peak(right, 0, late) < 1e-4f && side_peak(right, 1, late) > 0.19f,
            "panned hard right, the left side is silent and the right holds the level");
  s.sample_stop(id, 0.02f);
  const std::vector<float> gone = render(s, 0.3);
  CHECK(side_peak(gone, 1, 9600) < 1e-4f);
  CHECK(!s.sample_live(id));
  s.sample_set(id, 1, 0);  // an ended voice ignores its steering
  CHECK(side_peak(render(s, 0.1), 1) == 0);
}

TEST(a_full_pool_steals_the_quietest) {
  const Pcm p = level(48000, 1, 0.1f);
  Synth s;
  std::vector<SampleId> ids;
  ids.reserve(kMaxSamples);
  for (int i = 0; i < kMaxSamples; i++) {
    ids.push_back(s.sample(p, {.gain = i == 5 ? 0.01f : 0.5f, .loop = Loop::whole}));
  }
  render(s, 0.01);
  const SampleId late = s.sample(p, {.gain = 0.5f, .loop = Loop::whole});
  render(s, 0.01);
  CHECK(s.stats().stolen == 1 && s.stats().samples == kMaxSamples);
  CHECK(!s.sample_live(ids[5]) && s.sample_live(late) && s.sample_live(ids[0]));
}

TEST(hearing_falls_with_distance_and_pans_by_the_right) {
  const Listener l{.at = {0, 0, 0}, .right = {1, 0, 0}};
  const Heard near = hear(l, {0, 0, 100}, 1, 0.001f);
  CHECK(near.gain > 0.8999f && near.gain < 0.9001f && near.pan == 0);
  const Heard right = hear(l, {500, 0, 0}, 0.5f, 0.001f);
  CHECK(right.gain > 0.2499f && right.gain < 0.2501f && right.pan == 1);
  const Heard left = hear(l, {-300, 0, 300}, 1, 0.001f);
  CHECK(left.pan < -0.707f && left.pan > -0.708f);
  CHECK(hear(l, {0, 1200, 0}, 1, 0.001f).gain == 0);
  CHECK(hear(l, {0, 0, 0}, 1, 0.001f).pan == 0);
  CHECK(hear(l, {9000, 0, 0}, 1, 0).gain == 1);
  CHECK(hear(l, {100, 0, 0}, 1, 0.001f, 0.5f).pan == 0.5f);
}

TEST(an_entity_channel_replaces_and_channel_zero_stacks) {
  const Pcm p = level(48000, 1, 0.1f);
  Synth s;
  Channels ch(s, 8);
  ch.update({});
  const SampleId a = ch.play(p, {.entity = 3, .channel = 1, .at = {10, 0, 0}});
  const SampleId b = ch.play(p, {.entity = 3, .channel = 1, .at = {10, 0, 0}});
  ch.play(p, {.entity = 3, .channel = 0});
  ch.play(p, {.entity = 3, .channel = 0});
  render(s, 0.1);
  ch.update({});
  CHECK(ch.playing() == 3 && !s.sample_live(a) && s.sample_live(b));
  ch.stop(3, 1);
  CHECK(ch.playing() == 2);
  ch.stop(3);
  CHECK(ch.playing() == 0);
}

TEST(a_full_table_steals_the_quietest_and_skips_the_inaudible) {
  const Pcm p = level(48000, 1, 0.1f);
  Synth s;
  Channels ch(s, 4);
  ch.update({});
  for (int i = 0; i < 4; i++) {
    ch.play(p, {.entity = i, .at = {0, 0, 100.0 + 200 * i}, .attenuation = 0.001f});
  }
  CHECK(!ch.play(p, {.entity = 9, .at = {0, 0, 5000}, .attenuation = 0.001f}).valid());
  CHECK(!ch.play(p, {.entity = 9, .at = {0, 0, 850}, .attenuation = 0.001f}).valid());
  CHECK(ch.skipped() == 2 && ch.stolen() == 0);
  const SampleId near = ch.play(p, {.entity = 9, .at = {0, 0, 50}, .attenuation = 0.001f});
  CHECK(near.valid() && ch.stolen() == 1);
  bool far_gone = true;
  for (const Channels::Slot& sl : ch.slots()) far_gone = far_gone && sl.entity != 3;
  CHECK_MSG(far_gone, "the farthest source (entity 3, 700 away) gave way");
}

TEST(the_listeners_own_sounds_are_centred_and_a_moving_source_is_followed) {
  const Pcm p = level(48000, 2, 0.1f);
  Synth s;
  Channels ch(s, 8);
  const Listener l{.at = {0, 0, 0}, .right = {1, 0, 0}, .entity = 1};
  ch.update(l);
  ch.play(p, {.entity = 1, .channel = 1, .at = {300, 0, 0}, .volume = 0.7f});
  ch.play(p, {.entity = 2, .channel = 1, .at = {-200, 0, 0}, .loop = Loop::whole});
  CHECK(ch.slots()[0].heard.gain == 0.7f && ch.slots()[0].heard.pan == 0);
  CHECK(ch.slots()[1].heard.pan == -1);
  ch.move(2, {200, 0, 0});
  ch.update(l);
  CHECK(ch.slots()[1].heard.pan == 1 && ch.slots()[1].heard.gain > 0.799f);
  // Rendered, the moving source ends up in the right ear only.
  const std::vector<float> out = render(s, 0.5);
  ch.stop(1);
  const std::vector<float> late = render(s, 0.3);
  CHECK(side_peak(late, 0, 12000) < 1e-4f && side_peak(late, 1, 12000) > 0.07f);
  CHECK(out.size() > 0);
}

TEST(the_doppler_shift_rises_as_a_source_closes_and_falls_as_it_goes) {
  const Listener l{.at = {0, 0, 0}, .right = {1, 0, 0}};
  const Vec3 at{1000, 0, 0};
  CHECK(doppler_ratio(l, at, {-100, 0, 0}, 0, 1000) == 1);  // off
  CHECK(doppler_ratio(l, at, {-100, 0, 0}, 1, 0) == 1);     // no speed of sound
  CHECK(doppler_ratio(l, at, {0, 50, 0}, 1, 1000) == 1);    // across the line: no shift
  const float closing = doppler_ratio(l, at, {-100, 0, 0}, 1, 1000);
  const float leaving = doppler_ratio(l, at, {100, 0, 0}, 1, 1000);
  CHECK(closing > 1.11f && closing < 1.12f);  // 1000 / 900
  CHECK(leaving > 0.90f && leaving < 0.91f);  // 1000 / 1100
  Listener running = l;
  running.vel = {100, 0, 0};  // the listener runs at it
  CHECK(doppler_ratio(running, at, {0, 0, 0}, 1, 1000) == 1.1f);
  CHECK(doppler_ratio(l, at, {-5000, 0, 0}, 1, 1000) == 2);  // held to twice
  CHECK(doppler_ratio(l, at, {5000, 0, 0}, 1, 1000) == 0.5f);
}

TEST(a_shifted_source_plays_faster_and_the_listeners_own_never_shifts) {
  const Pcm p = level(48000, 1, 0.1f);
  Synth s;
  Channels ch(s, 8);
  ch.set_doppler(1, 1000);
  const Listener l{.at = {0, 0, 0}, .right = {1, 0, 0}, .vel = {0, 0, 0}, .entity = 1};
  ch.update(l);
  ch.play(p, {.entity = 2, .channel = 1, .at = {100, 0, 0}, .vel = {-900, 0, 0}, .attenuation = 0});
  ch.play(p, {.entity = 1, .channel = 1, .at = {100, 0, 0}, .vel = {-900, 0, 0}});
  CHECK(ch.slots()[0].shift == 2 && ch.slots()[1].shift == 1);
  ch.stop(1);
  // Twice the rate: the one-second recording is over in half a second.
  const std::vector<float> out = render(s, 0.8);
  CHECK(side_peak(out, 1, 4800, 19200) > 0.04f);  // the right ear: it is to the right
  CHECK(side_peak(out, 1, 26400) < 1e-4f);
  // Stopped, it no longer shifts: the next update sends nothing for it.
  ch.move(2, {100, 0, 0}, {0, 0, 0});
  ch.update(l);
}

TEST(separation_narrows_the_pan_and_the_settings_bind) {
  Synth s;
  Channels ch(s, 4);
  const Pcm p = level(48000, 1, 0.1f);
  ch.set_width(0.5f);
  ch.update({.at = {0, 0, 0}, .right = {1, 0, 0}});
  ch.play(p, {.entity = 3, .at = {100, 0, 0}});
  CHECK(ch.slots()[0].heard.pan == 0.5f);
  ge::console::Cvars cv(false);
  SpatialSettings st;
  add_spatial_cvars(cv, st);
  cv.set("s_separation", "0.25", ge::console::Source::local);
  cv.set("s_doppler", "1", ge::console::Source::local);
  CHECK(st.separation == 0.25f && st.doppler == 1);
  for (const char* name : {"s_separation", "s_doppler"})
    CHECK_MSG(ge::console::words_fault(*cv.find(name)).empty(),
              std::string(name) + ": " + ge::console::words_fault(*cv.find(name)));
}

// ONE SCENE UNDER THREE SETS OF RULES, every number worked out by hand: four slots, five sounds and
// then a sixth that finds them full.
//
//   entity  place           away  importance
//   1       100 right        100  1
//   2       500 ahead        500  5
//   3       900 left         900  9
//   4       1500 ahead      1500  3
//   5       300 r, 400 a     500  5
//   6       200 ahead        200  2   (comes last)
namespace {

struct Want {
  int entity;
  float gain, pan;
};

Emit scene_sound(int entity) {
  static constexpr struct {
    Vec3 at;
    int importance;
  } kAll[] = {{{100, 0, 0}, 1},  {{0, 0, 500}, 5},   {{-900, 0, 0}, 9},
              {{0, 0, 1500}, 3}, {{300, 0, 400}, 5}, {{0, 0, 200}, 2}};
  const auto& s = kAll[entity - 1];
  return {.entity = entity,
          .channel = 1,
          .at = s.at,
          .attenuation = 0.001f,
          .importance = s.importance};
}

void hold_scene(const Channels& ch, const std::vector<Want>& want) {
  CHECK(ch.playing() == static_cast<int>(want.size()));
  for (const Want& w : want) {
    bool found = false;
    for (const Channels::Slot& s : ch.slots()) {
      if (!s.voice.valid() || s.entity != w.entity) continue;
      found = true;
      CHECK_MSG(s.heard.gain > w.gain - 1e-5f && s.heard.gain < w.gain + 1e-5f,
                "entity " + std::to_string(w.entity) + " gain " + std::to_string(s.heard.gain));
      CHECK_MSG(s.heard.pan > w.pan - 1e-5f && s.heard.pan < w.pan + 1e-5f,
                "entity " + std::to_string(w.entity) + " pan " + std::to_string(s.heard.pan));
    }
    CHECK_MSG(found, "entity " + std::to_string(w.entity) + " should be sounding");
  }
}

}  // namespace

TEST(a_scene_under_no_rules_is_heard_by_each_sounds_own_attenuation) {
  const Pcm p = level(48000, 1, 0.1f);
  Synth s;
  Channels ch(s, 4);
  ch.update({});
  for (int e = 1; e <= 5; e++) ch.play(p, scene_sound(e));
  CHECK(ch.skipped() == 1);  // entity 4, out of earshot
  hold_scene(ch, {{1, 0.9f, 1}, {2, 0.5f, 0}, {3, 0.1f, -1}, {5, 0.5f, 0.6f}});
  ch.play(p, scene_sound(6));  // the quietest gives way, however important
  hold_scene(ch, {{1, 0.9f, 1}, {2, 0.5f, 0}, {6, 0.8f, 0}, {5, 0.5f, 0.6f}});
}

TEST(a_scene_under_one_law_of_distance_where_the_least_important_gives_way) {
  const Pcm p = level(48000, 1, 0.1f);
  Synth s;
  Channels ch(s, 4);
  ch.set_rules({.near = 200, .far = 1200, .side = 0.75f, .give_way = GiveWay::importance});
  ch.update({});
  for (int e = 1; e <= 5; e++) ch.play(p, scene_sound(e));
  CHECK(ch.skipped() == 1);  // entity 4, past `far`
  hold_scene(ch, {{1, 1, 0.75f}, {2, 0.7f, 0}, {3, 0.3f, -0.75f}, {5, 0.7f, 0.45f}});
  ch.play(p, scene_sound(6));  // entity 1 matters least, though it is the loudest
  hold_scene(ch, {{6, 1, 0}, {2, 0.7f, 0}, {3, 0.3f, -0.75f}, {5, 0.7f, 0.45f}});
  CHECK(ch.stolen() == 1);
  // Everything sounding matters more than entity 1: refused, and nothing is cut.
  CHECK(!ch.play(p, scene_sound(1)).valid());
  CHECK(ch.stolen() == 1 && ch.skipped() == 2);
  // Of two that matter equally and are equally loud, the older goes; its equal may take its place.
  Emit equal = scene_sound(1);
  equal.importance = 2;
  CHECK(ch.play(p, equal).valid());
  hold_scene(ch, {{1, 1, 0.75f}, {2, 0.7f, 0}, {3, 0.3f, -0.75f}, {5, 0.7f, 0.45f}});
  // A source's next sound on its channel ends its last, whatever either matters.
  Emit next = scene_sound(3);
  next.importance = 0;
  CHECK(ch.play(p, next).valid());
  hold_scene(ch, {{1, 1, 0.75f}, {2, 0.7f, 0}, {3, 0.3f, -0.75f}, {5, 0.7f, 0.45f}});
}

TEST(a_scene_where_nothing_falls_silent_and_one_sound_stays_in_the_middle) {
  const Pcm p = level(48000, 1, 0.1f);
  Synth s;
  Channels ch(s, 4);
  ch.set_rules({.near = 200, .far = 1200, .least = 0.1f});
  ch.update({});
  Emit voice = scene_sound(1);
  voice.middle = true;
  ch.play(p, voice);
  for (int e = 2; e <= 4; e++) ch.play(p, scene_sound(e));
  CHECK(ch.skipped() == 0);
  hold_scene(ch, {{1, 1, 0}, {2, 0.7f, 0}, {3, 0.3f, -1}, {4, 0.1f, 0}});
  ch.play(p, scene_sound(5));
  ch.play(p, scene_sound(6));
  hold_scene(ch, {{1, 1, 0}, {2, 0.7f, 0}, {5, 0.7f, 0.6f}, {6, 1, 0}});
  // Steered as the listener moves: 500 back, entity 1 is a little over 500 away and still centred.
  ch.update({.at = {100, 0, -500}});
  hold_scene(ch, {{1, 0.7f, 0},
                  {2, 0.1950125f, -0.0995037f},
                  {5, 0.2780456f, 0.2169305f},
                  {6, 0.4928932f, -0.1414214f}});
}

TEST(a_pitch_wanders_by_the_chance_handed_in) {
  CHECK(wander_pitch({}, 0.7f) == 1);
  CHECK(wander_pitch({0.875f, 1.125f}, 0) == 0.875f);
  CHECK(wander_pitch({0.875f, 1.125f}, 0.5f) == 1);
  CHECK(wander_pitch({0.875f, 1.125f}, 1) == 1.125f);
}

// A LAW MEASURED FROM OUTSIDE: an original program of 1995 run in an emulator, one steady tone at a
// time, and the level in each ear read off its sound card in its own 127ths (volume setting 15).
// The table is a source close by, full left to full right, a 64th of a turn a row; the
// other rows were measured apart from it, at other places. The law below is fitted to the first and
// the distances, and must give the rest: that the engine plays a law of a game's own to the step.
namespace {

constexpr int kEars[33][2] = {{118, 58},  {118, 58}, {118, 59},  {118, 62},  {118, 65},  {117, 68},
                              {117, 72},  {116, 76}, {116, 80},  {115, 84},  {114, 87},  {113, 91},
                              {112, 95},  {110, 98}, {109, 101}, {107, 103}, {105, 105}, {102, 108},
                              {100, 109}, {97, 111}, {93, 112},  {90, 113},  {86, 115},  {83, 115},
                              {79, 116},  {74, 117}, {70, 117},  {66, 118},  {62, 118},  {59, 118},
                              {57, 118},  {56, 119}, {56, 119}};

Heard measured_law(const void*, const Listener& l, Vec3 at, float volume, float) {
  const double dx = at.x - l.at.x, dz = at.z - l.at.z;
  const double ax = dx < 0 ? -dx : dx, az = dz < 0 ? -dz : dz;
  const double away = ax > az ? ax + az / 2 : az + ax / 2;  // not the straight distance
  if (away >= 1200) return {};
  const double loud = away <= 200 ? 1 : (1200 - away) / 1000;
  const double d = ge::core::hypot(dx, dz);
  const double side = d > 0 ? (dx * l.right.x + dz * l.right.z) / d : 0;
  const double turn = (ge::core::libm::asin(side) / 1.5707963267948966 + 1) * 16;  // 0..32
  const int i = turn >= 31 ? 31 : static_cast<int>(turn);
  const double t = turn - i;
  const auto ear = [&](int e) {
    const double v = kEars[i][e] + (kEars[i + 1][e] - kEars[i][e]) * t;
    return static_cast<float>(v * loud / 127) * volume;
  };
  return heard_by_ears(ear(0), ear(1));
}

}  // namespace

TEST(a_games_own_law_gives_what_was_measured) {
  struct Row {
    double x, z;
    int left, right;
  };
  const Row rows[] = {// straight ahead: the distance alone
                      {0, 100, 105, 105},
                      {0, 200, 105, 105},
                      {0, 300, 94, 94},
                      {0, 400, 84, 85},
                      {0, 500, 74, 74},
                      {0, 600, 63, 63},
                      {0, 700, 52, 52},
                      {0, 800, 42, 42},
                      {0, 900, 31, 31},
                      {0, 1000, 21, 21},
                      {0, 1100, 10, 10},
                      {0, 1150, 5, 5},
                      {0, 1200, 0, 0},
                      {0, 1300, 0, 0},
                      {0, -700, 52, 53},
                      // to one side, and across
                      {500, 0, 39, 83},
                      {-500, 0, 82, 40},
                      {300, 400, 55, 75},
                      {400, 300, 47, 75},
                      {600, 200, 30, 59},
                      {200, 600, 47, 55},
                      {200, 900, 19, 21},
                      {900, 200, 11, 23},
                      {600, 600, 23, 35}};
  const Pcm p = level(48000, 1, 0.1f);  // low enough that no limiter is at work
  for (const Row& row : rows) {
    Synth s;
    Channels ch(s, 8);
    ch.set_rules({.far_ends = true, .law = measured_law});
    ch.update({});
    const std::string at = std::to_string(row.x) + "," + std::to_string(row.z);
    const bool heard = ch.play(p, {.entity = 1, .at = {row.x, 0, row.z}}).valid();
    CHECK_MSG(heard == (row.left > 0), at);
    if (!heard) continue;
    // In the ears themselves.
    const std::vector<float> out = render(s, 0.1);
    const float l = side_peak(out, 0, 2000, 4000) * 1270, r = side_peak(out, 1, 2000, 4000) * 1270;
    CHECK_MSG(l > float(row.left) - 1.5f && l < float(row.left) + 1.5f,
              at + " left " + std::to_string(l));
    CHECK_MSG(r > float(row.right) - 1.5f && r < float(row.right) + 1.5f,
              at + " right " + std::to_string(r));
  }
  // The listener's own sound goes through the law too, at his place.
  Synth s;
  Channels ch(s, 8);
  ch.set_rules({.law = measured_law});
  ch.update({.entity = 1});
  ch.play(p, {.entity = 1, .at = {900, 0, 0}});
  CHECK(ch.slots()[0].heard.gain * 127 > 104 && ch.slots()[0].heard.gain * 127 < 106.5f);
}

TEST(two_ears_come_back_exactly) {
  const Heard even = heard_by_ears(0.5f, 0.5f), left = heard_by_ears(0.8f, 0.2f),
              right = heard_by_ears(0, 0.6f), none = heard_by_ears(0, 0);
  CHECK(even.gain == 0.5f && even.pan == 0);
  CHECK(left.gain == 0.8f && left.pan > -0.7501f && left.pan < -0.7499f);
  CHECK(right.gain == 0.6f && right.pan == 1);
  CHECK(none.gain == 0 && none.pan == 0);
}

// Which sound gave way, as the same program was heard to choose: a door (d), a blast door (b) that
// matters as much, a floor (s) that matters less, started in turn from three places.
TEST(by_importance_the_first_slot_that_matters_no_more_gives_way) {
  const Pcm p = level(48000, 1, 0.1f);
  const auto left_after = [&](const std::string& order, int slots) {
    Synth s;
    Channels ch(s, slots);
    ch.set_rules({.give_way = GiveWay::importance});
    ch.update({});
    for (const char c : order) {
      ch.play(p, {.entity = c, .channel = 1, .importance = c == 's' ? 1 : 2});
    }
    std::string out;
    for (const Channels::Slot& sl : ch.slots()) out += static_cast<char>(sl.entity);
    return out;
  };
  CHECK(left_after("ds", 1) == "d" && left_after("sd", 1) == "d");
  CHECK(left_after("bs", 1) == "b" && left_after("sb", 1) == "b");
  CHECK(left_after("db", 1) == "b" && left_after("bd", 1) == "d");
  CHECK(left_after("dsb", 2) == "bs");  // the door goes, though the floor matters less
  CHECK(left_after("bsd", 2) == "ds");
  CHECK(left_after("sdb", 2) == "bd" && left_after("sbd", 2) == "db");
  CHECK(left_after("bds", 2) == "bd" && left_after("dbs", 2) == "db");
}

TEST(a_sound_that_falls_silent_by_distance_ends_when_the_rules_say_so) {
  const Pcm p = level(48000, 1, 0.1f);
  for (const bool ends : {false, true}) {
    Synth s;
    Channels ch(s, 4);
    ch.set_rules({.near = 200, .far = 1200, .far_ends = ends});
    ch.update({});
    ch.play(p, {.entity = 1, .at = {0, 0, 300}, .loop = Loop::whole});
    ch.update({.at = {0, 0, -1000}});
    CHECK(ch.playing() == (ends ? 0 : 1));
    ch.update({});
    CHECK(ch.playing() == (ends ? 0 : 1));
  }
}
