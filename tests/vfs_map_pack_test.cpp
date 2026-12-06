// MAP PACKS: the pack's name beside its map, the stem of a pack's name, a pack mounted on its own
// only when it holds its map, and the writer: the map first and the rest by name, a pack archive
// while every path fits and a zip past that, the same bytes from the same files in any order,
// written whole into the game folder.
//
// ge:summary Test: a map pack's names, its mount, the order and kind written, the file on disk
// ge:keywords test vfs map-pack map_pack open_map_pack build_map_pack write_map_pack
// ge:skill vfs testing
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

#include "check.hpp"
#include "temp_dir.hpp"
#include "vfs/lha.hpp"
#include "vfs/lzma.hpp"
#include "vfs/map_pack.hpp"
#include "vfs/rar.hpp"
#include "vfs/tar.hpp"
#include "vfs/unpack.hpp"
#include "vfs/zip.hpp"

namespace {

namespace fs = std::filesystem;
namespace vfs = ge::vfs;

std::vector<uint8_t> text(const std::string& s) { return {s.begin(), s.end()}; }

vfs::NamedFiles fixture() {
  return {{"sound/Ambience/wind.wav", text("wind")},
          {"maps/Keep.bsp", text("the map")},
          {"progs/flag.mdl", text("flag")},
          {"SOUND/ambience/WIND.wav", text("a second copy, dropped")}};
}

}  // namespace

TEST(a_pack_is_named_beside_its_map) {
  CHECK(vfs::map_pack_name("maps/2forts5.bsp", ".pak") == "maps/2forts5.pak");
  CHECK(vfs::map_pack_name("maps/a.b.bsp", ".pk3") == "maps/a.b.pk3");
  CHECK(vfs::map_pack_name("maps/noending", ".pak").empty());
  CHECK(vfs::map_pack_name("maps/.bsp", ".pak").empty());
  CHECK(vfs::map_pack_stem("maps/2forts5.pak") == "maps/2forts5");
  CHECK(vfs::map_pack_stem("maps/2forts5.PK3") == "maps/2forts5");
  CHECK(vfs::map_pack_stem("maps/2forts5.pkz") == "maps/2forts5");
  CHECK(vfs::map_pack_stem("maps/2forts5.tar.gz") == "maps/2forts5");
  CHECK(vfs::map_pack_stem("maps/2forts5.gz") == "maps/2forts5");
  CHECK(vfs::map_pack_stem("maps/2forts5.7z") == "maps/2forts5");
  CHECK(vfs::map_pack_stem("maps/2forts5.bsp").empty());
  CHECK(vfs::map_pack_stem(".pak").empty());
}

TEST(the_map_is_first_and_the_rest_by_name_whatever_the_order_given) {
  std::vector<uint8_t> a, b;
  bool zip = true;
  std::string error;
  CHECK_MSG(vfs::build_map_pack(fixture(), "maps/keep.bsp", &a, &zip, &error), error);
  CHECK(!zip);
  vfs::NamedFiles turned = fixture();
  std::swap(turned[0], turned[2]);
  CHECK(vfs::build_map_pack(turned, "MAPS/KEEP.BSP", &b, nullptr, &error));
  CHECK(a == b);
  vfs::Pak pak;
  CHECK(vfs::read_pak(a, &pak, &error));
  CHECK(pak.entries.size() == 3);
  if (pak.entries.size() == 3) {
    CHECK(pak.entries[0].path == "maps/keep.bsp");
    CHECK(pak.entries[1].path == "progs/flag.mdl");
    CHECK(pak.entries[2].path == "sound/ambience/wind.wav");
    const std::span<const uint8_t> wind = vfs::pak_file(a, pak.entries[2]);
    CHECK(std::string(wind.begin(), wind.end()) == "wind");
  }
}

TEST(a_path_too_long_for_a_pack_makes_a_zip) {
  vfs::NamedFiles files = fixture();
  files.emplace_back("textures/" + std::string(60, 'x') + ".png", text("long"));
  std::vector<uint8_t> bytes;
  bool zip = false;
  std::string error;
  CHECK(vfs::build_map_pack(files, "maps/keep.bsp", &bytes, &zip, &error));
  CHECK(zip);
  vfs::SearchPath sp;
  CHECK_MSG(vfs::open_map_pack("keep.pk3", bytes, "maps/keep.bsp", &sp, &error), error);
  CHECK(sp.files == 4);
}

TEST(a_pack_without_its_map_is_not_a_map_pack) {
  std::vector<uint8_t> bytes;
  std::string error;
  CHECK(
      !vfs::build_map_pack({{"sound/a.wav", text("a")}}, "maps/keep.bsp", &bytes, nullptr, &error));
  CHECK(error.find("maps/keep.bsp") != std::string::npos);
  CHECK(vfs::build_map_pack(fixture(), "maps/keep.bsp", &bytes, nullptr, &error));
  vfs::SearchPath sp;
  error.clear();
  CHECK(!vfs::open_map_pack("maps/other.pak", bytes, "maps/other.bsp", &sp, &error));
  CHECK(error.find("holds no maps/other.bsp") != std::string::npos && sp.sources.empty());
  CHECK(!vfs::open_map_pack("maps/keep.pak", text("not an archive"), "maps/keep.bsp", &sp, &error));
  CHECK(vfs::open_map_pack("maps/keep.pak", bytes, "maps/KEEP.bsp", &sp, &error));
  const vfs::FileRef* flag = vfs::find(sp, "progs/FLAG.mdl");
  CHECK(flag != nullptr && flag->size == 4);
}

TEST(a_pack_is_written_whole_beside_its_map) {
  const fs::path dir = fs::temp_directory_path() / "ge_vfs_map_pack_test";
  ge::test::clear_dir(dir);
  vfs::MapPackWritten w;
  std::string error;
  CHECK_MSG(vfs::write_map_pack(dir.string(), fixture(), "maps/Keep.bsp", &w, &error), error);
  CHECK(fs::path(w.on_disk) == dir / "maps" / "keep.pak");
  CHECK(!w.zip && w.files == 3 && w.bytes == fs::file_size(w.on_disk));
  CHECK(!fs::exists(dir / "maps" / "keep.pak.tmp"));
  // Written again over itself.
  CHECK(vfs::write_map_pack(dir.string(), fixture(), "maps/Keep.bsp", &w, &error));
  std::ifstream in(w.on_disk, std::ios::binary);
  std::vector<uint8_t> bytes{std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
  vfs::SearchPath sp;
  CHECK(vfs::open_map_pack(w.on_disk, bytes, "maps/keep.bsp", &sp, &error));
  ge::test::clear_dir(dir);
}

TEST(every_archive_and_packing_the_engine_reads_is_a_map_pack_too) {
  const vfs::NamedFiles files = {{"maps/keep.bsp", text("the map")}, {"progs/flag.mdl", text("f")}};
  std::string error;
  const auto holds = [&](const char* name, std::vector<uint8_t> bytes, size_t count) {
    vfs::SearchPath sp;
    error.clear();
    CHECK_MSG(vfs::open_map_pack(name, std::move(bytes), "maps/keep.bsp", &sp, &error), error);
    CHECK(sp.files == count);
    const vfs::FileRef* map = vfs::find(sp, "maps/keep.bsp");
    std::vector<uint8_t> got;
    CHECK(map != nullptr && vfs::read(sp, *map, &got, &error) && got == text("the map"));
  };
  holds("maps/keep.zip", vfs::write_stored_zip(files), 2);
  holds("maps/keep.tar.gz", vfs::write_gzip(vfs::write_tar(files)), 2);
  holds("maps/keep.tar", vfs::write_tar(files), 2);
  holds("maps/keep.7z", vfs::write_7z("maps/keep.bsp", text("the map")), 1);
  holds("maps/keep.rar", vfs::write_rar(files), 2);
  holds("maps/keep.lzh", vfs::write_lha(files), 2);
  holds("maps/keep.gz", vfs::write_gzip(text("the map"), "keep.bsp"), 1);
  // Plain bytes that are no archive are refused.
  vfs::SearchPath sp;
  CHECK(!vfs::open_map_pack("maps/keep.zip", text("the map"), "maps/keep.bsp", &sp, &error));
}
