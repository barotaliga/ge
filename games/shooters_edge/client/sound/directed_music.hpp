// MUSIC A GAME DIRECTS ITSELF: a game module that says, frame by frame, what plays now (a calm
// track, a fight's, silence), instead of a level's one line of music (take_in.hpp's
// `play_music_line`). Its screen answers `GameScreen::direct_music` with a `MusicAsk` each frame a
// level, a recording or a joined server of its is drawn; a game whose screen has no answer keeps
// its level's track.
//
// WHAT IT ASKS: a file by its path in the game's packs ("music/calm.wav"; WAV, FLAC or Ogg Vorbis;
// empty is silence), whether it goes round, a count that changes when the file must start from
// its beginning again, how loud the music is and how loud every other sound of the game is (both
// 0..1, over the player's own volumes and never written to them; the menu's clicks are on a bus of
// their own and stay as they are).
//
// WHAT IT IS TOLD: `ended`, true in one frame, when the file asked for has played to its end (one
// that does not go round) or cannot be played (the packs lack it, or it does not decode).
//
// THE PLAYER'S OWN MUSIC COMES FIRST: while a track the player started plays (`music play`, `cd
// play`), a movie runs or the music is switched off, the game's file is not heard, keeps its place
// and its end is not told. A frame nobody asks in (the game left, a level loading) lets go: the
// file stops, the sounds are as loud as they were, and the next ask starts its file afresh.
//
// The file is read and decoded on a worker; `forget` waits for it, before the search path goes.
//
// ge:summary Music a game module directs frame by frame: its file, restarts, loudness, its end told
// ge:keywords directed-music direct_music music-ask music-hear ended fade dim sounds-loudness
// ge:keywords music-bus packed-wav restart-count module-music
// ge:skill audio shooter
// ge:test tests/shooters_edge_directed_music_test.cpp
#pragma once

#include <atomic>
#include <cstdint>
#include <memory>
#include <string>
#include <thread>
#include <vector>

#include "audio/faders.hpp"
#include "audio/music_console.hpp"
#include "shooters_edge/client/content/files.hpp"
#include "shooters_edge/client/module/game_screen.hpp"

namespace shooters_edge::client {

// What a module wants heard now.
struct MusicAsk {
  std::string file;  // its path in the packs, "" silence
  bool loop = false;
  uint32_t starts = 0;  // changed: the file from its beginning, the same file too
  float music = 1;      // the music's loudness, 0..1
  float sounds = 1;     // every other sound of the game's, 0..1
};

// What a module reads to answer.
struct MusicHear {
  const server::RulesRunner* rules = nullptr;  // the rules of a level played here, or null
  const DemoState* shown = nullptr;            // a recording or a joined server's state, or null
  double t = 0;                                // the window's clock, s
  bool ended = false;                          // the file asked for last ended since last frame
};

class DirectedMusic {
 public:
  DirectedMusic() = default;
  DirectedMusic(const DirectedMusic&) = delete;
  DirectedMusic& operator=(const DirectedMusic&) = delete;
  ~DirectedMusic() { forget(); }

  // This frame's ask; its file is read off `files`, which must live until `forget`.
  void ask(const MusicAsk& a, const SearchPath& files);
  // Once a frame, before the asks: what was asked last is played on `bus`, or let go when nothing
  // was. `covered`: the player's own music is heard instead.
  void frame(ge::audio::Synth& synth, bool covered, int bus = ge::audio::kBusMusic);
  // The search path is about to go: any reading of it is waited for, and the file stops.
  void forget();

  // Whether the file asked for ended, once.
  bool take_ended();
  bool directing() const { return directing_; }
  float sounds() const { return directing_ ? want_.sounds : 1.0f; }
  bool sounding() const { return left_.valid(); }

 private:
  struct Track {
    std::string file;
    ge::audio::Pcm left, right;
  };
  struct Job {
    std::string file;
    std::thread worker;
    std::atomic<bool> done{false};
    std::unique_ptr<Track> track;  // null: it cannot be played
  };
  void begin();
  void harvest();
  void start(ge::audio::Synth& synth, int bus);
  void silence(ge::audio::Synth& synth, float fade_s);
  int64_t position(const ge::audio::Synth& synth) const;

  MusicAsk want_;
  const SearchPath* files_ = nullptr;
  bool directing_ = false, asked_ = false;
  bool cut_ = false;                        // what sounds is no longer wanted from where it is
  bool done_ = false;                       // the file asked for has ended, or cannot be played
  bool ended_ = false;                      // and that is still to be told
  bool covered_ = false;                    // the player's own music, last frame
  std::vector<std::unique_ptr<Job>> jobs_;  // oldest first; only the last is wanted
  std::unique_ptr<Track> now_;
  std::vector<std::unique_ptr<Track>> retired_;  // fading, kept until no voice reads them
  ge::audio::SampleId left_, right_;
  bool voices_loop_ = false;
  float sent_gain_ = -1;
  double started_at_ = 0;
  int64_t started_frame_ = 0, place_ = 0;  // recording frames
};

// The first screen that directs its game's music asked for this frame's; the level's own track is
// put away as it begins. False: none does, and the level's music is the window's.
bool direct_music(DirectedMusic& d, ge::audio::MusicConsole& level, const GameScreens& screens,
                  MusicHear hear, const SearchPath& files);
// `frame`, covered while the player's own music, a movie or the off switch says so.
void directed_music_frame(DirectedMusic& d, const ge::audio::MusicConsole& player,
                          ge::audio::Synth& synth);

}  // namespace shooters_edge::client
