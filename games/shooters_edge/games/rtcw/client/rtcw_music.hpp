// RETURN TO CASTLE WOLFENSTEIN'S MUSIC AND THE FADES OF ALL ITS SOUND, as the server directs them:
// which track plays now, whether it comes round again, and how loud. Playing the file is the music
// player's (directed_music.hpp).
//
//   rtcw_music_tell(told, Kind::words, words, at_ms);  // a playback keeps what the level was told
//   ask = rtcw_music_follow(player, told, levels, now_ms, ended);  // its screen follows, a frame
//
// Underneath, one at a time:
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
// **Told and followed.** Only who plays the files knows when one ended, so a playback hands on the
// words themselves with their times, never where the music stands. The follower takes the new ones
// each frame, and all of them again when a recording was wound back or another level began.
//
// ge:summary Return to Castle Wolfenstein's music: intro and loop, once, queue, stop and fades
// ge:keywords rtcw rtcw_music music music-queue music-fade sound-fade intro loop soundtrack
// ge:keywords rtcw_music_follow rtcw_music_tell rtcwmusicplayer
// ge:keywords mu_start mu_play mu_stop mu_fade mu_queue snd_fade
// ge:skill audio classic shooter
// ge:test tests/rtcw_music_test.cpp
#pragma once

#include "shooters_edge/games/rtcw/defs/rtcw_built.hpp"

#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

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

// What the server said about the music since the level began, oldest first.
struct RtcwMusicWord {
  enum class Kind : uint8_t { level, queue, words };
  std::string text;
  int32_t at_ms = 0;
  Kind kind = Kind::words;
};
using RtcwMusicTold = std::shared_ptr<const std::vector<RtcwMusicWord>>;  // null: nothing

// Kept behind what was told. False: words that are not about music or sound.
bool rtcw_music_tell(RtcwMusicTold& told, RtcwMusicWord::Kind kind, std::string_view text,
                     int32_t at_ms);

struct RtcwMusicPlayer {
  RtcwMusic music;
  size_t taken = 0;  // of what was told
  int32_t level = -1, last_ms = 0;
};

// The frame's music at `now_ms` of the `level`th level seen.
RtcwMusicNow rtcw_music_follow(RtcwMusicPlayer& player, const RtcwMusicTold& told, int32_t level,
                               int32_t now_ms, bool ended);

}  // namespace shooters_edge::client
