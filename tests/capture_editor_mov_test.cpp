// The lossless film for editors (engine/capture/editor_mov.hpp), read back by a decoder written
// here.
//
// ge:summary Tests: the lossless .mov decoded back: pixels to the bit, stems, sizes
// ge:keywords test mov rle animation-codec pcm in24 lossless round-trip
// ge:skill replay testing
// ge:test tests/capture_editor_mov_test.cpp
#include <cmath>
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

#include "capture/editor_mov.hpp"
#include "check.hpp"

namespace gc = ge::capture;
namespace gl = ge::lab;

namespace {

uint32_t be32(const std::vector<uint8_t>& b, size_t at) {
  return uint32_t{b[at]} << 24 | uint32_t{b[at + 1]} << 16 | uint32_t{b[at + 2]} << 8 | b[at + 3];
}

size_t find(const std::vector<uint8_t>& b, const char* four, size_t from = 0) {
  for (size_t i = from; i + 4 <= b.size(); i++)
    if (std::memcmp(b.data() + i, four, 4) == 0) return i;
  return b.size();
}

// The rows as the format's description has them read: false when they are not whole.
bool decoded(const std::vector<uint8_t>& b, size_t at, int w, int h, std::vector<uint8_t>& rgb) {
  rgb.clear();
  for (int y = 0; y < h; y++) {
    if (b[at++] != 1) return false;
    for (int x = 0;;) {
      const auto code = static_cast<int8_t>(b[at++]);
      if (code == -1) {
        if (x != w) return false;
        break;
      }
      const int n = code > 0 ? code : -code;
      if (code == 0 || x + n > w) return false;
      for (int i = 0; i < n; i++) {
        rgb.insert(rgb.end(), b.begin() + long(at), b.begin() + long(at) + 3);
        if (code > 0) at += 3;
      }
      if (code < 0) at += 3;
      x += n;
    }
  }
  return true;
}

// Noise, flat stretches of every length about the codec's limits, and pairs.
gl::Picture picture(int w, int h, uint32_t seed) {
  gl::Picture p = gl::create_picture(w, h, {10, 20, 30});
  uint32_t r = seed;
  const auto next = [&] { return r = r * 1664525u + 1013904223u, r >> 16; };
  for (int y = 0; y < h; y++)
    for (int x = 0; x < w;) {
      const int run = y % 3 == 0 ? 1 : y % 3 == 1 ? int(next() % 300) + 1 : int(next() % 3) + 1;
      const gl::Rgba c{uint8_t(next()), uint8_t(next()), uint8_t(next())};
      for (int i = 0; i < run && x < w; i++) gl::set_pixel(p, x++, y, c);
    }
  return p;
}

}  // namespace

TEST(every_pixel_comes_back) {
  for (const int w : {1, 2, 126, 127, 128, 129, 401}) {
    const gl::Picture p = picture(w, 9, uint32_t(w));
    std::vector<uint8_t> coded, rgb;
    gc::animation_rows(p, coded);
    coded.push_back(0);
    CHECK(decoded(coded, 0, w, 9, rgb));
    bool same = rgb.size() == size_t(w) * 27;
    for (size_t i = 0; same && i < rgb.size(); i++) same = rgb[i] == p.rgba[i / 3 * 4 + i % 3];
    CHECK(same);
    gc::EditorMovOptions o;
    o.width = w;
    o.height = 9;
    o.fps = 1;
    CHECK(int64_t(coded.size()) + 6 <= gc::editor_mov_bytes(o, 1));
  }
}

TEST(pictures_and_named_stems) {
  gc::EditorMov mov;
  std::string error;
  CHECK(mov.open("", {64, 48, 60, 48000, {"Voices", "Effects", "Music"}}, error));
  std::vector<float> tone(1600);
  for (size_t i = 0; i < tone.size(); i++) tone[i] = i % 2 ? -0.5f : 0.5f;
  for (uint32_t i = 0; i < 3; i++) {
    CHECK(mov.frame(picture(64, 48, uint32_t(i)), error));
    CHECK(mov.sound(0, tone, error));
    CHECK(mov.sound(2, tone, error));
  }
  CHECK(!mov.frame(picture(32, 48, 1), error));
  CHECK(mov.close(error));
  const std::vector<uint8_t>& b = mov.bytes();
  // The media's box ends where the film's description begins.
  const size_t mdat = find(b, "mdat") - 4;
  CHECK(be32(b, mdat) == 1);
  CHECK(mdat + be32(b, mdat + 12) + 4 == find(b, "moov"));
  // Every picture found by the table, and decoded.
  const size_t co64 = find(b, "co64"), stsz = find(b, "stsz");
  CHECK(be32(b, co64 + 8) == 3 && be32(b, stsz + 12) == 3);
  for (size_t i = 0; i < 3; i++) {
    const size_t at = be32(b, co64 + 16 + i * 8);
    CHECK(be32(b, at) == be32(b, stsz + 16 + i * 4));
    std::vector<uint8_t> rgb;
    CHECK(decoded(b, at + 6, 64, 48, rgb));
    const gl::Picture p = picture(64, 48, uint32_t(i));
    CHECK(rgb[300] == p.rgba[400] && rgb[301] == p.rgba[401]);
  }
  // A stem that was never heard has no track; the others have their names.
  int tracks = 0;
  for (size_t at = find(b, "trak"); at < b.size(); at = find(b, "trak", at + 4)) tracks++;
  CHECK(tracks == 3);
  const std::string text(b.begin(), b.end());
  CHECK(text.find("Voices") != text.npos && text.find("Music") != text.npos);
  CHECK(text.find("Effects") == text.npos);
  const size_t sound = be32(b, find(b, "co64", co64 + 4) + 16);
  const int32_t first = int32_t(uint32_t{b[sound]} << 24 | uint32_t{b[sound + 1]} << 16 |
                                uint32_t{b[sound + 2]} << 8) >>
                        8;
  CHECK(std::abs(first - 4194304) <= 1);
}
