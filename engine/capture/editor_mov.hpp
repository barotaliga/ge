// THE FILE A VIDEO EDITOR TAKES (docs/movies.md § Saved for an editor): a QuickTime movie whose
// pictures are kept to the bit and whose sound is uncompressed, one stereo track a stem (voices,
// effects, music), so a film is cut, graded and mixed outside with nothing lost on the way.
//
// THE PICTURES are QuickTime's Animation codec (`rle `, 24 bits, every picture a key picture): run
// lengths of whole RGB pixels, so what is read back is what was drawn. It is the one lossless
// codec that Final Cut Pro, DaVinci Resolve and Premiere Pro each list as one they read on a Mac;
// uncompressed 4:2:2, which they also share, halves the colours, and a sequence of still pictures
// is not on Final Cut's list. macOS's own players have no decoder for it: ProRes is for them. A
// drawn scene has few runs, so the size is close to three bytes a pixel (`editor_mov_bytes`).
//
// Or, on a Mac, Apple ProRes (prores.hpp): far smaller, and not lossless.
//
// THE SOUND is 24-bit PCM at the synth's rate, a track a stem, each named.
//
// THE FILE: `ftyp`, one `mdat` as long as the film (its size is written at the close, 64 bits),
// then the `moov`. A film cut short by a full disk is not playable, which the caller says.
//
// ge:summary A lossless QuickTime .mov for video editors: Animation RGB pictures, a PCM track
// ge:summary a stem
// ge:keywords mov quicktime animation-codec rle lossless uncompressed editor final-cut resolve
// ge:keywords premiere stems pcm in24 export film
// ge:skill replay movie
// ge:test tests/capture_editor_mov_test.cpp
#pragma once

#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <vector>

#include "capture/out_file.hpp"
#include "capture/prores.hpp"
#include "lab/raster.hpp"

namespace ge::capture {

struct EditorMovOptions {
  int width = 0, height = 0;
  double fps = 60;
  int rate = 48000;                // the sound's
  std::vector<std::string> stems;  // each track's name; none: a silent film
  std::optional<ProRes> prores{};  // unset: lossless
  // In place of the system's encoder: a picture's packet appended (the tests').
  std::function<bool(const lab::Picture&, std::vector<uint8_t>&, std::string&)> coder{};
};

// A picture's rows as the Animation codec keeps them, appended to `out`.
void animation_rows(const lab::Picture& p, std::vector<uint8_t>& out);
// How large `seconds` of film get: at most, every pixel its own; about, for ProRes.
int64_t editor_mov_bytes(const EditorMovOptions& o, double seconds);

class EditorMov {
 public:
  EditorMov() = default;
  EditorMov(const EditorMov&) = delete;
  EditorMov& operator=(const EditorMov&) = delete;

  // At `path`, or in memory with an empty one.
  bool open(const std::string& path, const EditorMovOptions& o, std::string& error);
  // The next picture, at the open size.
  bool frame(const lab::Picture& p, std::string& error);
  // More of a stem: interleaved stereo.
  bool sound(size_t stem, std::span<const float> stereo, std::string& error);
  bool close(std::string& error);

  int64_t frames() const { return static_cast<int64_t>(pictures_.size()); }
  int64_t written() const { return out_.written(); }
  const std::vector<uint8_t>& bytes() const { return out_.bytes(); }

 private:
  struct Chunk {
    int64_t offset = 0;
    uint32_t size = 0;  // bytes of a picture, stereo frames of a stem
  };
  std::vector<uint8_t> movie() const;

  EditorMovOptions opt_;
  OutFile out_;
  std::unique_ptr<ProResEncoder> prores_;
  bool open_ = false;
  int64_t mdat_at_ = 0;
  std::vector<Chunk> pictures_;
  std::vector<std::vector<Chunk>> stems_;
  std::vector<uint8_t> scratch_;
};

}  // namespace ge::capture
