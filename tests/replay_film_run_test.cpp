// A recording filmed (engine/replay/film_run.hpp) through fake hooks: frames eight a second, a GIF
// and an uncompressed video kept in memory, the end, the clip's length, a highlight's window, the
// sound started on its sample, and the refusals.
//
// ge:summary Tests: a recording filmed through fake hooks, GIF and video, clip, highlight, sound
// ge:keywords test replay film video gif highlight sound hooks
// ge:skill replay testing
// ge:test tests/replay_film_run_test.cpp
#include <vector>

#include "audio/synth.hpp"
#include "check.hpp"
#include "replay/film_run.hpp"

namespace gr = ge::replay;

namespace {

// A recording of `count` frames, an eighth of a second apart, with a new level at `level_at`.
struct FakeRecording {
  int count{20};
  int level_at{-1};
  int next{0};
  std::vector<double> lasting_steps;
  std::vector<double> sound_steps;
  std::vector<gr::FilmPicture> drawn;

  gr::FilmHooks hooks() {
    gr::FilmHooks h;
    h.read = [this] {
      gr::FrameRead r;
      if (next >= count) {
        r.outcome = gr::FrameOutcome::ended;
        return r;
      }
      r.outcome = next == level_at ? gr::FrameOutcome::new_level : gr::FrameOutcome::frame;
      r.own_s = 0.125 * next++;
      return r;
    };
    h.draw = [this](const gr::FilmPicture& at, ge::lab::Picture& p, std::string&) {
      drawn.push_back(at);
      p.rgba[0] = static_cast<uint8_t>(at.index);
      return true;
    };
    h.lasting = [this](double step) { lasting_steps.push_back(step); };
    h.sounds = [this](const gr::FrameSounds& s, gr::SoundTally& t) {
      sound_steps.push_back(s.step_s);
      ++t.started;
    };
    return h;
  }
};

gr::FilmOptions small(double rate) {
  gr::FilmOptions o;
  o.shape = {32, 16, rate};
  return o;
}

}  // namespace

TEST(a_gif_takes_a_picture_each_eighth_until_the_recording_ends) {
  FakeRecording rec;
  gr::FilmOptions o = small(8);
  o.gif = true;
  o.gif_columns = 16;
  gr::FilmReport report;
  std::string error;
  std::vector<uint8_t> bytes;
  CHECK_MSG(gr::film_recording(o, rec.hooks(), nullptr, report, error, &bytes), error.c_str());
  CHECK(report.pictures == 20);  // the timeline ends at 2.375 s: picture 20 at 2.5 is never reached
  CHECK(report.frames_read == 20);
  CHECK(report.container == "gif" && report.codec == "gif");
  CHECK(bytes.size() > 6 && bytes[0] == 'G' && bytes[1] == 'I' && bytes[2] == 'F');
  CHECK(rec.sound_steps.empty());  // a GIF has no sound
  CHECK(rec.drawn[3].lead_s < 1e-9 && rec.drawn[3].step_s == 0.125);
}

TEST(the_clips_length_stops_the_film) {
  FakeRecording rec;
  gr::FilmOptions o = small(8);
  o.gif = true;
  o.gif_columns = 16;
  o.clip.from_s = 0.5;
  o.clip.most_s = 0.5;
  gr::FilmReport report;
  std::string error;
  CHECK(gr::film_recording(o, rec.hooks(), nullptr, report, error));
  CHECK(report.pictures == 4);
  CHECK(report.clip_from_s == 0.5 && report.clip_to_s == 1.0);
  CHECK(rec.drawn.front().at_s == 0.5);
}

TEST(a_new_level_is_counted_and_costs_no_time) {
  FakeRecording rec;
  rec.level_at = 5;
  gr::FilmOptions o = small(8);
  o.gif = true;
  o.gif_columns = 16;
  gr::FilmReport report;
  std::string error;
  CHECK(gr::film_recording(o, rec.hooks(), nullptr, report, error));
  CHECK(report.levels == 1);
  CHECK(report.pictures == 19);  // one eighth lost where the level started
}

TEST(a_start_past_the_end_leaves_a_gif_with_nothing) {
  FakeRecording rec;
  gr::FilmOptions o = small(8);
  o.gif = true;
  o.gif_columns = 16;
  o.clip.from_s = 30;
  gr::FilmReport report;
  std::string error;
  CHECK(!gr::film_recording(o, rec.hooks(), nullptr, report, error));
  CHECK(error.find("from 30 s") != std::string::npos);
}

TEST(a_highlights_window_becomes_the_clip) {
  FakeRecording rec;
  gr::FilmOptions o = small(8);
  o.gif = true;
  o.gif_columns = 16;
  o.clip.highlight = 2;
  gr::FilmHooks h = rec.hooks();
  h.highlights = [] {
    std::vector<gr::Highlight> list(2);
    list[1].from_s = 1.0;
    list[1].to_s = 1.3;
    list[1].text = "double kill";
    return list;
  };
  gr::FilmReport report;
  std::string error;
  CHECK_MSG(gr::film_recording(o, h, nullptr, report, error), error.c_str());
  CHECK(report.pictures == 3);
  CHECK(report.highlight_words == "double kill");
  o.clip.highlight = 3;
  h.highlights_whose = "Ranger";
  FakeRecording again;
  gr::FilmHooks h2 = again.hooks();
  h2.highlights = h.highlights;
  h2.highlights_whose = "Ranger";
  CHECK(!gr::film_recording(o, h2, nullptr, report, error));
  CHECK(error.find("has 2 for Ranger") != std::string::npos);
}

TEST(a_video_in_memory_starts_sounds_only_from_the_clip_on) {
  FakeRecording rec;
  gr::FilmOptions o = small(8);
  o.out.codec = "";  // uncompressed
  o.clip.from_s = 1.0;
  ge::audio::Synth synth;
  gr::FilmReport report;
  std::string error;
  std::vector<uint8_t> bytes;
  CHECK_MSG(gr::film_recording(o, rec.hooks(), &synth, report, error, &bytes), error.c_str());
  CHECK(report.pictures == 12);
  CHECK(rec.lasting_steps.size() == 20);  // every frame keeps the loops going
  CHECK(rec.sound_steps.size() == 12);    // frames at 1.0 s and on
  CHECK(report.sound.started == 12);
  CHECK(!bytes.empty() && report.bytes == static_cast<int64_t>(bytes.size()));
  CHECK(report.codec == "V_UNCOMPRESSED");
}

TEST(a_film_without_a_reader_or_with_a_bad_size_is_refused) {
  gr::FilmHooks none;
  gr::FilmReport report;
  std::string error;
  CHECK(!gr::film_recording(small(8), none, nullptr, report, error));
  FakeRecording rec;
  gr::FilmOptions o = small(8);
  o.shape.width = 31;
  CHECK(!gr::film_recording(o, rec.hooks(), nullptr, report, error));
  CHECK(error.find("31x16") != std::string::npos);
}
