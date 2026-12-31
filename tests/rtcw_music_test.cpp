// Return to Castle Wolfenstein's music as the server directs it (rtcw_music.hpp): the intro and the
// loop, a tune played once, the queue, stops and fades.
//
// ge:summary Tests of Return to Castle Wolfenstein's music orders, its queue and its fades
// ge:keywords test rtcw rtcw_music music music-queue music-fade sound-fade
// ge:skill audio classic testing
#include "shooters_edge/games/rtcw/client/rtcw_music.hpp"

#include <string>

#include "check.hpp"

namespace se = shooters_edge::client;

namespace {

struct Player {
  se::RtcwMusic music;
  se::RtcwMusicNow at(int32_t now_ms, bool ended = false) {
    return se::rtcw_music_frame(music, now_ms, ended);
  }
  bool order(const char* words, int32_t now_ms = 0) {
    return se::rtcw_music_order(music, words, now_ms);
  }
};

}  // namespace

TEST(an_intro_leads_into_the_loop) {
  Player p;
  se::rtcw_music_level(p.music, "sound/music/a sound/music/b.wav", 0);
  CHECK(p.at(1).file == "sound/music/a.wav" && !p.at(1).again);
  const se::RtcwMusicNow next = p.at(9000, true);
  CHECK(next.file == "sound/music/b.wav" && next.again && next.volume == 1);
}

TEST(one_name_comes_round_by_itself) {
  Player p;
  se::rtcw_music_level(p.music, "", 0);
  CHECK(p.at(1).file.empty());
  se::rtcw_music_level(p.music, "sound/music/a.wav", 0);
  CHECK(p.at(1).again);
}

TEST(a_tune_played_once_gives_the_loop_back) {
  Player p;
  p.order("mu_start sound/music/a.wav 0");
  p.order("mu_play sound/music/sting.wav 0");
  CHECK(p.at(1).file == "sound/music/sting.wav" && !p.at(1).again);
  CHECK(p.at(2, true).file == "sound/music/a.wav");
}

TEST(the_same_file_started_again_begins_anew) {
  Player p;
  p.order("mu_start a 0");
  const uint32_t first = p.at(1).starts;
  p.order("mu_start a 0");
  CHECK(p.at(2).starts != first);
}

TEST(a_queued_track_waits_for_the_end) {
  Player p;
  p.order("mu_start a 0");
  se::rtcw_music_queue(p.music, "b");
  CHECK(p.at(1).file == "a.wav" && !p.at(1).again);  // its end must be told
  CHECK(p.at(2, true).file == "b.wav" && p.at(3).again);
}

TEST(a_queued_track_takes_the_place_of_one_that_faded) {
  Player p;
  p.order("mu_start a 0");
  se::rtcw_music_queue(p.music, "b");
  p.order("mu_fade 0 1000", 5000);
  CHECK(p.at(5500).file == "a.wav" && p.at(5500).volume == 0.5f);
  const se::RtcwMusicNow next = p.at(6000);
  CHECK(next.file == "b.wav" && next.volume == 1);
}

TEST(an_empty_queue_line_lets_the_track_end) {
  Player p;
  p.order("mu_start a 0");
  se::rtcw_music_queue(p.music, "b");
  se::rtcw_music_queue(p.music, "");
  CHECK(p.at(1).file == "a.wav" && !p.at(1).again);
  CHECK(p.at(2, true).file.empty());
}

TEST(stopped_music_does_not_come_back) {
  Player p;
  p.order("mu_start a 1000", 100);
  CHECK(p.at(600).volume == 0.5f);
  p.order("mu_stop 500", 600);
  CHECK(p.at(850).volume == 0.25f);
  CHECK(p.at(1100).file.empty());
  p.order("mu_fade 1 0", 1200);
  CHECK(p.at(1300).file.empty());
}

TEST(all_sound_fades_with_the_music_in_it) {
  Player p;
  p.order("mu_start a 0");
  CHECK(p.order("snd_fade 0 1000", 0));
  CHECK(p.at(250).all == 0.75f && p.at(250).volume == 0.75f);
  CHECK(p.at(1000).file == "a.wav" && p.at(1000).volume == 0);
  CHECK(!p.order("print hello"));
}

TEST(what_a_level_was_told_is_followed_a_word_once) {
  using Kind = se::RtcwMusicWord::Kind;
  se::RtcwMusicTold told;
  se::RtcwMusicPlayer p;
  CHECK(se::rtcw_music_follow(p, told, 1, 0, false).file.empty());
  se::rtcw_music_tell(told, Kind::level, "intro loop", 0);
  CHECK(!se::rtcw_music_tell(told, Kind::words, "cp hello", 0) && told->size() == 1);
  CHECK(se::rtcw_music_follow(p, told, 1, 50, false).file == "intro.wav");
  // Its end is known to the one who plays it, and stays so when another word comes.
  CHECK(se::rtcw_music_follow(p, told, 1, 900, true).file == "loop.wav");
  CHECK(se::rtcw_music_tell(told, Kind::words, "mu_fade 0.5 100", 1000));
  const se::RtcwMusicNow faded = se::rtcw_music_follow(p, told, 1, 1200, false);
  CHECK(faded.file == "loop.wav" && faded.again && faded.volume == 0.5f);
  // Wound back, or another level: from the first word, the file from its beginning.
  const uint32_t starts = faded.starts;
  const se::RtcwMusicNow again = se::rtcw_music_follow(p, told, 1, 100, false);
  CHECK(again.file == "intro.wav" && again.starts != starts);
  CHECK(se::rtcw_music_follow(p, nullptr, 2, 100, false).file.empty());
}

TEST(a_watcher_who_comes_late_hears_what_plays_by_then) {
  using Kind = se::RtcwMusicWord::Kind;
  se::RtcwMusicTold told;
  se::rtcw_music_tell(told, Kind::level, "a", 0);
  se::rtcw_music_tell(told, Kind::words, "mu_stop 100", 200);
  se::rtcw_music_tell(told, Kind::queue, "b", 1000);
  se::RtcwMusicPlayer p;
  CHECK(se::rtcw_music_follow(p, told, 1, 1100, false).file == "b.wav");
}
