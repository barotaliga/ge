// The pictures inside a `.ged` (pictures.hpp).
//
// ge:summary A .ged's small pictures defined: packed, checked, made small, written in, trimmed
// ge:keywords pictures thumbnail embed ged closing-word jpeg downscale area-average limits
// ge:keywords put_pictures pictures_of_file picture_pixels small_picture cut_pictures
// ge:skill replay
// ge:test tests/replay_pictures_test.cpp
#include "replay/pictures.hpp"

#include <algorithm>
#include <cmath>
#include <fstream>
#include <utility>

#include "capture/jpeg.hpp"
#include "replay/closing_words.hpp"
#include "replay/metadata_own.hpp"
#include "replay/metadata_stream.hpp"
#include "replay/stream_numbers.hpp"

namespace ge::replay {

using namespace wire;

namespace {

constexpr uint64_t kFormat = 1;
constexpr int kQuality = 80;

bool fits(int64_t w, int64_t h) {
  return w > 0 && h > 0 && w <= kMostPictureSide && h <= kMostPictureSide &&
         w * h <= kMostPicturePixels;
}

bool known_kind(std::string_view k) { return k == kPictureResult || k == kPictureMoment; }

std::string refusal(const Picture& p) {
  if (!fits(p.width, p.height))
    return std::to_string(p.width) + " x " + std::to_string(p.height) + " pixels is too large";
  if (p.bytes.empty() || p.bytes.size() > kMostPictureBytes)
    return std::to_string(p.bytes.size()) + " bytes is not between 1 and " +
           std::to_string(kMostPictureBytes);
  if (!known_kind(p.kind)) return "no picture is of the kind '" + p.kind + "'";
  if (p.encoding != kPictureJpeg) return "'" + p.encoding + "' is no known encoding";
  if (p.text.size() > kMostPictureText)
    return "its text is longer than " + std::to_string(kMostPictureText) + " bytes";
  if (p.time_ms < 0 || p.match < -1) return "its time or its match is below zero";
  return {};
}

// The size a baseline JPEG's own header says; nothing when it has none.
bool jpeg_size(std::span<const uint8_t> b, int& w, int& h) {
  for (size_t at = 2; at + 9 <= b.size() && b[at] == 0xFF;) {
    const uint8_t m = b[at + 1];
    if (m == 0xC0 || m == 0xC1) {
      h = b[at + 5] << 8 | b[at + 6];
      w = b[at + 7] << 8 | b[at + 8];
      return true;
    }
    at += 2 + (static_cast<size_t>(b[at + 2]) << 8 | b[at + 3]);
  }
  return false;
}

}  // namespace

lab::Picture small_picture(const lab::Picture& drawn, int width, int height) {
  lab::Picture out;
  const int sw = drawn.width, sh = drawn.height;
  if (sw < 1 || sh < 1 || width < 1 || height < 1 ||
      drawn.rgba.size() < static_cast<size_t>(sw) * static_cast<size_t>(sh) * 4)
    return out;
  // As many pixels as the box has, in the drawing's shape.
  const double by = std::min(1.0, std::sqrt(static_cast<double>(width) * height / sw / sh));
  const int dw = std::clamp(static_cast<int>(std::lround(sw * by)), 1, kMostPictureSide);
  const int dh = std::clamp(static_cast<int>(std::lround(sh * by)), 1, kMostPictureSide);
  out.width = dw;
  out.height = dh;
  out.rgba.resize(static_cast<size_t>(dw) * static_cast<size_t>(dh) * 4);
  // In units where a drawn pixel is dw wide and a small one sw: every share is a whole number, so
  // every machine makes the same bytes. Light adds as the square of a value, near enough.
  const auto total = static_cast<uint64_t>(sw) * static_cast<uint64_t>(sh);
  for (int y = 0; y < dh; ++y) {
    const int64_t y0 = int64_t{y} * sh, y1 = y0 + sh;
    for (int x = 0; x < dw; ++x) {
      const int64_t x0 = int64_t{x} * sw, x1 = x0 + sw;
      uint64_t sum[3] = {};
      for (int64_t v = y0 / dh; v * dh < y1; ++v) {
        const int64_t tall = std::min(y1, (v + 1) * dh) - std::max(y0, v * dh);
        for (int64_t u = x0 / dw; u * dw < x1; ++u) {
          const int64_t wide = std::min(x1, (u + 1) * dw) - std::max(x0, u * dw);
          const uint8_t* p = &drawn.rgba[static_cast<size_t>((v * sw + u) * 4)];
          for (int c = 0; c < 3; ++c) sum[c] += static_cast<uint64_t>(tall * wide) * p[c] * p[c];
        }
      }
      uint8_t* o = &out.rgba[(static_cast<size_t>(y) * static_cast<size_t>(dw) + x) * 4];
      for (int c = 0; c < 3; ++c)
        o[c] = static_cast<uint8_t>(
            std::lround(std::sqrt(static_cast<double>(sum[c]) / static_cast<double>(total))));
      o[3] = 255;
    }
  }
  return out;
}

Picture make_picture(const lab::Picture& drawn, int64_t time_ms, int match, std::string_view kind,
                     std::string_view text) {
  const lab::Picture small = small_picture(drawn);
  Picture p;
  p.time_ms = std::max<int64_t>(time_ms, 0);
  p.match = match;
  p.kind = kind;
  // A longer text ends before the letter that would be cut in two.
  size_t n = std::min(text.size(), kMostPictureText);
  while (n > 0 && n < text.size() && (static_cast<uint8_t>(text[n]) & 0xC0) == 0x80) n--;
  p.text = text.substr(0, n);
  p.width = small.width;
  p.height = small.height;
  if (small.width > 0)
    p.bytes = capture::encode_jpeg(small.width, small.height, small.rgba, kQuality, true);
  return p;
}

std::string pack_pictures(std::span<const Picture> pictures) {
  std::vector<uint8_t> out, one;
  put_u(out, kFormat);
  put_u(out, pictures.size());
  for (const Picture& p : pictures) {
    one.clear();
    put_u(one, static_cast<uint64_t>(p.time_ms));
    put_u(one, static_cast<uint64_t>(p.match) + 1);
    put_text(one, p.kind);
    put_text(one, p.text);
    put_u(one, static_cast<uint64_t>(p.width));
    put_u(one, static_cast<uint64_t>(p.height));
    put_text(one, p.encoding);
    put_bytes(one, p.bytes);
    put_bytes(out, one);
  }
  return {out.begin(), out.end()};
}

bool unpack_pictures(std::string_view value, std::vector<Picture>& out, std::string& why) {
  out.clear();
  why.clear();
  if (value.size() > kMostPicturesBytes) {
    why = "its pictures take " + std::to_string(value.size()) + " bytes, more than " +
          std::to_string(kMostPicturesBytes);
    return false;
  }
  In in{{reinterpret_cast<const uint8_t*>(value.data()), value.size()}};
  if (const uint64_t format = in.u(); in.bad || format != kFormat) {
    why = in.bad ? "its pictures are damaged"
                 : "its pictures are of format " + std::to_string(format) + ", newer than this";
    return false;
  }
  const uint64_t n = in.u();
  for (uint64_t i = 0; i < n && !in.bad && out.size() < kMostPictures; i++) {
    In one{in.bytes()};
    Picture p;
    const uint64_t time = one.u(), match = one.u();
    p.kind = one.text();
    p.text = one.text();
    const uint64_t w = one.u(), h = one.u();
    p.encoding = one.text();
    const std::span<const uint8_t> bytes = one.bytes();
    // What does not even fit a number is dropped here; the rest `refusal` judges.
    if (in.bad || one.bad || time > INT64_MAX || match > INT32_MAX || w > 65535 || h > 65535)
      continue;
    p.time_ms = static_cast<int64_t>(time);
    p.match = static_cast<int>(match) - 1;
    p.width = static_cast<int>(w);
    p.height = static_cast<int>(h);
    if (bytes.size() > kMostPictureBytes) continue;
    p.bytes.assign(bytes.begin(), bytes.end());
    if (refusal(p).empty()) out.push_back(std::move(p));
  }
  if (in.bad) why = "its pictures are damaged";
  return !in.bad;
}

void set_pictures(Meta& final_meta, std::span<const Picture> pictures) {
  std::erase_if(final_meta, [](const auto& w) { return w.first == kPicturesWord; });
  if (pictures.empty()) return;
  const auto before = std::find_if(final_meta.begin(), final_meta.end(), [](const auto& w) {
    return w.first == metadata::kMetadataWord;
  });
  final_meta.emplace(before, std::string(kPicturesWord), pack_pictures(pictures));
}

bool put_pictures(std::vector<uint8_t>& file, std::span<const Picture> pictures,
                  std::string& error) {
  if (pictures.size() > kMostPictures) {
    error = std::to_string(pictures.size()) + " pictures are more than the " +
            std::to_string(kMostPictures) + " a recording may hold";
    return false;
  }
  size_t all = 64;
  for (size_t i = 0; i < pictures.size(); i++) {
    if (const std::string no = refusal(pictures[i]); !no.empty()) {
      error = "picture " + std::to_string(i + 1) + ": " + no;
      return false;
    }
    all += pictures[i].bytes.size() + pictures[i].text.size() + 64;
  }
  if (all > kMostPicturesBytes) {
    error = "the pictures take more than " + std::to_string(kMostPicturesBytes) + " bytes in all";
    return false;
  }
  return reclose(
      file,
      [&](Meta& words, bool was_open, std::string& e) {
        for (const auto& [key, value] : words)
          if (key == kPicturesWord && !value.empty() &&
              static_cast<uint8_t>(value.front()) > kFormat) {
            e = "the pictures in it are of a newer format and are left as they are";
            return false;
          }
        if (was_open) {  // what it said of itself on the way is kept in its closing words
          metadata::Demo d;
          if (!metadata::demo_of_stream(file, d, e)) return false;
          if (!d.recording) d.recording.emplace();
          d.recording->complete = false;
          metadata::put_own(words, d);
        }
        set_pictures(words, pictures);
        return true;
      },
      error);
}

std::vector<Picture> pictures_of(const Meta& final_meta) {
  std::vector<Picture> out;
  std::string why;
  for (const auto& [key, value] : final_meta)
    if (key == kPicturesWord) {
      unpack_pictures(value, out, why);
      break;
    }
  return out;
}

std::vector<Picture> pictures_of(std::span<const uint8_t> file) {
  if (!is_stream(file)) return {};
  const std::optional<Trailer> end = read_trailer(file);
  return end ? pictures_of(end->meta) : std::vector<Picture>{};
}

std::vector<Picture> pictures_of_file(const std::filesystem::path& path) {
  std::ifstream in(path, std::ios::binary | std::ios::ate);
  std::vector<Picture> out;
  if (!in) return out;
  const int64_t size = in.tellg();
  uint8_t begins[8] = {};
  if (!in.seekg(0) || !in.read(reinterpret_cast<char*>(begins), 8) || !is_stream(begins))
    return out;
  std::string value, why;
  if (closing_word(in, size, kPicturesWord, static_cast<int64_t>(kMostPicturesBytes), value))
    unpack_pictures(value, out, why);
  return out;
}

std::optional<lab::Picture> picture_pixels(const Picture& picture, std::string& error) {
  if (error = refusal(picture); !error.empty()) return std::nullopt;
  int w = 0, h = 0;
  if (!jpeg_size(picture.bytes, w, h) || w != picture.width || h != picture.height) {
    error = "the encoded picture is " + std::to_string(w) + " x " + std::to_string(h) +
            ", not the size the recording says";
    return std::nullopt;
  }
  return capture::decode_jpeg(picture.bytes, error);
}

void cut_pictures(std::vector<Picture>& pictures, int64_t from_ms, int64_t to_ms,
                  std::span<const int> matches) {
  std::erase_if(pictures,
                [&](const Picture& p) { return p.time_ms < from_ms || p.time_ms > to_ms; });
  for (Picture& p : pictures) {
    p.time_ms -= from_ms;
    const auto at = static_cast<size_t>(std::max(p.match, 0));
    p.match = p.match >= 0 && at < matches.size() ? matches[at] : -1;
  }
}

}  // namespace ge::replay
