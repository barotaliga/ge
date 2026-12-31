// Tests: music a game directs itself (client/sound/directed_music.hpp): a WAV out of the game's
// files heard on the music's bus at the loudness asked, its end told once when it does not go
// round, the same file begun again by the count, a file the files lack over at once, the player's
// own music over it with the end kept back, let go in a frame nobody asks, and the first screen
// that directs asked with the end.
//
// ge:summary Tests: directed music's restarts, loudness, end, missing file, cover and release
// ge:keywords test directed-music music-ask ended restart cover release
// ge:skill audio testing
#include <chrono>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <string>
#include <thread>
#include <vector>

#include "audio/music_console.hpp"
#include "audio/synth.hpp"
#include "check.hpp"
#include "shooters_edge/client/module/client_module.hpp"
#include "shooters_edge/client/module/game_screen.hpp"
#include "shooters_edge/client/sound/directed_music.hpp"
#include "temp_dir.hpp"

namespace {

namespace fs = std::filesystem;
namespace au = ge::audio;
namespace cl = shooters_edge::client;

// `seconds` of a steady level as a mono 16-bit WAV at 22050 Hz.
void write_wav(const fs::path& p, double seconds, int16_t level) {
  const uint32_t frames = uint32_t(seconds * 22050);
  std::string b;
  const auto le = [&](uint32_t v, int bytes) {
    for (int i = 0; i < bytes; ++i) b += char(uint8_t(v >> (8 * i)));
  };
  b += "RIFF", le(36 + frames * 2, 4), b += "WAVEfmt ", le(16, 4);
  le(1, 2), le(1, 2), le(22050, 4), le(44100, 4), le(2, 2), le(16, 2);
  b += "data", le(frames * 2, 4);
  for (uint32_t i = 0; i < frames; ++i) le(uint16_t(level), 2);
  fs::create_directories(p.parent_path());
  std::ofstream(p, std::ios::binary) << b;
}

struct Stage {
  cl::SearchPath files;  // outlives `music`
  au::Synth synth;
  cl::DirectedMusic music;

  Stage() {
    const fs::path root = fs::temp_directory_path() / "ge_se_directed_music";
    ge::test::clear_dir(root);
    write_wav(root / "base/music/short.wav", 0.25, 16000);
    write_wav(root / "base/music/long.wav", 20, 16000);
    std::string error;
    CHECK_MSG(cl::open_game_dir(root.string(), "base", files, error), error);
  }
  // One frame of the window: what was asked last played, then `a` asked. The end, when told.
  bool step(const cl::MusicAsk& a, bool covered = false) {
    music.frame(synth, covered);
    const bool ended = music.take_ended();
    music.ask(a, files);
    return ended;
  }
  // Frames until the file asked for sounds or is over (its read is a worker's).
  bool until_heard(const cl::MusicAsk& a) {
    for (int i = 0; i < 2000 && !music.sounding(); ++i) {
      if (step(a)) return false;
      std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    return music.sounding();
  }
  // The loudest sample of the next `seconds`.
  float peak(double seconds) {
    std::vector<float> out(size_t(seconds * au::kRate) * 2);
    synth.render(out.data(), int(out.size() / 2));
    float most = 0;
    for (const float v : out) most = std::max(most, std::fabs(v));
    return most;
  }
};

TEST(a_file_that_does_not_go_round_tells_its_end_once_and_begins_again_by_the_count) {
  Stage s;
  cl::MusicAsk a{.file = "music/short.wav", .starts = 1};
  CHECK(s.until_heard(a));
  CHECK(s.peak(0.1) > 0.1f);
  CHECK(!s.step(a));
  s.peak(1);
  int told = 0;
  for (int i = 0; i < 5; ++i) told += s.step(a);
  CHECK(told == 1 && !s.music.sounding());
  a.starts = 2;
  s.step(a);
  CHECK(!s.step(a) && s.music.sounding());  // from its start, off the samples kept
  CHECK(s.peak(0.1) > 0.1f);
  s.peak(1);
  s.step(a);
  a.loop = true;  // over, and now to go round
  s.step(a), s.step(a);
  s.peak(2);
  CHECK(!s.step(a) && s.music.sounding() && s.peak(0.2) > 0.1f);
}

TEST(its_loudness_is_steered_and_silence_is_an_empty_name) {
  Stage s;
  cl::MusicAsk a{.file = "music/long.wav", .loop = true};
  CHECK(s.until_heard(a));
  s.peak(0.5);
  const float full = s.peak(0.2);
  a.music = 0.5f, a.sounds = 0.25f;
  s.step(a), s.step(a);
  s.peak(1);
  const float half = s.peak(0.2);
  CHECK_MSG(std::fabs(half / full - 0.5f) < 0.05f, std::to_string(half / full));
  CHECK(s.music.sounds() == 0.25f);
  s.step({}), s.step({});
  s.peak(2);
  CHECK(!s.music.sounding() && s.peak(0.2) < 0.001f && s.music.directing());
}

TEST(a_file_the_packs_lack_is_over_at_once) {
  Stage s;
  for (const char* name : {"music/none.wav", "music/none", "music/none.xyz"}) {
    const cl::MusicAsk a{.file = name, .loop = true};
    int told = 0;
    for (int i = 0; i < 200; ++i) {
      told += s.step(a);
      std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    CHECK_MSG(told == 1 && !s.music.sounding(), name);
  }
}

TEST(the_players_own_music_covers_it_and_a_frame_unasked_lets_go) {
  Stage s;
  const cl::MusicAsk a{.file = "music/short.wav", .sounds = 0.5f};
  CHECK(s.until_heard(a));
  s.peak(0.1);
  CHECK(!s.step(a, true) && !s.music.sounding());
  s.peak(2);  // long past its length: it stands at its place
  CHECK(!s.step(a, true) && !s.step(a) && s.music.sounding());
  CHECK(s.peak(0.05) > 0.1f);
  // Not asked for a frame: silent, the sounds as loud as they were, the next ask from its start.
  s.music.frame(s.synth, false);
  s.music.frame(s.synth, false);
  CHECK(!s.music.directing() && !s.music.sounding() && s.music.sounds() == 1.0f);
  CHECK(!s.music.take_ended());
  CHECK(s.until_heard(a));
  s.music.forget();
  CHECK(!s.music.directing());
}

struct Director : cl::GameScreen {
  using GameScreen::GameScreen;
  bool directs = false;
  int ends = 0;
  bool direct_music(const cl::MusicHear& hear, cl::MusicAsk& ask) override {
    if (!directs) return false;
    ends += hear.ended;
    ask.file = "music/none.wav";
    return true;
  }
};

TEST(the_first_screen_that_directs_is_asked_and_the_levels_track_put_away) {
  Stage s;
  const cl::ClientModule module{.id = "x"};
  cl::GameScreens screens;
  for (int i = 0; i < 2; ++i) screens.push_back(std::make_unique<Director>(module));
  Director& second = static_cast<Director&>(*screens[1]);
  au::MusicConsole level;
  level.named = "level track";
  CHECK(!cl::direct_music(s.music, level, screens, {}, s.files));
  CHECK(level.named == "level track" && !s.music.directing());
  second.directs = true;
  for (int i = 0; i < 500 && second.ends == 0; ++i) {
    cl::directed_music_frame(s.music, level, s.synth);
    CHECK(cl::direct_music(s.music, level, screens, {}, s.files));
    std::this_thread::sleep_for(std::chrono::milliseconds(1));
  }
  CHECK(second.ends == 1 && level.named.empty());
}

}  // namespace
