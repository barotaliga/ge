// THE SEARCH PATH: a base game directory and a mod over it, built on disk from our own fixture
// archives. The packs mount in number order (pak10 after pak2), then other packs, pk3s and pk3dirs
// in name order, then the loose files over every archive, and the mod over the base; names are
// found whatever their case and separators; a pack's file is a view, a loose one is read from disk;
// a lookup allocates nothing; a damaged archive is refused naming it; and the whole table (each
// name, the source that wins it, its size and a digest of its bytes) is held golden
// (tests/golden/vfs_search.txt).
//
// A deliberate change moves the golden: rewrite it with
// `GE_GOLDEN_WRITE=1 build/<preset>/tests/vfs_search_test` and say why in the PR.
//
// ge:summary Test: game directories, archive order, loose files over archives, the mod over the
// ge:summary base, case-blind lookup without allocation, a damaged archive, the golden file table
// ge:keywords test vfs search-path gamedir pak pk3 pk3dir loose override find golden allocation
// ge:skill vfs testing
// test-links: ge_prof_alloc
#include <algorithm>
#include <cstddef>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <optional>
#include <span>
#include <string>
#include <utility>
#include <vector>

#include "check.hpp"
#include "golden.hpp"
#include "prof/memory.hpp"
#include "temp_dir.hpp"
#include "vfs/pak.hpp"
#include "vfs/search.hpp"
#include "vfs/zip.hpp"

namespace {

namespace fs = std::filesystem;
namespace vfs = ge::vfs;

constexpr const char* kGolden = "tests/golden/vfs_search.txt";
using Files = std::vector<std::pair<std::string, std::vector<uint8_t>>>;

bool env_set(const char* name) {
#ifdef _MSC_VER
  char* v = nullptr;
  size_t n = 0;
  const bool set = _dupenv_s(&v, &n, name) == 0 && v != nullptr;
  std::free(v);
  return set;
#else
  return std::getenv(name) != nullptr;
#endif
}

std::vector<uint8_t> text(const std::string& s) { return {s.begin(), s.end()}; }

void put(const fs::path& p, const std::vector<uint8_t>& bytes) {
  fs::create_directories(p.parent_path());
  std::ofstream(p, std::ios::binary)
      .write(reinterpret_cast<const char*>(bytes.data()), std::streamsize(bytes.size()));
}

void put_pak(const fs::path& p, const Files& files) {
  std::vector<uint8_t> b;
  std::string error;
  CHECK_MSG(vfs::write_pak(files, &b, &error), error);
  put(p, b);
}

// The fixture: <tmp>/base and <tmp>/mod.
fs::path fixture() {
  const fs::path root = fs::temp_directory_path() / "ge_vfs_search_test";
  ge::test::clear_dir(root);
  const fs::path base = root / "base", mod = root / "mod";
  put_pak(base / "pak0.pak",
          {{"a.txt", text("pak0")}, {"b.txt", text("pak0")}, {"gfx/palette.lmp", text("palette")}});
  put_pak(base / "pak1.pak", {{"b.txt", text("pak1")}, {"maps/C.bsp", text("pak1 map")}});
  put_pak(base / "pak2.pak", {{"e.txt", text("pak2")}});
  put_pak(base / "pak10.pak", {{"e.txt", text("pak10")}});
  put(base / "b.pk3", vfs::write_stored_zip({{"d.txt", text("b.pk3")}, {"f.txt", text("b.pk3")}}));
  put(base / "a.pk3dir" / "d.txt", text("a.pk3dir"));
  put(base / "a.pk3dir" / "g" / "h.txt", text("a.pk3dir deep"));
  put(base / "A.txt", text("loose"));
  put(base / "sound" / "Door.wav", text("loose wav"));
  put_pak(mod / "pak0.pak", {{"b.txt", text("mod")}, {"m.txt", text("mod pak0")}});
  put_pak(mod / "misc.pak", {{"m.txt", text("misc.pak")}, {"qwprogs.dat", text("misc progs")}});
  put_pak(mod / "_set_aside.pak", {{"u.txt", text("set aside")}});  // `_`: never mounted
  put(mod / "progs.dat", text("mod progs"));
  return root;
}

vfs::SearchPath mounted(const fs::path& root) {
  vfs::SearchPath sp;
  std::string error;
  CHECK_MSG(vfs::add_game(&sp, root.string(), "base", &error), error);
  CHECK_MSG(vfs::add_game(&sp, root.string(), "mod", &error), error);
  return sp;
}

std::string contents(const vfs::SearchPath& sp, const char* path) {
  const vfs::FileRef* f = vfs::find(sp, path);
  if (!f) return "<none>";
  std::vector<uint8_t> b;
  std::string error;
  if (!vfs::read(sp, *f, &b, &error)) return "<" + error + ">";
  return {b.begin(), b.end()};
}

uint64_t fnv(const std::vector<uint8_t>& b) {
  uint64_t h = 0xcbf29ce484222325ull;
  for (uint8_t x : b) h = (h ^ x) * 0x100000001b3ull;
  return h;
}

}  // namespace

TEST(a_file_written_after_the_mount_is_added_over_everything) {
  const fs::path root = fixture();
  vfs::SearchPath sp = mounted(root);
  put(root / "mod" / "skins" / "new.pcx", text("downloaded"));
  put(root / "mod" / "a.txt", text("downloaded a"));
  CHECK(contents(sp, "skins/new.pcx") == "<none>");  // listed at the mount: not seen yet
  std::string error;
  CHECK_MSG(vfs::add_file(&sp, (root / "mod").string(), "skins/new.pcx", "mod", &error), error);
  CHECK_MSG(vfs::add_file(&sp, (root / "mod").string(), "a.txt", "mod", &error), error);
  CHECK(contents(sp, "skins/new.pcx") == "downloaded");
  CHECK(contents(sp, "Skins\\NEW.pcx") == "downloaded");
  CHECK(contents(sp, "a.txt") == "downloaded a");  // over the loose file mounted before
  bool listed = false;
  for (const vfs::Listed& l : vfs::list(sp)) listed = listed || l.name == "skins/new.pcx";
  CHECK(listed);
  CHECK(!vfs::add_file(&sp, (root / "mod").string(), "nothere.pcx", "mod", &error));
  CHECK(error.find("nothere.pcx") != std::string::npos);
}

// Two search paths over one game hold its archives once, and an archive replaced on disk is the new
// one to the next mount while the first keeps what it opened.
TEST(search_paths_over_the_same_archives_share_their_bytes) {
  const fs::path root = fixture();
  const vfs::SearchPath one = mounted(root);
  {
    const vfs::SearchPath two = mounted(root);
    const auto a = vfs::view(one, *vfs::find(one, "gfx/palette.lmp"));
    const auto b = vfs::view(two, *vfs::find(two, "gfx/palette.lmp"));
    CHECK(!a.empty());
    CHECK(a.data() == b.data());
  }
  put_pak(root / "new.pak", {{"e.txt", text("replaced")}, {"n.txt", text("new")}});
  fs::rename(root / "new.pak", root / "base" / "pak10.pak");
  CHECK(contents(mounted(root), "e.txt") == "replaced");
  CHECK(contents(one, "e.txt") == "pak10");
}

TEST(each_name_is_won_by_the_last_source_mounted) {
  const fs::path root = fixture();
  const vfs::SearchPath sp = mounted(root);
  CHECK(contents(sp, "a.txt") == "loose");  // loose over pak0
  CHECK(contents(sp, "b.txt") == "mod");    // the mod over the base
  CHECK(contents(sp, "e.txt") == "pak10");  // pak10 after pak2: numbers, not names
  CHECK(contents(sp, "d.txt") == "b.pk3");  // b.pk3 after a.pk3dir: name order
  CHECK(contents(sp, "g/h.txt") == "a.pk3dir deep");
  CHECK(contents(sp, "f.txt") == "b.pk3");
  CHECK(contents(sp, "progs.dat") == "mod progs");
  CHECK(contents(sp, "m.txt") == "misc.pak");  // an unnumbered pack after the numbered ones
  CHECK(contents(sp, "qwprogs.dat") == "misc progs");
  CHECK(contents(sp, "missing.txt") == "<none>");
  CHECK(contents(sp, "u.txt") == "<none>");  // in a pack turned off by its `_`
  // The archives themselves and the pk3dir's own files are not loose files.
  CHECK(vfs::find(sp, "pak0.pak") == nullptr);
  CHECK(vfs::find(sp, "misc.pak") == nullptr);
  CHECK(vfs::find(sp, "a.pk3dir/d.txt") == nullptr);
}

// A copy another source hides is still found among the sources mounted before it.
// One thing kept under any of several names: the mod's wins over the base's whatever its ending,
// and in one source the name liked best.
TEST(find_any_takes_the_name_mounted_last) {
  vfs::SearchPath sp;
  std::string error;
  for (const Files& files : {Files{{"music/a.wav", text("base")}, {"music/b.wav", text("b")}},
                             Files{{"music/a.ogg", text("mod")}, {"music/a.mp3", text("mod 2")}}}) {
    std::vector<uint8_t> b;
    CHECK(vfs::write_pak(files, &b, &error));
    CHECK_MSG(vfs::add_archive(&sp, "p.pak", std::move(b), "g", &error), error);
  }
  const vfs::FileRef* f = nullptr;
  const std::vector<std::string> a = {"music/A.wav", "music/a.ogg", "music/a.mp3"};
  CHECK(vfs::find_any(sp, a, &f) == 1 && f && f->source == 1);
  CHECK(vfs::find_any(sp, std::vector<std::string>{"music/b.ogg", "music/b.wav"}, &f) == 1);
  CHECK(vfs::find_any(sp, std::vector<std::string>{"c.wav"}, &f) == -1 && !f);
}

TEST(find_below_finds_the_copy_a_later_source_hides) {
  vfs::SearchPath sp;
  std::string error;
  std::vector<uint8_t> under, over;
  CHECK(
      vfs::write_pak({{"Sound/Gasp.wav", text("under")}, {"only.txt", text("u")}}, &under, &error));
  CHECK(vfs::write_pak({{"sound/gasp.wav", text("over")}}, &over, &error));
  CHECK(vfs::add_archive(&sp, "under.pak", under, "base", &error));
  CHECK(vfs::add_archive(&sp, "over.pak", over, "base", &error));
  CHECK(contents(sp, "sound/gasp.wav") == "over");
  const std::optional<vfs::FileRef> hidden = vfs::find_below(sp, "SOUND\\gasp.wav", 1);
  CHECK(hidden.has_value());
  std::vector<uint8_t> bytes;
  if (hidden) CHECK(vfs::read(sp, *hidden, &bytes, &error) && bytes == text("under"));
  CHECK(!vfs::find_below(sp, "missing.txt", 2).has_value());
  const std::optional<vfs::FileRef> top = vfs::find_below(sp, "sound/gasp.wav", 2);
  CHECK(top.has_value() && top->source == 1);  // all of them: the winner's
  CHECK(!vfs::find_below(sp, "only.txt", 0).has_value());
}

// A shut source is passed over by every lookup, its bytes and number kept, until opened again.
TEST(a_shut_source_is_passed_over_until_it_is_opened_again) {
  vfs::SearchPath sp;
  std::string error;
  std::vector<uint8_t> under, over;
  CHECK(vfs::write_pak({{"a.txt", text("under")}}, &under, &error));
  CHECK(vfs::write_pak({{"a.txt", text("over")}, {"b.txt", text("b")}}, &over, &error));
  CHECK(vfs::add_archive(&sp, "under.pak", under, "base", &error));
  CHECK(vfs::add_archive(&sp, "over.pak", over, "base", &error));
  CHECK(!vfs::shut_sources(&sp, {}));  // nothing to change
  CHECK(vfs::shut_sources(&sp, {false, true}));
  CHECK(contents(sp, "a.txt") == "under" && contents(sp, "b.txt") == "<none>");
  CHECK(vfs::list(sp).size() == 1 && sp.files == 1 && sp.sources.size() == 2);
  CHECK(!vfs::find_below(sp, "b.txt", 2).has_value());
  CHECK(!vfs::shut_sources(&sp, {false, true}));
  // One mounted meanwhile is open.
  CHECK(vfs::add_archive(&sp, "again.pak", over, "base", &error));
  CHECK(contents(sp, "b.txt") == "b");
  CHECK(vfs::shut_sources(&sp, {}));
  CHECK(contents(sp, "a.txt") == "over" && sp.files == 2);
}

// An archive mounts the archives in its own top folder over itself, in the order a game directory
// mounts its own, and theirs in turn; a map's pack, an archive turned off, one in a folder and a
// file that only looks like an archive are left alone.
TEST(an_archive_mounts_the_archives_inside_it) {
  std::string error;
  const auto pak = [&](const Files& files) {
    std::vector<uint8_t> b;
    CHECK_MSG(vfs::write_pak(files, &b, &error), error);
    return b;
  };
  const std::vector<uint8_t> deepest = pak({{"deep.txt", text("deepest")}});
  const std::vector<uint8_t> pak2 = pak({{"a.txt", text("pak2")}, {"b.txt", text("pak2")}});
  const std::vector<uint8_t> pak10 =
      pak({{"a.txt", text("pak10")}, {"inner.pak", deepest}, {"n.txt", text("pak10")}});
  const std::vector<uint8_t> extras =
      vfs::write_stored_zip({{"a.txt", text("extras")}, {"sound/x.wav", text("extras wav")}});
  const std::vector<uint8_t> off = pak({{"a.txt", text("off")}, {"off.txt", text("off")}});
  const std::vector<uint8_t> in_folder = pak({{"folder.txt", text("in a folder")}});
  const std::vector<uint8_t> map_pack =
      pak({{"maps/2forts5.bsp", text("the map")}, {"sound/fort.wav", text("fort")}});
  const std::vector<uint8_t> outer = pak({{"a.txt", text("outer")},
                                          {"o.txt", text("outer")},
                                          {"PAK10.PAK", pak10},
                                          {"pak2.pak", pak2},
                                          {"extras.pk3", extras},
                                          {"_off.pak", off},
                                          {"stuff/more.pak", in_folder},
                                          {"2forts5.pak", map_pack},
                                          {"broken.pak", text("PACKnot one at all")}});
  vfs::SearchPath sp;
  CHECK_MSG(vfs::add_archive(&sp, "all.pak", outer, "base", &error), error);
  CHECK(contents(sp, "o.txt") == "outer");
  CHECK(contents(sp, "b.txt") == "pak2");  // an inner archive's file by its plain name
  CHECK(contents(sp, "n.txt") == "pak10");
  CHECK(contents(sp, "a.txt") == "extras");  // unnumbered over pak10 over pak2 over the outer
  CHECK(contents(sp, "Sound\\X.wav") == "extras wav");
  CHECK(contents(sp, "deep.txt") == "deepest");  // an inner archive's own inner archive
  CHECK(contents(sp, "off.txt") == "<none>");
  CHECK(contents(sp, "folder.txt") == "<none>");        // only the top folder's archives
  CHECK(vfs::find(sp, "stuff/more.pak") != nullptr);    // still a file
  CHECK(contents(sp, "maps/2forts5.bsp") == "<none>");  // a map's pack waits for its map
  CHECK(contents(sp, "sound/fort.wav") == "<none>");
  CHECK(vfs::find(sp, "2forts5.pak") != nullptr);
  CHECK(contents(sp, "broken.pak") == "PACKnot one at all");  // no archive: a plain file
  const vfs::FileRef* b = vfs::find(sp, "b.txt");
  CHECK(b != nullptr && sp.sources[b->source].path == "all.pak/pak2.pak");
  const vfs::FileRef* deep = vfs::find(sp, "deep.txt");
  CHECK(deep != nullptr && sp.sources[deep->source].path == "all.pak/PAK10.PAK/inner.pak");

  // An archive later mounted still wins over everything inside an earlier one.
  CHECK(vfs::add_archive(&sp, "later.pak", pak({{"a.txt", text("later")}}), "base", &error));
  CHECK(contents(sp, "a.txt") == "later");

  // Archives nested deeper than the limit stop being followed; nothing loops.
  std::vector<uint8_t> nest = pak({{"level.txt", text("0")}});
  for (int i = 1; i <= 8; ++i) {
    nest = pak({{"level" + std::to_string(i) + ".txt", text("x")}, {"in.pak", nest}});
  }
  vfs::SearchPath deep_sp;
  CHECK_MSG(vfs::add_archive(&deep_sp, "nest.pak", nest, "base", &error), error);
  CHECK(contents(deep_sp, "level8.txt") == "x");
  CHECK(contents(deep_sp, "level5.txt") == "x");
  CHECK(contents(deep_sp, "level4.txt") == "x");  // four deep
  CHECK(contents(deep_sp, "level3.txt") == "<none>");
  CHECK(deep_sp.sources.size() == 5);
}

TEST(a_layout_with_archives_over_loose_ranks_as_its_game_does) {
  const fs::path root = fs::temp_directory_path() / "ge_vfs_search_layout";
  ge::test::clear_dir(root);
  const fs::path g = root / "g";
  put_pak(g / "pak0.pak", {{"a.txt", text("pak0")}, {"b.txt", text("pak0")}});
  put_pak(g / "pak2.pak", {{"b.txt", text("pak2")}});
  put_pak(g / "pak_x.pak", {{"c.txt", text("pak_x")}});  // `pak` with no digit: by name
  put_pak(g / "_off.pak", {{"e.txt", text("_off")}});    // `_`: turned off
  put(g / "z.pkz", vfs::write_stored_zip({{"b.txt", text("z.pkz")}, {"d.txt", text("z.pkz")}}));
  put(g / "a.txt", text("loose"));
  put(g / "c.txt", text("loose"));
  put(g / "e.txt", text("loose"));
  vfs::GameLayout layout;
  layout.archives_over_loose = true;
  layout.pak_prefix = true;
  layout.zip_endings = {".pkz", ".pk3"};
  const std::vector<std::string> order = vfs::game_archives(root.string(), "g", layout);
  CHECK(order.size() == 4 && fs::path(order[0]).filename() == "pak0.pak" &&
        fs::path(order[1]).filename() == "pak2.pak" &&
        fs::path(order[2]).filename() == "pak_x.pak" && fs::path(order[3]).filename() == "z.pkz");
  vfs::SearchPath sp;
  std::string error;
  CHECK_MSG(vfs::add_game(&sp, root.string(), "g", &error, layout), error);
  CHECK(contents(sp, "a.txt") == "pak0");   // a pack over the loose file
  CHECK(contents(sp, "b.txt") == "z.pkz");  // an unnumbered archive over every numbered one
  CHECK(contents(sp, "c.txt") == "pak_x");
  CHECK(contents(sp, "e.txt") == "loose");  // a loose file no archive mounted holds
  // One file read out of a pack without reading the pack whole.
  std::vector<uint8_t> one;
  CHECK_MSG(vfs::read_from_pack((g / "pak2.pak").string(), "B.TXT", &one, &error), error);
  CHECK(std::string(one.begin(), one.end()) == "pak2");
  CHECK(!vfs::read_from_pack((g / "pak2.pak").string(), "a.txt", &one, &error));
  CHECK(!vfs::read_from_pack((g / "a.txt").string(), "a.txt", &one, &error));
  // The same out of a zip, whatever its ending.
  CHECK_MSG(vfs::read_from_pack((g / "z.pkz").string(), "B.TXT", &one, &error), error);
  CHECK(std::string(one.begin(), one.end()) == "z.pkz");
  CHECK(vfs::read_from_pack((g / "z.pkz").string(), "d.txt", nullptr, &error));
  CHECK(!vfs::read_from_pack((g / "z.pkz").string(), "a.txt", &one, &error));
  CHECK_MSG(error.find("z.pkz") != std::string::npos && error.find("a.txt") != std::string::npos,
            error);
  // Whether the folder holds a file, nothing mounted: a pack's directory, a zip, a loose file.
  CHECK(vfs::read_from_pack((g / "pak2.pak").string(), "b.txt", nullptr, &error));
  CHECK(vfs::game_has_file(root.string(), "g", "B.TXT", layout));
  CHECK(vfs::game_has_file(root.string(), "g", "d.txt", layout));
  CHECK(vfs::game_has_file(root.string(), "g", "E.txt", layout));
  CHECK(!vfs::game_has_file(root.string(), "g", "f.txt", layout));
  CHECK(!vfs::game_has_file(root.string(), "none", "a.txt", layout));
  ge::test::clear_dir(root);
}

TEST(a_layout_puts_the_archives_of_a_prefix_over_all_the_others) {
  const fs::path root = fs::temp_directory_path() / "ge_vfs_search_top";
  ge::test::clear_dir(root);
  const fs::path g = root / "g";
  const auto zip = [&g](const char* name, const std::vector<std::string>& files) {
    Files held;
    for (const std::string& f : files) held.emplace_back(f, text(name));
    put(g / name, vfs::write_stored_zip(held));
  };
  zip("MP_pak0.pk3", {"shared.txt", "both.txt"});
  zip("mp_pak5.pk3", {"both.txt"});
  zip("pak0.pk3", {"shared.txt", "both.txt", "base.txt"});
  zip("sp_pak1.pk3", {"shared.txt", "single.txt"});
  zip("z_extra.pk3", {"shared.txt"});
  put_pak(g / "pak7.pak", {{"shared.txt", text("pak7.pak")}});
  put(g / "mp_dir.pk3dir" / "dir.txt", text("mp_dir.pk3dir"));
  put(g / "z_other.pk3dir" / "dir.txt", text("z_other.pk3dir"));
  const auto names = [&root](const vfs::GameLayout& layout) {
    std::string out;
    for (const std::string& at : vfs::game_archives(root.string(), "g", layout))
      out += fs::path(at).filename().string() + " ";
    return out;
  };
  // Nothing said: the numbered pack, then every other by name, so `pak0` wins over `mp_pak0`.
  vfs::GameLayout layout;
  CHECK_MSG(names(layout) ==
                "pak7.pak mp_dir.pk3dir MP_pak0.pk3 mp_pak5.pk3 pak0.pk3 sp_pak1.pk3 "
                "z_extra.pk3 z_other.pk3dir ",
            names(layout));

  layout.off_prefixes = {"sp_"};
  layout.top_prefixes = {"mp_"};
  const std::string order =
      "pak7.pak pak0.pk3 z_extra.pk3 z_other.pk3dir mp_dir.pk3dir MP_pak0.pk3 mp_pak5.pk3 ";
  CHECK_MSG(names(layout) == order, names(layout));
  vfs::SearchPath sp;
  std::string error;
  CHECK_MSG(vfs::add_game(&sp, root.string(), "g", &error, layout), error);
  CHECK(contents(sp, "shared.txt") == "MP_pak0.pk3");  // over `pak0`, `pak7` and `z_extra`
  CHECK(contents(sp, "both.txt") == "mp_pak5.pk3");    // by name among themselves
  CHECK(contents(sp, "base.txt") == "pak0.pk3");       // a file only a lower archive holds
  CHECK(contents(sp, "dir.txt") == "mp_dir.pk3dir");   // an unpacked zip ranks as its zip would
  CHECK(vfs::find(sp, "single.txt") == nullptr);       // left out

  // Over the numbered ones of the other numbering too, and an archive both lists name is off.
  layout.pak_prefix = true;
  layout.top_prefixes = {"pak0", "sp_"};
  CHECK_MSG(names(layout) ==
                "pak7.pak mp_dir.pk3dir MP_pak0.pk3 mp_pak5.pk3 z_extra.pk3 "
                "z_other.pk3dir pak0.pk3 ",
            names(layout));
  ge::test::clear_dir(root);
}

TEST(a_start_config_is_read_out_of_an_install_of_zips) {
  const fs::path root = fs::temp_directory_path() / "ge_vfs_search_zip_config";
  ge::test::clear_dir(root);
  const fs::path g = root / "main";
  put(g / "pak0.pk3",
      vfs::write_stored_zip({{"default.cfg", text("bind f +use")}, {"maps/a.bsp", text("map")}}));
  put(g / "sp_pak1.pk3", vfs::write_stored_zip({{"Default.cfg", text("bind f +activate")}}));
  put(g / "sp_pak2.pk3", vfs::write_stored_zip({{"maps/b.bsp", text("map")}}));
  // The highest archive that holds it answers, nothing mounted, as the mounted path would.
  const std::vector<std::string> order = vfs::game_archives(root.string(), "main");
  CHECK(order.size() == 3);
  std::vector<uint8_t> cfg;
  std::string error;
  bool read = false;
  for (size_t i = order.size(); i-- > 0 && !read;)
    read = vfs::read_from_pack(order[i], "default.cfg", &cfg, &error);
  CHECK_MSG(read, error);
  CHECK(std::string(cfg.begin(), cfg.end()) == "bind f +activate");
  vfs::SearchPath sp;
  CHECK_MSG(vfs::add_game(&sp, root.string(), "main", &error), error);
  CHECK(contents(sp, "default.cfg") == "bind f +activate");
  ge::test::clear_dir(root);
}

TEST(names_are_found_whatever_their_case_and_separators) {
  const vfs::SearchPath sp = mounted(fixture());
  CHECK(contents(sp, "MAPS\\c.BSP") == "pak1 map");
  CHECK(contents(sp, "sound/door.wav") == "loose wav");
  const vfs::FileRef* f = vfs::find(sp, "maps/c.bsp");
  CHECK(f != nullptr);
  if (f) CHECK(vfs::stored_name(sp, *f) == "maps/C.bsp");
}

TEST(a_pack_file_is_a_view_and_a_loose_one_is_read_from_disk) {
  const vfs::SearchPath sp = mounted(fixture());
  const vfs::FileRef* pal = vfs::find(sp, "gfx/palette.lmp");
  CHECK(pal != nullptr);
  if (pal) {
    const std::span<const uint8_t> v = vfs::view(sp, *pal);
    CHECK(std::string(v.begin(), v.end()) == "palette");
    CHECK(pal->size == 7);
  }
  const vfs::FileRef* loose = vfs::find(sp, "a.txt");
  CHECK(loose != nullptr);
  if (loose) CHECK(vfs::view(sp, *loose).empty());
}

TEST(a_lookup_allocates_nothing) {
  ge::prof::count_allocations();
  const vfs::SearchPath sp = mounted(fixture());
  const char* names[] = {"a.txt", "MAPS/C.BSP", "g/h.txt", "missing", "sound\\Door.wav"};
  CHECK(ge::prof::allocations().counting);
  const int64_t before = ge::prof::allocations().count;
  size_t found = 0;
  for (int k = 0; k < 1000; ++k) {
    for (const char* n : names) found += vfs::find(sp, n) != nullptr;
  }
  CHECK(ge::prof::allocations().count == before);
  CHECK(found == 4000);
}

TEST(a_damaged_archive_is_refused_naming_it) {
  const fs::path root = fixture();
  put(root / "base" / "pak3.pak", text("PACK but nothing after"));
  vfs::SearchPath sp;
  std::string error;
  CHECK(!vfs::add_game(&sp, root.string(), "base", &error));
  CHECK(error.find("pak3.pak") != std::string::npos);
  CHECK(error.find("next") != std::string::npos || error.find("skill") != std::string::npos);
  CHECK(!vfs::add_game(&sp, root.string(), "nowhere", &error));
  CHECK(error.find("nowhere") != std::string::npos);
}

TEST(the_file_table_holds_golden) {
  const fs::path root = fixture();
  const vfs::SearchPath sp = mounted(root);
  std::string table = "# name source size digest (vfs_search_test)\n";
  for (const vfs::Listed& l : vfs::list(sp)) {
    std::vector<uint8_t> b;
    std::string error;
    CHECK(vfs::read(sp, l.ref, &b, &error));
    const fs::path src = fs::path(sp.sources[l.ref.source].path).lexically_relative(root);
    char row[64];
    std::snprintf(row, sizeof row, " %llu %016llx\n", static_cast<unsigned long long>(l.ref.size),
                  static_cast<unsigned long long>(fnv(b)));
    table += std::string(l.name) + " " + src.generic_string() + row;
  }
  if (env_set("GE_GOLDEN_WRITE")) {
    std::ofstream(ge::test::root_path(kGolden)) << table;
    std::printf("  wrote %s\n", kGolden);
    return;
  }
  std::vector<std::vector<std::string>> rows;
  for (const auto& w : ge::test::golden_words(kGolden)) rows.push_back(w);
  std::vector<std::vector<std::string>> now;
  size_t at = table.find('\n') + 1;
  while (at < table.size()) {
    const size_t end = table.find('\n', at);
    std::vector<std::string> words;
    size_t w = at;
    while (w < end) {
      const size_t sp_at = std::min(table.find(' ', w), end);
      words.push_back(table.substr(w, sp_at - w));
      w = sp_at + 1;
    }
    now.push_back(words);
    at = end + 1;
  }
  CHECK(rows == now);
}

// A zip entry stored deflated is handed out as the stream it lies as, for a peer that inflates it
// itself; a stored entry, a pack's file or a loose one is not.
TEST(a_deflated_entry_is_handed_out_as_its_stream) {
  vfs::SearchPath sp;
  vfs::Source& z = sp.sources.emplace_back();
  z.kind = vfs::SourceKind::zip;
  z.bytes = ge::core::FileBytes(std::vector<uint8_t>{1, 2, 3, 4, 5, 6, 7, 8});
  z.zip.entries.push_back(
      {.name = "a.txt", .method = 8, .crc = 0, .packed = 4, .size = 9, .data = 2});
  z.zip.entries.push_back(
      {.name = "b.txt", .method = 0, .crc = 0, .packed = 4, .size = 4, .data = 0});
  z.zip.entries.push_back(
      {.name = "c.txt", .method = 8, .crc = 0, .packed = 9, .size = 9, .data = 2});
  std::span<const uint8_t> got;
  CHECK(vfs::deflated(sp, {0, 0, 9}, &got) && got.size() == 4 && got[0] == 3 && got[3] == 6);
  CHECK(!vfs::deflated(sp, {0, 1, 4}, &got));  // stored
  CHECK(!vfs::deflated(sp, {0, 2, 9}, &got));  // past the archive's end
  CHECK(!vfs::deflated(sp, {1, 0, 9}, &got));  // no such source
}

TEST(an_archive_read_by_place_is_the_archive_in_memory) {
  const Files files = {{"maps/a.bsp", {1, 2, 3}}, {"sound/b.wav", {4, 5}}};
  std::vector<uint8_t> pak;
  std::string error;
  CHECK(vfs::write_pak(files, &pak, &error));
  const std::vector<uint8_t> zip = vfs::write_stored_zip(files);
  for (const std::vector<uint8_t>* whole : {&std::as_const(pak), &zip}) {
    const auto from = [whole](uint64_t at, std::span<uint8_t> out) {
      if (at > whole->size() || out.size() > whole->size() - at) return false;
      std::copy_n(whole->begin() + static_cast<std::ptrdiff_t>(at), out.size(), out.begin());
      return true;
    };
    vfs::SearchPath sp;
    CHECK(vfs::add_archive_from(&sp, whole == &pak ? "p.pak" : "p.pk3", from, whole->size(), "",
                                &error));
    const vfs::FileRef* f = vfs::find(sp, "SOUND/b.wav");
    std::vector<uint8_t> got;
    CHECK(f != nullptr && vfs::read(sp, *f, &got, &error) && got == files[1].second);
    CHECK(vfs::view(sp, *f).empty());
    CHECK(vfs::stored_name(sp, *f) == "sound/b.wav");
    // Cut short, it is refused as it is mounted.
    CHECK(!vfs::add_archive_from(&sp, whole == &pak ? "q.pak" : "q.pk3", from, whole->size() - 1,
                                 "", &error));
  }
}
