// A SOUND FILE OF ANY KIND A PLAYER HAS: WAV, FLAC, OGG (Vorbis) and MP3, told apart by what is in
// the file, never by its name, so one that was renamed still plays. Every sound the engine plays
// off a file comes through here: a game's effects, its music (music.hpp), a film's sounds.
//
//   read_sound_mono      an effect: the whole of it as one `Pcm`, mixed to mono, its loop kept. It
//                        is read before it is played, so playing it costs what a WAV costs.
//   read_sound_channels  the same with left and right apart, for a film's music
//   open_sound           a long one read as it plays, a piece at a time: music
//
// LOOPS. A WAV says where it loops in its own chunks (pcm.hpp). The others say it in their tags,
// counted in frames at the file's rate: `LOOPSTART` with `LOOPLENGTH` or `LOOPEND` (one past the
// last frame), a start alone running to the end; in an MP3 they are ID3v2 user text (TXXX). A
// loop is exact: nothing is heard between its end and its start. An MP3 begins and ends with
// silence its encoder added; where the file says how much, as every common encoder writes, it is
// left out, so an MP3 goes round as a WAV does.
//
// STAND-INS. A game asks for `sound/door.wav`; its player may have kept it as a FLAC, an OGG or
// an MP3 of the same name. `sound_names` lists the names to try, the one asked for first
// (vfs::find_any picks the one that wins among a game's folders and archives).
//
// A file from a stranger is read with care: one that is damaged is refused or ends early, and one
// that would unpack to more than `most_seconds` is refused.
//
// ge:summary WAV, FLAC, OGG and MP3 read by content: whole to mono or stereo, or a piece at a time
// ge:keywords sound-file wav flac ogg vorbis mp3 compressed decode open_sound read_sound_mono
// ge:keywords read_sound_channels sound-stream loopstart looplength loopend loop-tags gapless
// ge:keywords encoder-padding wav_as_flac stand-in sound_names sound_format id3 streaming
// ge:skill audio
// ge:test tests/audio_sound_file_test.cpp
#pragma once

#include <cstdint>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "audio/pcm.hpp"

namespace ge::audio {

enum class SoundFormat : uint8_t { none, wav, flac, ogg, mp3 };

// What the bytes are; `none` when they are no sound this reads.
SoundFormat sound_format(std::span<const uint8_t> bytes);

// `name` as it was asked for, then with each other ending a sound may have (.wav .flac .ogg .mp3).
// A name with none of them stands alone.
std::vector<std::string> sound_names(std::string_view name);
// Whether `name` ends as a sound file does.
bool is_sound_name(std::string_view name);

struct SoundInfo {
  SoundFormat format = SoundFormat::none;
  int rate = 0;
  int channels = 0;
  int64_t frames = 0;       // a channel's
  int64_t loop_start = -1;  // the loop's first frame, or -1: the file names none
  int64_t loop_end = 0;     // one past its last

  double seconds() const { return rate > 0 ? static_cast<double>(frames) / rate : 0; }
};

// A sound file being read. Not for two threads at once.
class SoundStream {
 public:
  virtual ~SoundStream() = default;
  const SoundInfo& info() const { return info_; }
  // The next `frames` frames into `out` (interleaved, `info().channels` each, -1..1): how many
  // there were. Fewer than asked only at the end, or where the file is damaged.
  virtual int read(float* out, int frames) = 0;
  // The next `read` begins at `frame`.
  virtual bool seek(int64_t frame) = 0;

 protected:
  SoundInfo info_;
};

// Open the sound file in `bytes`, which stay the caller's and alive while it is read. Null with a
// line naming `where` in `*error` when it is none of the four or is damaged.
std::unique_ptr<SoundStream> open_sound(std::span<const uint8_t> bytes, std::string_view where,
                                        std::string* error);

inline constexpr double kMostEffectSeconds = 600;
inline constexpr double kMostChannelSeconds = 3600;

// The whole file as one mono recording with its loop.
bool read_sound_mono(std::span<const uint8_t> bytes, std::string_view where, Pcm* out,
                     std::string* error, double most_seconds = kMostEffectSeconds);
// The whole file as one recording (mono) or two (left and right).
bool read_sound_channels(std::span<const uint8_t> bytes, std::string_view where,
                         std::vector<Pcm>* out, std::string* error,
                         double most_seconds = kMostChannelSeconds);

// Interleaved `frames` of `channels` in `in` as left and right in `out`: a mono file on both sides,
// more than two with the others shared between them.
void to_stereo(const SoundInfo& info, const float* in, int frames, float* out);

// The WAV in `bytes` as a FLAC of the same samples, its loop kept in tags; empty when it is no
// 16- or 24-bit WAV or would not get smaller. Nothing is lost: it decodes to the same numbers.
std::vector<uint8_t> wav_as_flac(std::span<const uint8_t> bytes);

namespace detail {
using Tags = std::vector<std::pair<std::string, std::string>>;
// The loop `tags` name, settled inside `info.frames`.
void loop_from_tags(const Tags& tags, SoundInfo& info);
std::unique_ptr<SoundStream> open_ogg(std::span<const uint8_t> bytes, std::string* error);
std::unique_ptr<SoundStream> open_mp3(std::span<const uint8_t> bytes, std::string* error);
}  // namespace detail

}  // namespace ge::audio
