// games/shooters_edge/classic/enhance/sent.hpp: a hub's packed picture written and read, laid out
// as a page's cache and read there by the game's own readers; what is cut, or points out of its
// folder, refused.
//
// ge:summary Tests a hub's packed pictures: read back, placed as a cache, read by cached_texture
// ge:keywords test classicenhance sent-picture packed-picture place_sent content_cache hub browser
// ge:skill classic classicenhance testing
#include "shooters_edge/classic/enhance/sent.hpp"

#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

#include "capture/jpeg.hpp"
#include "check.hpp"
#include "shooters_edge/classic/content/profile.hpp"
#include "shooters_edge/classic/enhance/cached.hpp"
#include "vfs/zstd.hpp"

namespace {

namespace fs = std::filesystem;
namespace gc = ge::classic;

// 8 x 4 texels: the colours count up, the fourth channel is lit in the left half.
gc::SentPicture packed(const char* path, bool colours, bool fourth) {
  gc::SentPicture p;
  p.path = path;
  p.width = 8;
  p.height = 4;
  std::vector<uint8_t> rgb(96), one(32);
  for (size_t i = 0; i < rgb.size(); ++i) rgb[i] = uint8_t(i * 2);
  for (size_t i = 0; i < one.size(); ++i) one[i] = i % 8 < 4 ? 200 : 0;
  if (colours) {
    p.colour = gc::SentPart::zstd;
    p.colour_bytes = ge::vfs::zstd_pack(rgb);
  }
  if (fourth) {
    p.fourth = gc::SentPart::zstd;
    p.fourth_bytes = ge::vfs::zstd_pack(one);
  }
  return p;
}

fs::path fresh_root(const char* name) {
  fs::path root = fs::temp_directory_path() / "ge_sent_test" / name;
  fs::remove_all(root);
  return root;
}

}  // namespace

TEST(a_packed_picture_reads_back) {
  std::string path;
  const auto p = gc::read_sent(gc::write_sent(packed("q1/a.png", true, true)), &path);
  CHECK(p.has_value());
  if (!p) return;
  CHECK(path == "q1/a.png");
  CHECK(p->width == 8 && p->height == 4);
  CHECK(p->rgba[4] == 6 && p->rgba[7] == 200 && p->rgba[19] == 0);
  const auto glow = gc::read_sent(gc::write_sent(packed("q1/a.png", false, true)));
  CHECK(glow && glow->rgba[0] == 200 && glow->rgba[20] == 0);
  const auto plain = gc::read_sent(gc::write_sent(packed("q1/a.png", true, false)));
  CHECK(plain && plain->rgba[3] == 255);
}

TEST(a_part_at_half_the_size_is_drawn_out_to_the_whole) {
  // 16 x 16 of a ramp, sent as 32 x 32 with an outline at the whole size.
  std::vector<uint8_t> small(size_t{16} * 16 * 4, 255);
  for (size_t i = 0; i < small.size(); i += 4)
    small[i] = small[i + 1] = small[i + 2] = uint8_t(i / 4 % 16 * 16);
  std::vector<uint8_t> one(size_t{32} * 32);
  for (size_t i = 0; i < one.size(); ++i) one[i] = i % 2 == 0 ? 255 : 0;
  gc::SentPicture p;
  p.path = "q3/pictures/enhanced/icon.png";
  p.width = p.height = 32;
  p.colour = gc::SentPart::jpeg;
  p.colour_bytes = ge::capture::encode_jpeg(16, 16, small, 95, false);
  p.fourth = gc::SentPart::zstd;
  p.fourth_bytes = ge::vfs::zstd_pack(one);
  const auto whole = gc::read_sent(gc::write_sent(p)).value_or(ge::assets::Image{});
  CHECK(whole.width == 32 && whole.rgba.size() == size_t{32} * 32 * 4);
  if (whole.rgba.empty()) return;
  for (int x = 1; x < 31; ++x) {
    const int want = x * 8 - 4, got = whole.rgba[(size_t{16} * 32 + size_t(x)) * 4];
    CHECK_MSG(got - want < 6 && want - got < 6, std::to_string(x) + ": " + std::to_string(got));
  }
  CHECK(whole.rgba[3] == 255 && whole.rgba[7] == 0);
  p.width = 64;  // neither the size nor half of it
  CHECK(!gc::read_sent(gc::write_sent(p)).has_value());
}

TEST(a_cut_one_is_refused_at_every_length) {
  const std::vector<uint8_t> whole = gc::write_sent(packed("q1/a.png", true, true));
  for (size_t n = 0; n < whole.size(); ++n)
    CHECK(!gc::read_sent(std::span(whole).first(n)).has_value());
}

TEST(what_a_hub_sent_is_the_game_s_cache) {
  const fs::path root = fresh_root("cache");
  CHECK(gc::place_sent(root, gc::write_sent(packed("q1/textures/wall/albedo.png", true, false))));
  CHECK(gc::place_sent(root, gc::write_sent(packed("q1/textures/wall/emissive.png", false, true))));
  const gc::content::SearchPath files;
  const fs::path dir = gc::content_cache(files, gc::content::q1_profile(), {}, root);
  CHECK(dir == root / gc::kSentFolder / "q1");
  CHECK(gc::content_cache(files, root) == dir);
  std::vector<uint8_t> rgba;
  CHECK(gc::cached_texture(dir, "wall", 2, 1, &rgba));
  CHECK(rgba.size() == 128);
  CHECK(rgba[4] == 6 && rgba[3] == 255 && rgba[19] == 0);  // lit where the glow is
}

TEST(a_page_takes_pictures_until_its_room_is_full) {
  gc::SentPicture wide = packed("q1/wide.png", true, false);
  wide.width = 1024;
  wide.height = 256;
  const std::vector<uint8_t> file = gc::write_sent(wide);
  gc::SentRoom room(uint64_t{512} * 128 * 4 * 2, 512);  // two of them at half their size
  CHECK(room.takes("a", file));
  CHECK(room.used() == uint64_t{512} * 128 * 4);
  CHECK(room.takes("a", file));  // once in, counted once
  CHECK(room.takes("b", file));
  CHECK(!room.takes("c", file));
  CHECK(room.takes("a", file));
  CHECK(!room.takes("d", std::vector<uint8_t>{1, 2, 3}));
}

TEST(a_name_out_of_its_folder_is_not_placed) {
  const fs::path root = fresh_root("out");
  for (const char* path : {"../a.png", "/a.png", "q1/../../a.png", "c:\\a.png", ""})
    CHECK(!gc::place_sent(root, gc::write_sent(packed(path, true, false))));
  CHECK(!gc::place_sent(root, std::vector<uint8_t>{1, 2, 3, 4, 5}));
  CHECK(!fs::exists(root));
}
