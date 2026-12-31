// A film's own sounds (engine/movie/soundtrack.hpp).
//
// ge:summary Tests: a film's sounds begun, joined mid-way, lowered under speech, a stem each
// ge:keywords test movie soundtrack stems duck voice music seek
// ge:skill movie audio testing
// ge:test tests/movie_soundtrack_test.cpp
#include <cmath>
#include <string>
#include <string_view>
#include <vector>

#include "audio/wav.hpp"
#include "check.hpp"
#include "movie/moment.hpp"
#include "movie/practice.hpp"
#include "movie/soundtrack.hpp"

namespace mv = ge::movie;

namespace {

bool planned(std::string_view text, mv::Plan& plan, std::string* says = nullptr) {
  mv::Script script;
  std::vector<mv::Problem> problems;
  const bool ok = mv::read_script(text, script, problems) &&
                  mv::make_plan(script, mv::practice_stage(), plan, problems);
  if (says) *says = mv::problem_text(problems);
  return ok;
}

std::vector<uint8_t> tone(double seconds, float level) {
  std::vector<float> s(size_t(seconds * 48000));
  for (size_t i = 0; i < s.size(); i++) s[i] = (i / 50) % 2 ? level : -level;
  return ge::audio::wav_bytes(s, 1, 48000);
}

constexpr const char* kFilm =
    "map hall\nactor r figure guard at 100 200 0\ncamera c at 100 100 50 looks at r\nscene \"s\"\n"
    "  cut to c\n  music theme.wav\n  wait 1\n  r says \"Hello there.\" voice rook-01.wav\n"
    "  wait 2\n";

bool files(const std::string& name, std::vector<uint8_t>& out) {
  if (name == "theme.wav") out = tone(0.5, 0.4f);  // shorter than the film: it goes round
  if (name == "rook-01.wav") out = tone(1.3, 0.8f);
  return !out.empty();
}

struct Heard {
  double voices = 0, music = 0;
};

// The loudness of `seconds` from `from`, played in pictures.
Heard listen(mv::Soundtrack& track, const mv::Plan& p, ge::audio::Synth& voices,
             ge::audio::Synth& effects, ge::audio::Synth& music, double from, double seconds) {
  Heard h;
  int n = 0;
  std::vector<float> v(1600), m(1600), e(1600);
  for (; n < std::lround(seconds * 60); n++) {
    const double t = from + n / 60.0;
    track.play(mv::moment_at(p, t), t, t + 1.0 / 60, {&voices, &effects, &music});
    voices.render(v.data(), 800), music.render(m.data(), 800), effects.render(e.data(), 800);
    for (size_t i = 0; i < v.size(); i++)
      h.voices += double(v[i]) * double(v[i]), h.music += double(m[i]) * double(m[i]);
  }
  h.voices = std::sqrt(h.voices / (n * 1600.0));
  h.music = std::sqrt(h.music / (n * 1600.0));
  return h;
}

}  // namespace

TEST(each_kind_on_its_own_stem_and_music_under_words) {
  mv::Plan p;
  CHECK(planned(kFilm, p));
  mv::Soundtrack track(p, files);
  CHECK(track.missing().empty());
  ge::audio::Synth v(1), e(2), m(3);
  const Heard before = listen(track, p, v, e, m, 0, 0.6);
  CHECK(before.voices < 1e-4 && before.music > 0.05);
  listen(track, p, v, e, m, 0.6, 0.8);
  const Heard under = listen(track, p, v, e, m, 1.4, 0.5);
  CHECK(under.voices > 0.05);
  CHECK(under.music < before.music * 0.6 && under.music > before.music * 0.2);
  track.silence({&v, &e, &m});
  const Heard after = listen(track, p, v, e, m, 3.2, 0.3);  // and picked up again
  CHECK(after.music > under.music);
}

TEST(joined_in_the_middle_of_a_line) {
  mv::Plan p;
  CHECK(planned(kFilm, p));
  mv::Soundtrack track(p, files);
  ge::audio::Synth v(1), e(2), m(3);
  CHECK(listen(track, p, v, e, m, 1.6, 0.3).voices > 0.05);
  CHECK(listen(track, p, v, e, m, 0.1, 0.3).voices < 0.05);  // back before it: let go
}

TEST(a_missing_sound_is_named_by_its_line) {
  mv::Plan p;
  CHECK(planned(kFilm, p));
  mv::Soundtrack track(p, [](const std::string&, std::vector<uint8_t>&) { return false; });
  CHECK(track.missing().size() == 2);
  CHECK(track.missing()[0].starts_with("line 6: theme.wav"));
}

TEST(a_mouth_moves_by_the_loudness) {
  mv::SoundFile f;
  std::string error;
  CHECK(mv::read_sound(tone(1, 0.5f), "x.wav", f, error));
  const mv::Loudness l = mv::loudness_of(f);
  CHECK(l.levels.size() == 30 && l.levels[3] > 0.9f);
  CHECK(!mv::read_sound({1, 2, 3}, "bad.wav", f, error) && !error.empty());
}
