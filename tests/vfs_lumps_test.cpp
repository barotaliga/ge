// The lump archives (engine/vfs/lumps.hpp) on a search path: lumps found by name with the last
// archive winning, by place between markers (inner markers, either spelling, a picture redrawn in
// its place, a range never closed), and as a level's group from one archive; views into the
// archive; a directory listed by place without the rest of the file; a game directory of them, an
// archive shut; every damage refused with the archive, the place and the next action, the search
// path left as it was.
//
// ge:summary Tests: IWAD and PWAD lumps by name, markers and group, and what is refused
// ge:keywords test vfs lumps iwad pwad lump marker level-lumps refuse damaged
// ge:skill vfs testing
#include <algorithm>
#include <filesystem>
#include <fstream>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "check.hpp"
#include "vfs/lumps.hpp"
#include "vfs/search.hpp"

namespace vfs = ge::vfs;
using Kind = vfs::LumpArchiveKind;

namespace {

const vfs::MarkerRange kFloors = {{"F_START", "FF_START"}, {"F_END", "FF_END"}};
constexpr std::string_view kLevel[] = {"THINGS", "LINES", "NODES"};

std::vector<uint8_t> archive(Kind kind, const std::vector<vfs::LumpSource>& lumps) {
  std::vector<uint8_t> out;
  std::string error;
  CHECK_MSG(vfs::write_lumps(kind, lumps, &out, &error), error);
  return out;
}

std::vector<uint8_t> base() {
  return archive(Kind::base, {{"PALETTE", {1, 2, 3}},
                              {"MAP1", {}},
                              {"THINGS", {10}},
                              {"LINES", {11}},
                              {"NODES", {12}},
                              {"MAP2", {}},
                              {"THINGS", {20}},
                              {"LINES", {21}},
                              {"F_START", {}},
                              {"F1_START", {}},
                              {"WATER1", {31}},
                              {"WATER2", {32}},
                              {"F1_END", {}},
                              {"WATER3", {33}},
                              {"F_END", {}},
                              {"TITLE", {40}}});
}

std::vector<uint8_t> patch() {
  return archive(Kind::patch, {{"map1", {}},
                               {"LINES", {51, 52}},
                               {"THINGS", {50}},
                               {"FF_START", {}},
                               {"water2", {62}},
                               {"GRASS", {63}},
                               {"F_END", {}},
                               {"title", {70}}});
}

void mount(vfs::SearchPath* sp, const std::string& name, std::vector<uint8_t> bytes) {
  std::string error;
  CHECK_MSG(vfs::add_archive(sp, name, std::move(bytes), "game", &error), error);
}

int first(const vfs::SearchPath& sp, const vfs::FileRef& ref) {
  const auto bytes = vfs::view(sp, ref);
  CHECK(bytes.size() == ref.size);
  return bytes.empty() ? -1 : bytes[0];
}

int named(const vfs::SearchPath& sp, std::string_view name) {
  const vfs::FileRef* f = vfs::find(sp, name);
  return f ? first(sp, *f) : -2;
}

std::vector<int> firsts(const vfs::SearchPath& sp, const std::vector<vfs::FileRef>& refs) {
  std::vector<int> out;
  out.reserve(refs.size());
  for (const vfs::FileRef& r : refs) out.push_back(first(sp, r));
  return out;
}

std::vector<int> level(const vfs::SearchPath& sp, std::string_view marker) {
  std::vector<int> out;
  for (const auto& r : vfs::lump_group(sp, marker, kLevel)) out.push_back(r ? first(sp, *r) : -1);
  return out;
}

void put(std::vector<uint8_t>& b, size_t at, uint32_t v) {
  for (int k = 0; k < 4; ++k) b[at + size_t(k)] = uint8_t(v >> (8 * k));
}

// Refused both ways it can be read, and the search path still plays what it had.
bool refused(const std::vector<uint8_t>& bytes, const std::string& word) {
  vfs::SearchPath sp;
  mount(&sp, "base.wad", base());
  vfs::LumpDirectory dir;
  std::string error, why;
  const vfs::BytesAt from = [&](uint64_t at, std::span<uint8_t> out) {
    if (at > bytes.size() || out.size() > bytes.size() - at) return false;
    std::copy_n(bytes.begin() + std::ptrdiff_t(at), out.size(), out.begin());
    return true;
  };
  return !vfs::read_lumps(bytes, &dir, &why) && why.find(word) != std::string::npos &&
         !vfs::read_lumps_in(from, bytes.size(), &dir, &error) && error == why &&
         error.find("(skill: vfs)") != std::string::npos &&
         !vfs::add_archive(&sp, "bad.wad", bytes, "game", &error) &&
         error.find("bad.wad: ") != std::string::npos && sp.sources.size() == 1 &&
         named(sp, "title") == 40;
}

}  // namespace

TEST(the_last_lump_of_a_name_wins_in_any_case) {
  vfs::SearchPath sp;
  mount(&sp, "base.wad", base());
  CHECK(sp.sources[0].kind == vfs::SourceKind::lumps && sp.sources[0].lumps.kind == Kind::base);
  CHECK(named(sp, "title") == 40);
  CHECK(named(sp, "THINGS") == 20);  // the later one of two
  mount(&sp, "patch.wad", patch());
  CHECK(sp.sources[1].lumps.kind == Kind::patch);
  CHECK(named(sp, "TITLE") == 70 && named(sp, "MAP1") == -1 && named(sp, "NONE") == -2);
  CHECK(vfs::stored_name(sp, *vfs::find(sp, "TITLE")) == "title");
  const auto under = vfs::find_below(sp, "THINGS", 1);
  CHECK(under && first(sp, *under) == 20);
  const auto palette = vfs::view(sp, *vfs::find(sp, "palette"));
  CHECK(palette.size() == 3 && palette.data() == sp.sources[0].bytes.data() + 12);
  CHECK(vfs::shut_sources(&sp, {false, true}));
  CHECK(named(sp, "TITLE") == 40 && level(sp, "MAP1")[0] == 10);
}

TEST(a_range_holds_each_name_once_where_it_was_first_met) {
  vfs::SearchPath sp;
  std::vector<vfs::FileRef> refs;
  std::string error;
  mount(&sp, "base.wad", base());
  CHECK_MSG(vfs::lumps_between(sp, kFloors, &refs, &error), error);
  CHECK((firsts(sp, refs) == std::vector<int>{31, 32, 33}));
  mount(&sp, "patch.wad", patch());
  CHECK_MSG(vfs::lumps_between(sp, kFloors, &refs, &error), error);
  CHECK((firsts(sp, refs) == std::vector<int>{31, 62, 33, 63}));
  mount(&sp, "open.wad", archive(Kind::patch, {{"F_START", {}}, {"SAND", {80}}}));
  CHECK(!vfs::lumps_between(sp, kFloors, &refs, &error));
  CHECK(error.find("open.wad: the marker F_START (lump 0)") != std::string::npos);
  CHECK(refs.size() == 5 && first(sp, refs.back()) == 80);
}

TEST(a_level_is_the_lumps_after_its_marker_from_one_archive) {
  vfs::SearchPath sp;
  mount(&sp, "base.wad", base());
  CHECK((level(sp, "MAP1") == std::vector<int>{10, 11, 12}));
  // MAP2 has no nodes: they are missing, never another level's.
  CHECK((level(sp, "map2") == std::vector<int>{20, 21, -1}));
  mount(&sp, "patch.wad", patch());
  CHECK((level(sp, "MAP1") == std::vector<int>{50, 51, -1}));
  CHECK((level(sp, "MAP2") == std::vector<int>{20, 21, -1}));
  CHECK(level(sp, "MAP9").empty());
  // A member met twice ends the group.
  mount(&sp, "two.wad",
        archive(Kind::patch, {{"MAP3", {}}, {"THINGS", {1}}, {"THINGS", {2}}, {"LINES", {3}}}));
  CHECK((level(sp, "MAP3") == std::vector<int>{1, -1, -1}));
}

TEST(a_damaged_archive_is_refused_and_the_search_path_stays) {
  const std::vector<uint8_t> good = patch();
  const size_t dir = good.size() - size_t{8} * 16;
  vfs::LumpDirectory read;
  std::string error;
  CHECK(!vfs::read_lumps({}, &read, &error) && error.find("no IWAD or PWAD") == 0);
  CHECK(!vfs::read_lumps(std::vector<uint8_t>{'W', 'A', 'D', '2'}, &read, &error));
  CHECK(refused({'I', 'W', 'A', 'D', 0}, "too short"));
  CHECK(refused(std::vector<uint8_t>(good.begin(), good.end() - 1), "runs past"));
  std::vector<uint8_t> b = good;
  put(b, 4, 0xffffffffu);
  CHECK(refused(b, "the directory"));
  b = good;
  put(b, dir + 16, uint32_t(good.size()));
  CHECK(refused(b, "lump 1 (LINES, 2 bytes at byte"));
  b = good;
  put(b, dir, 0xffffffffu);  // an empty lump's offset means nothing
  CHECK_MSG(vfs::read_lumps(b, &read, &error), error);
  CHECK(read.lumps.size() == 8 && vfs::lump_bytes(b, read.lumps[0]).empty());
  std::vector<uint8_t> out;
  CHECK(!vfs::write_lumps(Kind::base, {{"NINECHARS", {}}}, &out, &error));
  CHECK(error.find("over 8 bytes") != std::string::npos);
}

TEST(a_directory_is_listed_by_place_and_a_lump_read_alone) {
  const std::vector<uint8_t> bytes = base();
  uint64_t asked = 0;
  const vfs::BytesAt from = [&](uint64_t at, std::span<uint8_t> out) {
    asked += out.size();
    std::copy_n(bytes.begin() + std::ptrdiff_t(at), out.size(), out.begin());
    return true;
  };
  vfs::LumpDirectory dir;
  std::string error;
  CHECK_MSG(vfs::read_lumps_in(from, bytes.size(), &dir, &error), error);
  CHECK(dir.kind == Kind::base && dir.lumps.size() == 16 && dir.lumps[15].name == "TITLE");
  CHECK(asked == 12 + 16 * 16);
  vfs::SearchPath sp;
  CHECK_MSG(vfs::add_archive_from(&sp, "far.wad", from, bytes.size(), "game", &error), error);
  std::vector<uint8_t> lump;
  CHECK(vfs::read(sp, *vfs::find(sp, "palette"), &lump, &error));
  CHECK((lump == std::vector<uint8_t>{1, 2, 3}));
  CHECK(vfs::view(sp, *vfs::find(sp, "palette")).empty());
}

TEST(a_game_directory_mounts_its_lump_archives) {
  const std::filesystem::path root = std::filesystem::temp_directory_path() / "ge_vfs_lumps_test";
  std::filesystem::create_directories(root / "game");
  const auto write = [&](const char* name, const std::vector<uint8_t>& bytes) {
    std::ofstream(root / "game" / name, std::ios::binary)
        .write(reinterpret_cast<const char*>(bytes.data()), std::streamsize(bytes.size()));
  };
  write("a.wad", base());
  write("b.WAD", patch());
  std::string error;
  {
    vfs::SearchPath sp;
    vfs::GameLayout layout;
    layout.zip_endings = {".wad"};
    CHECK_MSG(vfs::add_game(&sp, root.string(), "game", &error, layout), error);
    CHECK(named(sp, "title") == 70 && named(sp, "palette") == 1);
  }
  std::filesystem::remove_all(root);
}
