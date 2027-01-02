// MUSIC: a game's soundtrack played from its files. A track is any sound file (sound_file.hpp:
// FLAC, OGG, MP3, WAV) read and decoded A PIECE AT A TIME as it plays, off the game thread, into
// one stereo stream of the synth. What is held of it is the file as it is on disk and a second or
// so of sound, however long it is. Any game with music uses it whole; the game adds which file a
// track number names and the fader it plays on.
//
// THE PLAYER (`MusicPlayer`) is driven from the game thread:
//   `play(path, loop)`  opens the file on the player's own thread; the next `frame` that finds it
//                       ready starts it, fading the one before out. The same file asked again while
//                       it plays (a level restarted) carries on rather than starting over.
//   `play(name, bytes, loop)`  the same for a file that is already in hand, as one in an archive
//   is. `stop`, `pause`, `resume`  as a CD player's buttons: pause keeps the place to the sample.
//   `frame(synth)`      once a frame: starts what is ready, steers the gain, ends what ended.
// A file that does not read is reported once by `take_error` and nothing plays.
//
// A SONG (song.hpp: MIDI or its short form, MUS) is notes, not sound: `instruments` hands over the
// bank it is played with, by the FM card (fm_song.hpp), from the next `play` on. Without one a song
// is reported as any file that does not read.
//
// A LOOPED track goes round where its file says (its loop tags: an opening played once, then the
// part that repeats), or as a whole when it says nothing.
//
// WHO DECODES. The player's thread keeps the stream filled. `frame` fills it too when there is
// less than `kMusicLeadFrames` left, which is never while the game runs, and always when a lab
// renders faster than time: so the same calls give the same sound, whatever the threads do.
//
// THE LEVEL: `gain` is the player's fader (the game's music volume); the track plays at
// `kMusicLevel` of it, a mastered track's peaks kept under the limiter's knee beside the game's
// own sounds.
//
// ge:summary Music: any sound file decoded as it plays on a thread of its own, one stereo stream
// ge:keywords music soundtrack track play loop stop pause resume cd bgmvolume flac ogg mp3 wav
// ge:keywords midi mus song instruments fm
// ge:keywords stereo decode streaming worker-thread music-player loop-points intro
// ge:skill audio
// ge:test tests/audio_music_test.cpp
#pragma once

#include <memory>
#include <string>
#include <vector>

#include "audio/fm_song.hpp"
#include "audio/synth.hpp"
#include "core/shared_file.hpp"

namespace ge::audio {

inline constexpr float kMusicLevel = 0.5f;     // -6 dB: a mastered track's peaks under the limiter
inline constexpr int kMusicLeadFrames = 8192;  // the least queued after a `frame`, 0.17 s

class MusicPlayer {
 public:
  MusicPlayer();
  MusicPlayer(const MusicPlayer&) = delete;
  MusicPlayer& operator=(const MusicPlayer&) = delete;
  ~MusicPlayer();

  void play(const std::string& path, bool loop);
  void play(const std::string& name, core::FileBytes bytes, bool loop);
  // What songs are played with (null: none), on which card.
  void instruments(std::shared_ptr<const FmBank> bank, const FmCard& card = {});
  void stop();
  void pause();
  void resume();
  void gain(float g) { gain_ = g; }
  void frame(Synth& synth);

  // The file playing (or being opened), "" when none; and whether it is paused or loops.
  const std::string& playing() const { return want_; }
  bool paused() const { return paused_; }
  bool loops() const { return loop_; }
  // Whether the track is open and playing or paused (one may still be opening when `playing` is
  // set).
  bool sounding() const;
  // A file's failure, once; "" when there is none.
  std::string take_error();

  // The synth bus the music plays on (the game's music fader); before the first `frame`.
  void bus(int b) { bus_ = b; }
  int bus() const { return bus_; }

 private:
  struct Track;
  struct Reader;  // the thread and what it shares
  struct Fading {
    StreamId stream;
    double until = 0;  // the synth's clock
  };
  void ask(const std::string& name, core::FileBytes bytes, bool given, bool loop);
  void let_go();

  std::unique_ptr<Reader> reader_;
  std::shared_ptr<const FmBank> bank_;
  FmCard card_;
  std::shared_ptr<Track> now_;
  std::vector<Fading> fading_;
  StreamId old_, stream_;
  std::string want_, error_;
  bool loop_ = false, paused_ = false, held_ = false;
  float gain_ = 1, sent_gain_ = -1;
  int bus_ = 1;
};

}  // namespace ge::audio
