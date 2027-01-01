// The OGG half of the sound file reader (sound_file.hpp): Vorbis by libvorbis, read from memory.
// The only code that includes it.
//
// ge:summary OGG Vorbis read from memory by libvorbis: pieces, seek to a frame, the comment's loop
// ge:keywords ogg vorbis libvorbis vorbisfile open_ogg ov_read_float ov_pcm_seek opus-refused
// ge:skill audio
// ge:test tests/audio_sound_file_test.cpp
#include <algorithm>
#include <cstdio>
#include <cstring>

#include "audio/sound_file.hpp"

#define OV_EXCLUDE_STATIC_CALLBACKS
#include <vorbis/vorbisfile.h>

namespace ge::audio::detail {

namespace {

struct Memory {
  std::span<const uint8_t> bytes;
  size_t at = 0;
};

size_t read_memory(void* to, size_t size, size_t count, void* user) {
  auto& m = *static_cast<Memory*>(user);
  if (size == 0) return 0;
  const size_t n = std::min(count, (m.bytes.size() - m.at) / size);
  if (n > 0) std::memcpy(to, m.bytes.data() + m.at, n * size);
  m.at += n * size;
  return n;
}

int seek_memory(void* user, ogg_int64_t offset, int whence) {
  auto& m = *static_cast<Memory*>(user);
  const auto size = static_cast<ogg_int64_t>(m.bytes.size());
  const ogg_int64_t from = whence == SEEK_SET   ? 0
                           : whence == SEEK_CUR ? static_cast<ogg_int64_t>(m.at)
                                                : size;
  if (offset < -from || offset > size - from) return -1;
  m.at = static_cast<size_t>(from + offset);
  return 0;
}

long tell_memory(void* user) { return static_cast<long>(static_cast<Memory*>(user)->at); }

class OggStream final : public SoundStream {
 public:
  explicit OggStream(std::span<const uint8_t> bytes) : memory_{bytes} {}
  OggStream(const OggStream&) = delete;
  OggStream& operator=(const OggStream&) = delete;
  ~OggStream() override {
    if (opened_) ov_clear(&file_);
  }

  bool open(std::string* error) {
    const std::string_view head(reinterpret_cast<const char*>(memory_.bytes.data()),
                                std::min<size_t>(memory_.bytes.size(), 128));
    if (head.find("OpusHead") != std::string_view::npos) {
      *error = "an OGG file with Opus in it, which this does not read; next: save it as OGG Vorbis";
      return false;
    }
    const ov_callbacks calls{read_memory, seek_memory, nullptr, tell_memory};
    if (ov_open_callbacks(&memory_, &file_, nullptr, 0, calls) != 0) {
      *error = "the OGG file holds no Vorbis sound that reads; next: save it again as OGG Vorbis";
      return false;
    }
    opened_ = true;
    const vorbis_info* v = ov_info(&file_, 0);
    const ogg_int64_t frames = ov_pcm_total(&file_, -1);
    if (v == nullptr || v->rate <= 0 || v->channels < 1 || frames <= 0) {
      *error = "the OGG file says nothing of its length or rate; next: save it again";
      return false;
    }
    for (long k = 1; k < ov_streams(&file_); k++) {
      const vorbis_info* o = ov_info(&file_, static_cast<int>(k));
      if (o == nullptr || o->rate != v->rate || o->channels != v->channels) {
        *error = "the OGG file is several sounds of different kinds in one; next: split it";
        return false;
      }
    }
    info_.format = SoundFormat::ogg;
    info_.rate = static_cast<int>(v->rate);
    info_.channels = v->channels;
    info_.frames = frames;
    Tags tags;
    if (const vorbis_comment* c = ov_comment(&file_, 0))
      for (int i = 0; i < c->comments; i++) {
        const std::string_view t(c->user_comments[i], static_cast<size_t>(c->comment_lengths[i]));
        const size_t eq = t.find('=');
        if (eq != std::string_view::npos) tags.emplace_back(t.substr(0, eq), t.substr(eq + 1));
      }
    loop_from_tags(tags, info_);
    return true;
  }

  int read(float* out, int frames) override {
    int done = 0, holes = 0;
    while (done < frames) {
      float** planes = nullptr;
      int link = 0;
      const long n = ov_read_float(&file_, &planes, frames - done, &link);
      if (n == OV_HOLE && ++holes < 64) continue;  // a damaged page: what follows still plays
      if (n <= 0) break;
      const size_t ch = static_cast<size_t>(info_.channels);
      for (size_t c = 0; c < ch; c++)
        for (size_t i = 0; i < static_cast<size_t>(n); i++)
          out[(static_cast<size_t>(done) + i) * ch + c] = planes[c][i];
      done += static_cast<int>(n);
    }
    return done;
  }

  bool seek(int64_t frame) override { return ov_pcm_seek(&file_, frame) == 0; }

 private:
  Memory memory_;
  OggVorbis_File file_{};
  bool opened_ = false;
};

}  // namespace

std::unique_ptr<SoundStream> open_ogg(std::span<const uint8_t> bytes, std::string* error) {
  auto s = std::make_unique<OggStream>(bytes);
  return s->open(error) ? std::move(s) : nullptr;
}

}  // namespace ge::audio::detail
