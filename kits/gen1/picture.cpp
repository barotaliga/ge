// The column walk and the flat layout of picture.hpp.
//
// ge:summary Reads column pictures and floors, every offset and run checked; lays them flat
// ge:keywords picture column post read flatten flat refuse bounds
// ge:skill gen1
// ge:test tests/gen1_picture_test.cpp
#include "gen1/picture.hpp"

#include <algorithm>
#include <utility>

namespace ge::gen1 {

namespace {

constexpr int kMaxSide = 4096;
// Columns may share bytes, so a small lump can ask for much; no real picture comes near this.
constexpr size_t kMaxPosts = size_t{1} << 22;
constexpr uint8_t kColumnEnd = 255;

}  // namespace

bool read_picture(Bytes bytes, std::string_view where, Picture* out, std::string* error) {
  LumpReader r(bytes, where, error);
  Picture p;
  p.width = r.i16("the picture's width");
  p.height = r.i16("the picture's height");
  p.left = r.i16("the picture's left offset");
  p.top = r.i16("the picture's top offset");
  if (!r.ok()) return false;
  if (p.width < 1 || p.width > kMaxSide || p.height < 1 || p.height > kMaxSide) {
    return refuse(error, where,
                  "the picture is " + std::to_string(p.width) + " by " + std::to_string(p.height) +
                      ", outside 1.." + std::to_string(kMaxSide));
  }
  p.column_at.resize(size_t(p.width));
  for (uint32_t& at : p.column_at) at = r.u32("a column's place");
  p.column_first.reserve(p.column_at.size() + 1);
  for (size_t c = 0; c < p.column_at.size() && r.ok(); c++) {
    p.column_first.push_back(uint32_t(p.posts.size()));
    const std::string what = "column " + std::to_string(c);
    r.seek(p.column_at[c], what);
    while (r.ok()) {
      const uint8_t top = r.u8(what);
      if (!r.ok() || top == kColumnEnd) break;
      const uint8_t length = r.u8(what);
      r.take(1, what);  // a spare byte on each side of the run
      const auto at = uint32_t(r.at());
      r.take(size_t(length) + 1, what);
      if (!r.ok()) break;
      if (p.posts.size() >= kMaxPosts) {
        r.fail("its columns hold more than " + std::to_string(kMaxPosts) + " runs");
        break;
      }
      p.posts.push_back({top, length, at});
    }
  }
  if (!r.ok()) return false;
  p.column_first.push_back(uint32_t(p.posts.size()));
  p.bytes.assign(bytes.begin(), bytes.end());
  *out = std::move(p);
  return true;
}

Pixels flatten(const Picture& picture) {
  Pixels flat{picture.width, picture.height, {}, {}};
  const size_t width = size_t(picture.width);
  flat.index.assign(width * size_t(picture.height), 0);
  flat.solid.assign(flat.index.size(), 0);
  for (int c = 0; c < picture.width; c++) {
    for (const Post& post : picture.column(c)) {
      const int rows = std::min(post.length, picture.height - post.top);
      for (int i = 0; i < rows; i++) {
        const size_t at = size_t(post.top + i) * width + size_t(c);
        flat.index[at] = picture.bytes[post.at + size_t(i)];
        flat.solid[at] = 1;
      }
    }
  }
  return flat;
}

bool read_flat(Bytes bytes, std::string_view where, Flat* out, std::string* error) {
  if (bytes.size() < out->size()) {
    return refuse(error, where,
                  "a floor picture holds " + std::to_string(bytes.size()) + " bytes, not 4096");
  }
  std::copy_n(bytes.begin(), out->size(), out->begin());
  return true;
}

}  // namespace ge::gen1
