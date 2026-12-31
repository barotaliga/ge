// The lossless QuickTime film (editor_mov.hpp).
//
// ge:summary The .mov written: run-length rows, 24-bit big-endian stems, the moov at the close
// ge:keywords mov quicktime moov stsd rle in24 stsz co64 animation_rows write
// ge:skill replay movie
// ge:test tests/capture_editor_mov_test.cpp
#include "capture/editor_mov.hpp"

#include <algorithm>
#include <cmath>
#include <cstring>

namespace ge::capture {
namespace {

// Boxes written inside out: a size is filled in when its box ends. Everything is big-endian.
struct Boxes {
  std::vector<uint8_t>& b;
  void u8(uint32_t v) { b.push_back(static_cast<uint8_t>(v)); }
  void u16(uint32_t v) { u8(v >> 8), u8(v); }
  void u32(uint32_t v) { u16(v >> 16), u16(v); }
  void u64(uint64_t v) { u32(static_cast<uint32_t>(v >> 32)), u32(static_cast<uint32_t>(v)); }
  void word(const char* four) { b.insert(b.end(), four, four + 4); }
  void zero(int n) { b.insert(b.end(), static_cast<size_t>(n), uint8_t{0}); }
  void text(const std::string& s) { b.insert(b.end(), s.begin(), s.end()); }

  template <class Body>
  void box(const char* name, Body body) {
    const size_t at = b.size();
    u32(0);
    word(name);
    body();
    const auto size = static_cast<uint32_t>(b.size() - at);
    for (size_t i = 0; i < 4; i++) b[at + i] = static_cast<uint8_t>(size >> (24 - 8 * i));
  }
  void matrix() {
    for (const uint32_t v : {0x10000u, 0u, 0u, 0u, 0x10000u, 0u, 0u, 0u, 0x40000000u}) u32(v);
  }
};

constexpr uint32_t kFilmTicks = 1000;  // of the film's clock a second

// `fps` as ticks a second and ticks a picture: 60 is 60/1, 59.94 is 60000/1001.
void picture_clock(double fps, uint32_t& ticks, uint32_t& each) {
  const double whole = std::round(fps), ntsc = whole * 1000 / 1001;
  if (std::fabs(fps - whole) < 1e-6) {
    ticks = static_cast<uint32_t>(whole), each = 1;
  } else if (std::fabs(fps - ntsc) < 0.005) {
    ticks = static_cast<uint32_t>(whole) * 1000, each = 1001;
  } else {
    ticks = static_cast<uint32_t>(std::lround(fps * 1000)), each = 1000;
  }
}

}  // namespace

void animation_rows(const lab::Picture& p, std::vector<uint8_t>& out) {
  constexpr int kMost = 127;
  for (int y = 0; y < p.height; y++) {
    const uint8_t* row = p.rgba.data() + size_t(y) * size_t(p.width) * 4;
    const auto pixel = [&](int at) { return row + size_t(at) * 4; };
    const auto same = [&](int a, int b) { return std::memcmp(pixel(a), pixel(b), 3) == 0; };
    out.push_back(1);  // nothing skipped before the first pixel
    int x = 0;
    while (x < p.width) {
      int run = 1;
      while (x + run < p.width && run < kMost && same(x, x + run)) run++;
      if (run > 1) {
        out.push_back(static_cast<uint8_t>(-run));
        out.insert(out.end(), pixel(x), pixel(x) + 3);
        x += run;
        continue;
      }
      // Pixels each their own, up to where two alike stand side by side.
      int n = 1;
      while (x + n < p.width && n < kMost && !(x + n + 1 < p.width && same(x + n, x + n + 1))) n++;
      out.push_back(static_cast<uint8_t>(n));
      const size_t at = out.size();
      out.resize(at + size_t(n) * 3);
      for (int i = 0; i < n; i++) std::memcpy(out.data() + at + size_t(i) * 3, pixel(x + i), 3);
      x += n;
    }
    out.push_back(0xFF);  // the row's end
  }
}

int64_t editor_mov_bytes(const EditorMovOptions& o, double seconds) {
  const int64_t row = 2 + int64_t{o.width} * 3 + (o.width + 126) / 127;
  const double picture = static_cast<double>(
      o.prores ? prores_picture_bytes(*o.prores, o.width, o.height) : row * o.height + 7);
  return static_cast<int64_t>(seconds * (picture * o.fps + double(o.stems.size()) * o.rate * 6));
}

bool EditorMov::open(const std::string& path, const EditorMovOptions& o, std::string& error) {
  if (o.width <= 0 || o.height <= 0 || o.width > 16384 || o.height > 16384 || !(o.fps > 0)) {
    error = "a film needs a size and a rate over 0 (at most 16384 pixels a side)";
    return false;
  }
  opt_ = o;
  stems_.assign(o.stems.size(), {});
  prores_.reset();
  if (o.prores && !o.coder) {
    prores_ = std::make_unique<ProResEncoder>();
    if (!prores_->open(*o.prores, o.width, o.height, o.fps, error)) return false;
    opt_.coder = [this](const lab::Picture& p, std::vector<uint8_t>& out, std::string& e) {
      return prores_->encode(p, out, e);
    };
  }
  if (!out_.open(path, error)) return false;
  std::vector<uint8_t> head;
  Boxes x{head};
  x.box("ftyp", [&] {
    x.word("qt  ");
    x.u32(0x20050300);
    x.word("qt  ");
  });
  mdat_at_ = static_cast<int64_t>(head.size());
  x.u32(1);  // the size follows, in 64 bits
  x.word("mdat");
  x.u64(0);
  open_ = out_.emit(head, error);
  return open_;
}

bool EditorMov::frame(const lab::Picture& p, std::string& error) {
  if (p.width != opt_.width || p.height != opt_.height) {
    error = "a picture is not the film's size";
    return false;
  }
  if (opt_.prores) {
    scratch_.clear();
    if (!opt_.coder(p, scratch_, error)) return false;
    pictures_.push_back({out_.written(), static_cast<uint32_t>(scratch_.size())});
    return out_.emit(scratch_, error);
  }
  scratch_.assign(6, 0);  // the chunk's size, then flags: every row is here
  animation_rows(p, scratch_);
  scratch_.push_back(0);
  const auto size = static_cast<uint32_t>(scratch_.size());
  for (size_t i = 0; i < 4; i++) scratch_[i] = static_cast<uint8_t>(size >> (24 - 8 * i));
  pictures_.push_back({out_.written(), size});
  return out_.emit(scratch_, error);
}

bool EditorMov::sound(size_t stem, std::span<const float> stereo, std::string& error) {
  if (stereo.size() < 2) return true;
  scratch_.clear();
  for (const float v : stereo) {
    const auto s = static_cast<int32_t>(
        std::lround(std::clamp(static_cast<double>(v), -1.0, 1.0) * 8388607.0));
    scratch_.push_back(static_cast<uint8_t>(s >> 16));
    scratch_.push_back(static_cast<uint8_t>(s >> 8));
    scratch_.push_back(static_cast<uint8_t>(s));
  }
  stems_[stem].push_back({out_.written(), static_cast<uint32_t>(stereo.size() / 2)});
  return out_.emit(scratch_, error);
}

std::vector<uint8_t> EditorMov::movie() const {
  std::vector<uint8_t> out;
  Boxes x{out};
  uint32_t ticks = 1, each = 1;
  picture_clock(opt_.fps, ticks, each);
  const auto count = static_cast<uint32_t>(pictures_.size());
  const uint64_t film = uint64_t{count} * each * kFilmTicks / ticks;
  const auto stem_frames = [&](size_t i) {
    uint64_t n = 0;
    for (const Chunk& c : stems_[i]) n += c.size;
    return n;
  };

  const auto track = [&](uint32_t id, bool picture, const std::string& name, uint32_t scale,
                         uint64_t length, auto table) {
    x.box("trak", [&] {
      x.box("tkhd", [&] {
        x.u32(0xF);  // on, in the film, in its preview
        x.u32(0), x.u32(0), x.u32(id), x.u32(0);
        x.u32(static_cast<uint32_t>(length * kFilmTicks / scale));
        x.zero(8);
        x.u16(0), x.u16(0);
        x.u16(picture ? 0 : 0x100), x.u16(0);
        x.matrix();
        x.u32(picture ? uint32_t(opt_.width) << 16 : 0);
        x.u32(picture ? uint32_t(opt_.height) << 16 : 0);
      });
      x.box("mdia", [&] {
        x.box("mdhd", [&] {
          x.u32(0), x.u32(0), x.u32(0), x.u32(scale), x.u32(static_cast<uint32_t>(length));
          x.u16(0x7FFF), x.u16(0);  // no language
        });
        const auto handler = [&](const char* type, const char* sub, const std::string& says) {
          x.box("hdlr", [&] {
            x.u32(0), x.word(type), x.word(sub), x.zero(12);
            x.u8(static_cast<uint32_t>(std::min<size_t>(says.size(), 255)));
            x.text(says.substr(0, 255));
          });
        };
        handler("mhlr", picture ? "vide" : "soun", name);
        x.box("minf", [&] {
          if (picture)
            x.box("vmhd", [&] { x.u32(1), x.u16(0), x.zero(6); });
          else
            x.box("smhd", [&] { x.u32(0), x.u32(0); });
          handler("dhlr", "url ", "data");
          x.box("dinf", [&] {
            x.box("dref", [&] { x.u32(0), x.u32(1), x.box("url ", [&] { x.u32(1); }); });
          });
          x.box("stbl", table);
        });
      });
      x.box("udta", [&] { x.box("name", [&] { x.text(name); }); });
    });
  };
  const auto offsets = [&](const std::vector<Chunk>& chunks) {
    x.box("co64", [&] {
      x.u32(0), x.u32(static_cast<uint32_t>(chunks.size()));
      for (const Chunk& c : chunks) x.u64(static_cast<uint64_t>(c.offset));
    });
  };

  x.box("moov", [&] {
    x.box("mvhd", [&] {
      x.u32(0), x.u32(0), x.u32(0), x.u32(kFilmTicks), x.u32(static_cast<uint32_t>(film));
      x.u32(0x10000), x.u16(0x100), x.zero(10);
      x.matrix();
      x.zero(24);
      x.u32(static_cast<uint32_t>(stems_.size()) + 2);
    });
    track(1, true, "Picture", ticks, uint64_t{count} * each, [&] {
      x.box("stsd", [&] {
        x.u32(0), x.u32(1);
        x.box(opt_.prores ? prores_four_cc(*opt_.prores) : "rle ", [&] {
          x.zero(6), x.u16(1);
          x.u16(0), x.u16(0), x.word("ge  ");
          x.u32(0), x.u32(1023);  // no loss, in time or in space
          x.u16(uint32_t(opt_.width)), x.u16(uint32_t(opt_.height));
          x.u32(72 << 16), x.u32(72 << 16), x.u32(0), x.u16(1);
          std::string codec(opt_.prores ? prores_title(*opt_.prores) : "Animation");
          codec.insert(codec.begin(), static_cast<char>(codec.size()));
          codec.resize(32, '\0');
          x.text(codec);
          x.u16(24), x.u16(0xFFFF);
          x.box("colr", [&] { x.word("nclc"), x.u16(1), x.u16(1), x.u16(1); });
          if (opt_.prores) x.box("fiel", [&] { x.u8(1), x.u8(0); });  // whole pictures
          x.box("pasp", [&] { x.u32(1), x.u32(1); });
        });
      });
      x.box("stts", [&] { x.u32(0), x.u32(1), x.u32(count), x.u32(each); });
      x.box("stsc", [&] { x.u32(0), x.u32(1), x.u32(1), x.u32(1), x.u32(1); });
      x.box("stsz", [&] {
        x.u32(0), x.u32(0), x.u32(count);
        for (const Chunk& c : pictures_) x.u32(c.size);
      });
      offsets(pictures_);
    });
    for (size_t i = 0; i < stems_.size(); i++) {
      const uint64_t length = stem_frames(i);
      if (length == 0) continue;
      const std::vector<Chunk>& chunks = stems_[i];
      track(static_cast<uint32_t>(i) + 2, false, opt_.stems[i], uint32_t(opt_.rate), length, [&] {
        x.box("stsd", [&] {
          x.u32(0), x.u32(1);
          x.box("in24", [&] {
            x.zero(6), x.u16(1);
            x.u16(1), x.u16(0), x.u32(0);
            x.u16(2), x.u16(16), x.u16(0), x.u16(0);  // 16 stands here; 24 is below
            x.u32(uint32_t(opt_.rate) << 16);
            x.u32(1), x.u32(3), x.u32(6), x.u32(2);  // a sample, bytes: a channel's, a frame's
            x.box("wave", [&] {
              x.box("frma", [&] { x.word("in24"); });
              x.box("enda", [&] { x.u16(0); });
              x.u32(8), x.u32(0);
            });
            x.box("chan", [&] { x.u32(0), x.u32(101 << 16 | 2), x.u32(0), x.u32(0); });  // stereo
          });
        });
        x.box("stts", [&] { x.u32(0), x.u32(1), x.u32(uint32_t(length)), x.u32(1); });
        x.box("stsc", [&] {
          std::vector<std::pair<uint32_t, uint32_t>> runs;  // from which chunk, frames in each
          for (size_t k = 0; k < chunks.size(); k++)
            if (runs.empty() || runs.back().second != chunks[k].size)
              runs.emplace_back(static_cast<uint32_t>(k) + 1, chunks[k].size);
          x.u32(0), x.u32(static_cast<uint32_t>(runs.size()));
          for (const auto& [first, frames] : runs) x.u32(first), x.u32(frames), x.u32(1);
        });
        x.box("stsz", [&] { x.u32(0), x.u32(1), x.u32(uint32_t(length)); });
        offsets(chunks);
      });
    }
  });
  return out;
}

bool EditorMov::close(std::string& error) {
  if (!open_) return true;
  open_ = false;
  std::vector<uint8_t> size;
  Boxes x{size};
  x.u64(static_cast<uint64_t>(out_.written() - mdat_at_));
  return out_.patch(mdat_at_ + 8, size, error) && out_.emit(movie(), error) && out_.close(error);
}

}  // namespace ge::capture
