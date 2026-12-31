// A film saved as a video (engine/movie/film.hpp).
//
// ge:summary Tests: a film saved to upload and for an editor: pictures, sound, sizes, words beside
// ge:keywords test movie save-film mp4 mov srt edit-list sizes
// ge:skill movie replay testing
// ge:test tests/movie_film_test.cpp
#include <algorithm>
#include <cmath>
#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

#include "audio/wav.hpp"
#include "capture/mp4_read.hpp"
#include "check.hpp"
#include "movie/film.hpp"
#include "movie/practice.hpp"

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
    "  cut to c\n  r says \"Hello there.\" voice rook-01.wav\n";

mv::FilmHooks hooks(std::vector<double>* drawn = nullptr) {
  mv::FilmHooks h;
  h.draw = [drawn](const mv::Moment& m, ge::lab::Picture& p, std::string&) {
    if (drawn) drawn->push_back(m.t);
    std::ranges::fill(p.rgba, uint8_t(60));
    return true;
  };
  h.read = [](const std::string& name, std::vector<uint8_t>& out) {
    if (name == "rook-01.wav") out = tone(1.3, 0.5f);
    return !out.empty();
  };
  return h;
}

bool has(const std::vector<uint8_t>& b, std::string_view word) {
  return std::ranges::search(b, word).begin() != b.end();
}

}  // namespace

TEST(sizes_as_people_say_them) {
  mv::FilmOptions o;
  CHECK(mv::read_film_size("4k60", o) && o.width == 3840 && o.height == 2160 && o.fps == 60);
  CHECK(mv::read_film_size("720p", o) && o.width == 1280 && o.height == 720 && o.fps == 60);
  CHECK(mv::read_film_size("1080p30", o) && o.fps == 30);
  CHECK(mv::read_film_size("2560x1440@24", o) && o.width == 2560 && o.fps == 24);
  for (const char* bad : {"big", "5k", "1080", "1080p0", "0x40", "1920x1080p", "2:05"})
    CHECK(!mv::read_film_size(bad, o));
}

TEST(for_an_editor_with_its_words_beside) {
  mv::Plan p;
  CHECK(planned(kFilm, p));
  const std::filesystem::path at = std::filesystem::temp_directory_path() / "ge_movie_film_test";
  std::filesystem::remove_all(at);
  std::filesystem::create_directories(at);
  mv::FilmOptions o;
  o.kind = mv::FilmKind::editor;
  o.file = (at / "x.mov").string();
  o.width = 64, o.height = 36, o.fps = 30, o.to = 1;
  std::vector<double> drawn;
  mv::SaveFilm film;
  std::string error;
  CHECK(film.open(p, o, hooks(&drawn), error));
  CHECK(film.frames() == 30 && film.missing().empty());
  while (!film.finished()) CHECK(film.next(error));
  CHECK(film.close(error));
  CHECK(drawn.size() == 30 && drawn[29] == 29.0 / 30);  // every picture, none twice
  CHECK(film.words_file().ends_with("x.srt") && std::filesystem::exists(at / "x.srt"));
  CHECK(int64_t(std::filesystem::file_size(at / "x.mov")) <= film.expected_bytes() + 20000);
  std::filesystem::remove_all(at);
}

TEST(to_upload_in_one_file) {
  mv::Plan p;
  CHECK(planned(kFilm, p));
  mv::FilmOptions o;
  o.width = 160, o.height = 90, o.fps = 30, o.to = 0.5;
  mv::SaveFilm film;
  std::string error;
  if (!film.open(p, o, hooks(), error)) {
    ge::test::skip("this build has no video encoder: " + error);
    return;
  }
  while (!film.finished()) CHECK(film.next(error));
  CHECK(film.close(error));
  std::string why;
  const auto read = ge::capture::read_mp4(film.memory(), why);
  CHECK_MSG(read && read->tracks.size() == 2, why);
  if (!read) return;
  const ge::capture::Mp4File& file = *read;
  CHECK(file.index_at < file.data_at && file.fragments.empty());  // a phone's player asks for it
  int pictures = 0;
  double sound = 0;
  for (const ge::capture::Mp4Sample& s : file.samples)
    s.track == 1 ? void(pictures++) : void(sound += double(s.duration) / 48000);
  CHECK(pictures == 15 && std::abs(sound - 0.5) < 0.1);
  CHECK(film.plays_anywhere() ==
        (file.tracks[0].entry == "avc1" && file.tracks[1].entry == "mp4a"));
  CHECK(!has(film.memory(), "elst"));  // a video site refuses edit lists
}

TEST(a_film_the_disk_has_no_room_for) {
  mv::Plan p;
  CHECK(planned("map hall\ncamera c at 9 9 9\nscene \"s\"\n  cut to c\n  wait 360000\n", p));
  mv::FilmOptions o;
  o.kind = mv::FilmKind::editor;
  o.file = (std::filesystem::temp_directory_path() / "ge_no_room.mov").string();
  o.width = 7680, o.height = 4320;
  mv::SaveFilm film;
  std::string error;
  CHECK(!film.open(p, o, hooks(), error));
  CHECK(error.find("GB free") != error.npos);
  CHECK(!std::filesystem::exists(o.file));
}
