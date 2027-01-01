// A FILM'S OWN SOUNDS (docs/movies.md § Sound): voices, sounds and music started, steered and
// stopped by the plan's clock, on the engine's synth. The three kinds go to three synths, so each
// can be saved apart for mixing elsewhere, or to one, which is what is heard in the game.
//
//   voices   from who speaks, but never so far off that they are lost
//   sounds   from their place in the world, or everywhere
//   music    in stereo, faded as written, and lowered while someone speaks
//
// It may start anywhere: what was already playing at that moment is taken up where it was.
//
// ge:summary A film's voices, sounds and music on the synth: cues, places, fades, ducking, seek
// ge:keywords movie soundtrack voice music sound cue duck fade stem seek synth listener
// ge:skill movie audio
// ge:test tests/movie_soundtrack_test.cpp
#pragma once

#include <cstdint>
#include <functional>
#include <map>
#include <string>
#include <vector>

#include "audio/pcm.hpp"
#include "audio/synth.hpp"
#include "movie/moment.hpp"

namespace ge::movie {

// A sound file's bytes, wherever the film's files are (pack.hpp); false when there is none.
using ReadFile = std::function<bool(const std::string& file, std::vector<uint8_t>& bytes)>;

// One recording, read: mono, or left and right.
struct SoundFile {
  std::vector<audio::Pcm> channels;
  double seconds() const { return channels.empty() ? 0 : channels[0].seconds(); }
};
// A WAV, a FLAC, an OGG or an MP3, whatever its name says (audio/sound_file.hpp).
bool read_sound(const std::vector<uint8_t>& bytes, const std::string& name, SoundFile& out,
                std::string& error);
// How long it is, without reading it all; -1 when it is no sound.
double sound_seconds(const std::vector<uint8_t>& bytes, const std::string& name);
// How loud it is, 30 times a second, for a speaker's mouth.
Loudness loudness_of(const SoundFile& sound);

struct Stems {
  audio::Synth* voices = nullptr;
  audio::Synth* effects = nullptr;
  audio::Synth* music = nullptr;
};

class Soundtrack {
 public:
  // Reads every sound the plan names; what does not read is a line of `missing()` and silent.
  // The synths read its recordings: `silence` them, and keep it for as long as one `reads` it.
  Soundtrack(const Plan& plan, const ReadFile& read);

  // From `from` until `to`, which is about to be rendered: what begins in it begun, the rest
  // steered. A `from` that is not the last `to` is a jump.
  void play(const Moment& now, double from, double to, const Stems& stems);
  void silence(const Stems& stems);
  bool reads(const Stems& stems) const;

  const std::vector<std::string>& missing() const { return missing_; }

 private:
  struct Voice {
    size_t cue = 0;
    audio::SampleId id;
    float side = 0;  // a stereo recording's channel: -1 left, 1 right
  };
  void start(size_t cue, const Moment& now, double from, const Stems& stems);
  void heard(const SoundCue& cue, float side, const Moment& now, float& gain, float& pan) const;

  const Plan& plan_;
  std::map<std::string, SoundFile> files_;
  std::vector<Voice> voices_;
  std::vector<std::string> missing_;
  double last_ = -1;
};

// The music's level at `t` for the words spoken over it.
double ducked(const Plan& plan, double t);

}  // namespace ge::movie
