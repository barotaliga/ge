// Music (engine/audio/music.hpp): a stereo FLAC track decoded as it plays plays its left
// channel on the left and its right on the right at the music level; paused, it is silent and
// plays on from where it stopped; stopped, it fades out; a file that is not there is reported.
//
// ge:summary Tests the music player: stereo placement, pause and resume in place, stop, errors
// ge:keywords test music player flac stereo pause resume stop fade error
// ge:skill audio testing
#include <algorithm>
#include <chrono>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <string>
#include <thread>
#include <tuple>
#include <utility>
#include <vector>

#include "audio/flac.hpp"
#include "audio/music.hpp"
#include "audio/music_console.hpp"
#include "audio/synth.hpp"
#include "check.hpp"
#include "console/console.hpp"

namespace audio = ge::audio;
namespace fs = std::filesystem;

namespace {

// Left 4000 for the first half second and 12000 after; right always -6000; at 48 kHz.
std::string write_track() {
  std::vector<int32_t> s;
  for (int i = 0; i < 96000; i++) {
    s.push_back(i < 24000 ? 4000 : 12000);
    s.push_back(-6000);
  }
  const fs::path p = fs::temp_directory_path() / "ge_music_test.flac";
  const std::vector<uint8_t> b = audio::flac_encode(s, 2, 48000, 16);
  std::ofstream(p, std::ios::binary)
      .write(reinterpret_cast<const char*>(b.data()), static_cast<std::streamsize>(b.size()));
  return p.string();
}

void until_sounding(audio::MusicPlayer& m, audio::Synth& synth) {
  for (int i = 0; i < 400 && !m.sounding(); i++) {
    m.frame(synth);
    if (!m.sounding()) std::this_thread::sleep_for(std::chrono::milliseconds(5));
  }
  CHECK(m.sounding());
}

// The last frame of `frames` rendered: left and right.
std::pair<float, float> render(audio::Synth& synth, int frames, audio::MusicPlayer* m = nullptr) {
  std::vector<float> out(static_cast<size_t>(frames) * 2);
  for (int at = 0; at < frames; at += 480) {
    if (m) m->frame(synth);
    synth.render(out.data() + static_cast<ptrdiff_t>(at) * 2, std::min(480, frames - at));
  }
  return {out[out.size() - 2], out[out.size() - 1]};
}

bool near(float a, float b) { return std::fabs(a - b) < 0.004f; }

}  // namespace

TEST(music_plays_left_and_right_pauses_in_place_and_stops) {
  const std::string path = write_track();
  audio::Synth synth;
  audio::MusicPlayer m;
  m.play(path, false);
  until_sounding(m, synth);
  const float lo = 4000.0f / 32768 * audio::kMusicLevel, hi = 12000.0f / 32768 * audio::kMusicLevel;
  const float right = -6000.0f / 32768 * audio::kMusicLevel;
  auto [l, r] = render(synth, 12000, &m);
  CHECK_MSG(near(l, lo) && near(r, right), std::to_string(l) + " " + std::to_string(r));

  m.pause();
  m.frame(synth);
  std::tie(l, r) = render(synth, 9600, &m);
  CHECK(near(l, 0) && near(r, 0));
  m.resume();
  m.frame(synth);
  std::tie(l, r) = render(synth, 4800, &m);  // 16800 frames in: still the first half
  CHECK_MSG(near(l, lo), std::to_string(l));
  std::tie(l, r) = render(synth, 9600, &m);  // 26400: the second
  CHECK_MSG(near(l, hi), std::to_string(l));

  m.gain(0.5f);
  m.frame(synth);
  std::tie(l, r) = render(synth, 14400, &m);
  CHECK_MSG(near(l, hi * 0.5f), std::to_string(l));

  m.play(path, false);  // asked again while it plays: it carries on
  m.frame(synth);
  CHECK(m.sounding());
  m.stop();
  m.frame(synth);
  CHECK(!m.sounding() && m.playing().empty());
  std::tie(l, r) = render(synth, 48000, &m);
  CHECK_MSG(near(l, 0) && near(r, 0), std::to_string(l) + " " + std::to_string(r));
  m.frame(synth);  // nothing reads the track any more: freed

  m.play((fs::temp_directory_path() / "ge_music_test_missing.flac").string(), true);
  for (int i = 0; i < 400 && m.playing().size(); i++) {
    m.frame(synth);
    std::this_thread::sleep_for(std::chrono::milliseconds(2));
  }
  CHECK(m.take_error().find("could not be opened") != std::string::npos);
}

// The player asked for more than it plays at once: a pause and a resume with no frame between, or
// while the file decodes; the level's sounds taking every voice; and a track played once by hand
// asked for again to loop.
TEST(music_is_one_pair_of_voices_whatever_is_asked_and_is_never_stolen) {
  const std::string path = write_track();
  audio::Synth synth;
  audio::MusicPlayer m;
  const float lo = 4000.0f / 32768 * audio::kMusicLevel;
  m.play(path, false);
  m.pause();
  until_sounding(m, synth);  // decoded while paused: ready, and silent
  render(synth, 4800, &m);
  CHECK(render(synth, 480, &m).first == 0.0f);
  m.frame(synth);
  render(synth, 48000, &m);
  m.resume();
  m.frame(synth);
  auto [l, r] = render(synth, 9600, &m);  // from its start, not from where the clock was
  CHECK_MSG(near(l, lo), std::to_string(l));
  m.pause();
  m.resume();
  m.frame(synth);
  std::tie(l, r) = render(synth, 4800, &m);
  CHECK_MSG(near(l, lo), std::to_string(l));

  m.gain(0.1f);  // far quieter than what is played over it
  m.frame(synth);
  audio::Pcm silent;
  silent.rate = 48000;
  silent.samples.assign(480000, 0.0f);
  for (int i = 0; i < 2 * audio::kMaxSamples; i++) synth.sample(silent, {});
  std::tie(l, r) = render(synth, 4800, &m);
  CHECK_MSG(l > 0.004f && l < 0.03f, std::to_string(l));
  synth.sample_stop_all(0.01f, m.bus());

  m.gain(1);
  m.play(path, true);  // the same file, to loop now
  m.frame(synth);
  render(synth, 96000, &m);  // past its end
  m.frame(synth);
  std::tie(l, r) = render(synth, 4800, &m);
  CHECK_MSG(std::fabs(l) > 0.05f && m.sounding(), std::to_string(l));
  m.stop();
  m.frame(synth);
  render(synth, 48000, &m);
  m.frame(synth);
}

// A mono file on both sides; one whose tags name a loop plays its opening once and then the rest
// round and round, with no gap where it goes round; the bytes in hand, as an archive's are.
TEST(music_goes_round_where_its_file_says) {
  std::vector<int32_t> s(2400, 9000);  // the opening
  s.insert(s.end(), 2400, 3000);       // what repeats
  s.insert(s.end(), 2400, -9000);      // never heard
  ge::core::FileBytes bytes(
      audio::flac_encode(s, 1, 48000, 16, {{"LOOPSTART", "2400"}, {"LOOPLENGTH", "2400"}}));
  audio::Synth synth;
  audio::MusicPlayer m;
  m.play("theme", std::move(bytes), true);
  until_sounding(m, synth);
  std::vector<float> out(size_t{48000} * 2);
  for (size_t at = 0; at < 48000; at += 480) {
    m.frame(synth);
    synth.render(out.data() + at * 2, 480);
  }
  const float level = audio::kMusicLevel / 32768;
  CHECK(near(out[2000], 9000 * level) && near(out[2001], 9000 * level));
  for (size_t i = 2500; i < 48000; i++)
    if (!near(out[i * 2], 3000 * level)) {
      CHECK_MSG(false, std::to_string(i) + ": " + std::to_string(out[i * 2]));
      break;
    }
  m.stop();
  m.frame(synth);
}

// A track played to its end is over, whatever the format and its rate.
TEST(music_in_every_format_plays_to_its_end) {
  for (const char* name : {"two_tones.ogg", "two_tones.mp3"}) {
    audio::Synth synth;
    audio::MusicPlayer m;
    m.play(ge::test::root_path(("tests/golden/sound_files/" + std::string(name)).c_str()), false);
    until_sounding(m, synth);
    std::vector<float> out(960);
    double l = 0, r = 0;
    int frames = 0;
    while (m.sounding() && frames < 96000) {
      m.frame(synth);
      synth.render(out.data(), 480);
      frames += 480;
      for (size_t i = 0; i < 960; i += 2) l += out[i] * out[i], r += out[i + 1] * out[i + 1];
    }
    CHECK_MSG(frames >= 24000 && frames < 26000, name + std::to_string(frames));
    CHECK_MSG(l > 3.5 * r && l < 4.5 * r, name);  // the left twice as high as the right
  }
}

TEST(the_music_switch_off_stops_the_track_and_on_plays_it_again) {
  // `enabled` (cd on|off, a game's own switch bound to it) followed by music_frame.
  const std::string path = write_track();
  audio::Synth synth;
  ge::console::Console con;
  audio::MusicConsole m;
  audio::add_music_commands(con, m);
  m.track_of = [&path](int track) { return track == 3 ? path : std::string{}; };
  audio::play_level_music(m, 3);
  audio::music_frame(m, synth, con);
  CHECK(m.track == 3 && !m.player.playing().empty());
  m.enabled = false;  // switched off: stopped, the track kept
  audio::music_frame(m, synth, con);
  CHECK(m.player.playing().empty() && m.track == 3);
  audio::play_level_music(m, 3);  // a level starting while off: nothing
  CHECK(m.player.playing().empty());
  m.enabled = true;  // on again: the same track
  audio::music_frame(m, synth, con);
  CHECK(!m.player.playing().empty());
  m.player.stop();
  audio::music_frame(m, synth, con);
}

TEST(shuffled_music_plays_the_games_tracks_and_the_menu_has_its_own) {
  const std::string path = write_track();
  audio::MusicConsole m;
  m.track_of = [&path](int track) { return track == 2 || track == 5 ? path : std::string{}; };
  m.shuffle = true;  // a level's own track 9 is passed over for one the game has
  audio::play_level_music(m, 9);
  CHECK(m.track == 2 || m.track == 5);
  CHECK(!m.player.playing().empty() && !m.player.loops());  // once through, then the next
  m.player.stop();
  m.shuffle = false;
  m.menu_track = 5;  // no game running: the menu's track, started once
  audio::play_menu_music(m);
  CHECK(m.track == 5 && m.player.loops());
  audio::play_level_music(m, 2);
  CHECK(m.track == 2);
  audio::play_menu_music(m);  // back at the menu: its track again
  CHECK(m.track == 5);
  m.player.stop();
  m.track = 0;
  audio::play_menu_music(m);  // asked already: the music left as it is
  CHECK(m.track == 0);
}

// `music` (Quake II's `ogg`): a track played by hand once through, then the level's again; info,
// pause and toggle, next, stop and the refusals.
TEST(the_music_command_plays_a_track_by_hand_then_the_levels_again) {
  const std::string path = write_track();
  audio::Synth synth;
  ge::console::Console con;
  audio::MusicConsole m;
  audio::add_music_commands(con, m);
  m.track_of = [&path](int track) { return track == 3 || track == 4 ? path : std::string{}; };
  con.execute("music info");
  CHECK(con.output().back() == "Playback stopped.");
  con.execute("music pause");
  CHECK(con.output().back() == "Playback stopped.");
  con.execute("music");
  CHECK(con.output().back() == "Usage: music <info|play|stop|next|pause>");
  con.execute("music play");
  CHECK(con.output().back() == "Usage: music play <track>");
  con.execute("music play 9");
  CHECK(con.output().back() == "No such track: 9");
  con.execute("music play foo");
  CHECK(con.output().back() == "No such track: foo");
  m.held = true;  // a game's movie plays
  con.execute("music play 4");
  CHECK(con.output().back() == "Can't play music in cinematic mode." && m.manual == 0);
  m.held = false;
  audio::play_level_music(m, 3);
  con.execute("music play 4");
  CHECK(m.manual == 4 && m.track == 3 && !m.player.loops());
  con.execute("music info");
  CHECK(con.output().back().rfind("Playing track 4 (", 0) == 0);
  con.execute("music toggle");
  CHECK(m.player.paused());
  con.execute("music pause 0");
  CHECK(!m.player.paused());
  m.player.stop();  // the hand's track ended: the level's own again, looping
  audio::music_frame(m, synth, con);
  CHECK(m.manual == 0 && m.track == 3 && m.player.loops());
  con.execute("music next");  // the level's track from its start
  CHECK(m.track == 3 && !m.player.playing().empty());
  con.execute("music stop");
  CHECK(m.player.playing().empty() && m.track == 3);
  audio::music_frame(m, synth, con);
}

// A track by NAME (`file_of`): `music play <name>`, a level's music named by its server; a game
// whose switch off pauses its music (`off_pauses`); a movie stops the music and forgets it.
TEST(music_by_name_a_switch_that_pauses_and_a_movie_that_stops_it) {
  const std::string path = write_track();
  audio::Synth synth;
  ge::console::Console con;
  audio::MusicConsole m;
  audio::add_music_commands(con, m);
  m.track_of = [&path](int track) { return track == 3 ? path : std::string{}; };
  m.file_of = [&path](const std::string& name) {
    return name == "Theme" || name == "theme" ? path : std::string{};
  };
  con.execute("music play Theme");
  CHECK(m.manual == -1 && !m.player.playing().empty() && !m.player.loops());
  con.execute("music info");
  CHECK(con.output().back().rfind("Playing Theme (", 0) == 0);
  con.execute("music play nothere");
  CHECK(con.output().back() == "No such track: nothere");
  con.execute("music stop");
  audio::play_level_named(m, "theme");  // a server names its level's track
  CHECK(m.named == "theme" && m.track == 0 && m.player.loops());
  audio::play_level_named(m, "THEME");  // the same name without case: plays on
  CHECK(m.named == "theme");
  m.off_pauses = true;  // the switch off pauses where it is, on resumes it there
  m.enabled = false;
  audio::music_frame(m, synth, con);
  CHECK(m.player.paused() && !m.player.playing().empty());
  m.enabled = true;
  audio::music_frame(m, synth, con);
  CHECK(!m.player.paused() && !m.player.playing().empty());
  m.held = true;  // a movie: the music stopped and forgotten
  audio::music_frame(m, synth, con);
  CHECK(m.player.playing().empty() && m.named.empty() && m.track == 0);
  m.held = false;
  audio::music_frame(m, synth, con);
  CHECK(m.player.playing().empty());  // the next level's track starts it again
  audio::play_level_named(m, "theme");
  CHECK(!m.player.playing().empty());
  audio::play_level_named(m, "");  // none named: stopped
  CHECK(m.player.playing().empty());
  audio::music_frame(m, synth, con);
}
