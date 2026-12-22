// RETURN TO CASTLE WOLFENSTEIN'S MUSIC AND THE FADES OF ALL ITS SOUND, as the server directs them:
// which track plays now, whether it comes round again, and how loud. Playing the file is the music
// player's (audio/music.hpp).
//
//   RtcwMusic music;
//   rtcw_music_level(music, line, now_ms);         // the level's music line: an intro, then a loop
//   rtcw_music_queue(music, line);                 // the line of the track that follows
//   if (rtcw_music_order(music, words, now_ms)) ...  // a word of the server's
//   const RtcwMusicNow play = rtcw_music_frame(music, now_ms, ended);  // each frame
//
// **The words**: `mu_start <file> [ms]` plays a file round and round, fading it up; `mu_play <file>
// [ms]` plays it once and then goes back to what came round before; `mu_stop [ms]` fades the music
// away and forgets what was to follow; `mu_fade <volume> <ms>`; `snd_fade <volume> <ms>` for
// everything heard, the music with it. Music faded to nothing has ended: fading up again brings
// none back.
//
// **What follows.** A queued track waits until the one playing comes to its end or fades away, then
// takes its place. An empty queue line drops it, and what plays then ends at its end.
//
// ge:summary Return to Castle Wolfenstein's music: intro and loop, once, queue, stop and fades
// ge:keywords rtcw rtcw_music music music-queue music-fade sound-fade intro loop soundtrack
// ge:keywords mu_start mu_play mu_stop mu_fade mu_queue snd_fade
// ge:skill audio classic shooter
// ge:test tests/rtcw_music_test.cpp
#pragma once

#include "shooters_edge/rtcw/defs/rtcw_built.hpp"

#include <cstdint>
#include <string>
#include <string_view>

namespace shooters_edge::client {

// A volume on its way from one to another.
struct RtcwFade {
  float from = 1, to = 1;
  int32_t begins = 0, ends = 0;

  float at(int32_t now_ms) const;
  void go(float volume, int32_t for_ms, int32_t now_ms);
};

struct RtcwMusic {
  std::string file;    // playing; empty: none
  std::string round;   // what comes round when it ends; empty: silence
  std::string queued;  // takes its place at its end
  uint32_t starts = 0;
  RtcwFade fade, all;
};

struct RtcwMusicNow {
  std::string_view file;
  bool again = false;   // round and round as it is; else its end is told to `rtcw_music_frame`
  uint32_t starts = 0;  // another number: from its beginning, though it is the same file
  float volume = 1;     // of the music, all sound's in it
  float all = 1;        // of every other sound
};

void rtcw_music_level(RtcwMusic& music, std::string_view line, int32_t now_ms);
void rtcw_music_queue(RtcwMusic& music, std::string_view line);
// False: it is no word about music or sound.
bool rtcw_music_order(RtcwMusic& music, std::string_view words, int32_t now_ms);
// `ended`: the file played to its end since the last call.
RtcwMusicNow rtcw_music_frame(RtcwMusic& music, int32_t now_ms, bool ended);

}  // namespace shooters_edge::client
