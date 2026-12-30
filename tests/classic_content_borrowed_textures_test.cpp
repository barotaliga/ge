// The player's own textures put into a free build of a stock map (borrowed_textures.hpp): every
// texture the packs' maps know by name and size, the map's own copy first, the others after it;
// the frames of a moving texture the build left out added; an original, an edited map, a map of
// another name and a damaged file left as they are; a loose free build in the game folder never
// lent from.
//
// ge:summary Test: a free build of a stock map takes the textures of the packs' maps by name
// ge:keywords test classic borrowed-textures free-maps rebuilt-map miptex moving-frames
// ge:skill classic vfs testing
#include <cstring>
#include <filesystem>
#include <fstream>
#include <string>
#include <utility>
#include <vector>

#include "check.hpp"
#include "shooters_edge/classic/content/borrowed_textures.hpp"
#include "temp_dir.hpp"
#include "vfs/pak.hpp"
#include "vfs/search.hpp"

namespace {

namespace cc = ge::classic::content;
namespace vfs = ge::vfs;

struct Pic {
  std::string name;
  uint8_t colour;
  uint32_t wide = 16;
};

void add_u32(std::vector<uint8_t>& b, uint32_t v) {
  for (int i = 0; i < 4; ++i) b.push_back(static_cast<uint8_t>(v >> (8 * i)));
}

// A version 29 file of a texture lump and nothing else (every other lump empty), each texture
// one colour with a dot of the next in its corner.
std::vector<uint8_t> bsp(const std::vector<Pic>& pics, const std::string& tail = "") {
  std::vector<uint8_t> lump;
  add_u32(lump, static_cast<uint32_t>(pics.size()));
  auto at = static_cast<uint32_t>(4 + 4 * pics.size());
  for (const Pic& p : pics) {
    add_u32(lump, at);
    at += 40 + p.wide * p.wide * 85 / 64;
  }
  for (const Pic& p : pics) {
    std::string n = p.name;
    n.resize(16, '\0');
    lump.insert(lump.end(), n.begin(), n.end());
    add_u32(lump, p.wide);
    add_u32(lump, p.wide);
    uint32_t level = 40;
    for (uint32_t k = 0; k < 4; ++k) {
      add_u32(lump, level);
      level += (p.wide >> k) * (p.wide >> k);
    }
    lump.push_back(static_cast<uint8_t>(p.colour + 1));
    lump.insert(lump.end(), p.wide * p.wide * 85 / 64 - 1, p.colour);
  }
  std::vector<uint8_t> out;
  add_u32(out, 29);
  for (int i = 0; i < 15; ++i) {
    add_u32(out, 124);
    add_u32(out, i == 2 ? static_cast<uint32_t>(lump.size()) : 0);
  }
  out.insert(out.end(), lump.begin(), lump.end());
  out.insert(out.end(), tail.begin(), tail.end());
  return out;
}

uint32_t u32(const std::vector<uint8_t>& b, size_t at) {
  uint32_t v = 0;
  std::memcpy(&v, b.data() + at, 4);
  return v;
}

// "name=colour " of every texture, in the file's order, read off its last level.
std::string seen(const std::vector<uint8_t>& b) {
  std::string out;
  const size_t lump = u32(b, 20);
  for (size_t i = 0; i < u32(b, lump); ++i) {
    const size_t at = lump + u32(b, lump + 4 + 4 * i);
    const std::string name(reinterpret_cast<const char*>(b.data() + at));
    out += name + "=" + std::to_string(b.at(at + u32(b, at + 36))) + " ";
  }
  return out;
}

vfs::SearchPath packs() {
  std::vector<uint8_t> pak;
  std::string error;
  CHECK(vfs::write_pak(
      {{"maps/dm4.bsp", bsp({{"wall", 10}, {"Floor", 20}, {"+0lamp", 30}, {"+1lamp", 31}})},
       {"maps/e1m1.bsp", bsp({{"wall", 99}, {"door", 40}, {"sky", 50, 32}, {"+alamp", 32}})}},
      &pak, &error));
  vfs::SearchPath sp;
  CHECK_MSG(vfs::add_archive(&sp, "pak0.pak", pak, "id1", &error), error);
  return sp;
}

}  // namespace

TEST(a_free_build_takes_the_packs_textures_by_name) {
  const vfs::SearchPath sp = packs();
  std::vector<uint8_t> free = bsp({{"WALL", 1}, {"floor", 2}, {"+0lamp", 3}, {"door", 4}});
  CHECK(cc::borrow_textures(sp, "DM4", free) == 6);
  // Its own map's wall before another's; the lamp's frames it lacked at the end.
  CHECK_MSG(seen(free) == "WALL=10 floor=20 +0lamp=30 door=40 +1lamp=31 +alamp=32 ", seen(free));
  // A file with more after its lumps keeps them where they are: the pictures only.
  std::vector<uint8_t> more = bsp({{"wall", 1}, {"floor", 2}, {"+0lamp", 3}}, "BSPX....");
  const size_t size = more.size();
  CHECK(cc::borrow_textures(sp, "dm4", more) == 3 && more.size() == size);
  CHECK(seen(more) == "wall=10 floor=20 +0lamp=30 ");
}

TEST(any_other_map_is_left_as_made) {
  const vfs::SearchPath sp = packs();
  const auto kept = [&](const std::string& name, std::vector<uint8_t> map) {
    const std::vector<uint8_t> was = map;
    return cc::borrow_textures(sp, name, map) == 0 && map == was;
  };
  CHECK(kept("dm4", bsp({{"wall", 10}, {"floor", 20}, {"+0lamp", 30}})));  // the original
  CHECK(kept("dm4", bsp({{"wall", 10}, {"floor", 20}, {"door", 4}})));     // one texture edited
  CHECK(kept("dm4", bsp({{"mine", 1}, {"yours", 2}, {"wall", 3}})));       // another map's
  CHECK(kept("dm4", bsp({{"wall", 1, 32}, {"floor", 2, 32}})));            // of another size
  CHECK(kept("aerowalk", bsp({{"wall", 1}, {"floor", 2}})));               // not a stock name
  std::vector<uint8_t> cut = bsp({{"wall", 1}, {"floor", 2}});
  cut.resize(150);
  CHECK(kept("dm4", cut));
  CHECK(cc::stock_map("e2m7") && !cc::stock_map("e2m8") && cc::stock_map("End"));
}

TEST(a_free_build_in_the_game_folder_lends_nothing) {
  vfs::SearchPath sp = packs();
  const std::filesystem::path dir =
      std::filesystem::temp_directory_path() / "ge_borrowed_textures_test";
  ge::test::clear_dir(dir);
  std::filesystem::create_directories(dir / "maps");
  const std::vector<uint8_t> free = bsp({{"wall", 1}, {"floor", 2}});
  std::ofstream(dir / "maps/dm4.bsp", std::ios::binary)
      .write(reinterpret_cast<const char*>(free.data()), static_cast<std::streamsize>(free.size()));
  std::string error;
  CHECK_MSG(vfs::add_directory(&sp, dir.string(), "qw", &error), error);
  std::vector<uint8_t> map = free;
  CHECK(cc::borrow_textures(sp, "dm4", map) == 2);
  CHECK_MSG(seen(map) == "wall=10 floor=20 ", seen(map));
  ge::test::clear_dir(dir);
}
