// The enhanced cache's own PNGs read row by row: the general reader's pixels, and what is refused.
//
// ge:summary Tests StoredPng: the writer's pictures whole, packed, cut and damaged files refused
// ge:keywords test classicenhance cache stored-png stored-png png rows damaged
// ge:skill classic classicenhance testing
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <vector>

#include "check.hpp"
#include "lab/png.hpp"
#include "shooters_edge/classic/enhance/stored_png.hpp"

namespace {

namespace fs = std::filesystem;
using ge::classic::StoredPng;

fs::path file_of(const char* name, const std::vector<uint8_t>& bytes) {
  const fs::path dir = fs::temp_directory_path() / "ge_stored_png_test";
  fs::create_directories(dir);
  CHECK(ge::lab::write_file((dir / name).string(), bytes));
  return dir / name;
}

ge::lab::Picture picture_of(int w, int h) {
  ge::lab::Picture p;
  p.width = w;
  p.height = h;
  p.rgba.resize(size_t(w) * size_t(h) * 4);
  for (size_t i = 0; i < p.rgba.size(); ++i) p.rgba[i] = uint8_t(i * 7 + i / 251);
  return p;
}

bool read_all(const fs::path& path, std::vector<uint8_t>& out) {
  StoredPng png;
  if (!png.open(path)) return false;
  const size_t stride = size_t(png.width) * 4;
  out.resize(stride * size_t(png.height));
  for (size_t y = 0; y < size_t(png.height); ++y)
    if (!png.row(&out[y * stride])) return false;
  std::vector<uint8_t> past(stride);
  return !png.row(past.data());
}

TEST(the_writers_pictures_come_back_whole) {
  // One pixel; one stored block; rows across many blocks and the read-ahead's end.
  for (const auto& [w, h] : {std::pair{1, 1}, std::pair{64, 32}, std::pair{333, 257}}) {
    const ge::lab::Picture p = picture_of(w, h);
    std::vector<uint8_t> out;
    CHECK(read_all(file_of("whole.png", ge::lab::encode_png(p)), out));
    CHECK(out == p.rgba);
  }
}

TEST(any_other_file_is_refused) {
  const ge::lab::Picture p = picture_of(90, 200);
  const std::vector<uint8_t> whole = ge::lab::encode_png(p);
  std::vector<uint8_t> out;
  CHECK(!read_all(fs::temp_directory_path() / "ge_stored_png_test" / "none.png", out));
  CHECK(!read_all(file_of("packed.png", ge::lab::encode_png_rgb(p.width, p.height, p.rgba)), out));
  std::vector<uint8_t> cut = whole;
  cut.resize(cut.size() - 1000);
  CHECK(!read_all(file_of("cut.png", cut), out));
  std::vector<uint8_t> header = whole;
  header[19] ^= 1;  // the width, against its checksum
  CHECK(!read_all(file_of("header.png", header), out));
  std::vector<uint8_t> block = whole;
  block[44] ^= 1;  // the first stored block's length
  CHECK(!read_all(file_of("block.png", block), out));
  std::vector<uint8_t> filter = whole;
  filter[48] = 1;  // the first row's filter
  CHECK(!read_all(file_of("filter.png", filter), out));
}

}  // namespace
