// engine/web/own_files.hpp: a visitor's own packs read by place; on a hub that sends everything
// only a file whose bytes are the ones named is taken from them, on one that sends only free
// content every name is, theirs over the free ones, with what the map and the files name in turn; a
// map neither has is said in a visitor's words; the packs' order; the list's lines for all of it.
//
// ge:summary Test: a visitor's own packs taken before the hub's files, by hash or by name
// ge:keywords test web own-files take_own own_copy own_order free-content file-list
// ge:skill net testing
#include "web/own_files.hpp"

#include <algorithm>
#include <string>
#include <vector>

#include "check.hpp"
#include "mod/sha256.hpp"
#include "vfs/pak.hpp"

using namespace ge::web;
namespace vfs = ge::vfs;

namespace {

std::vector<uint8_t> bytes(const std::string& s) { return {s.begin(), s.end()}; }

struct Own {
  std::vector<uint8_t> pak;
  uint64_t read = 0;
  vfs::SearchPath files;

  explicit Own(const std::vector<std::pair<std::string, std::vector<uint8_t>>>& in) {
    std::string error;
    CHECK(vfs::write_pak(in, &pak, &error));
    const auto from = [this](uint64_t at, std::span<uint8_t> out) {
      if (at > pak.size() || out.size() > pak.size() - at) return false;
      std::copy_n(pak.begin() + static_cast<ptrdiff_t>(at), out.size(), out.begin());
      read += out.size();
      return true;
    };
    CHECK(vfs::add_archive_from(&files, "0-pak0.pak", from, pak.size(), "", &error));
  }
};

ListedFile listed(const std::string& name, const std::string& text) {
  const std::vector<uint8_t> b = bytes(text);
  ListedFile f;
  f.name = name;
  f.bytes = b.size();
  f.sha = ge::mod::sha256_hex(b.data(), b.size());
  return f;
}

std::string names_of(const std::vector<NamedFile>& files) {
  std::vector<std::string> n;
  n.reserve(files.size());
  for (const auto& [name, b] : files) n.push_back(name);
  std::sort(n.begin(), n.end());
  std::string out;
  for (const std::string& s : n) out += (out.empty() ? "" : " ") + s;
  return out;
}

}  // namespace

TEST(only_the_very_file_is_taken_from_a_hub_that_sends_everything) {
  Own own({{"maps/dm.bsp", bytes("the map")},
           {"sound/a.wav", bytes("mine")},
           {"big.bin", std::vector<uint8_t>(1 << 20, 7)}});
  const uint64_t directory = own.read;
  CHECK(directory < 1024);  // a pack is mounted by its directory alone
  std::vector<uint8_t> got;
  CHECK(own_copy(own.files, listed("MAPS/dm.bsp", "the map"), got) && got == bytes("the map"));
  CHECK(!own_copy(own.files, listed("sound/a.wav", "hubs"), got) && got.empty());
  CHECK(!own_copy(own.files, listed("sound/b.wav", "b"), got));
  CHECK(own.read - directory < 64);
}

TEST(a_free_hub_is_filled_from_the_visitors_own_copy) {
  Own own({{"maps/dm.bsp", bytes("map")},
           {"textures/wall.tga", bytes("wall")},
           {"textures/wall_glow.tga", bytes("glow")},
           {"sound/a.wav", bytes("mine")}});
  FileList list;
  list.free = true;
  list.need = {"maps/dm.bsp"};
  list.own = {"progs/none.mdl"};
  list.files = {listed("sound/a.wav", "free"), listed("sound/b.wav", "free")};
  OwnWalk walk;
  walk.map_files = [](std::string_view map, const vfs::SearchPath&, std::vector<std::string>& names,
                      std::string&) {
    CHECK(map == "dm");
    names = {"maps/dm.bsp", "textures/wall.tga"};
    return true;
  };
  walk.file_needs = [](std::string_view name, std::span<const uint8_t>, const vfs::SearchPath&,
                       std::vector<std::string>& more) {
    if (name == "textures/wall.tga") more = {"textures/wall_glow.tga", "textures/wall.tga"};
  };
  std::vector<NamedFile> files;
  std::set<std::string> names;
  std::string error;
  CHECK(take_own(own.files, walk, list, {}, files, names, error));
  CHECK(names_of(files) == "maps/dm.bsp sound/a.wav textures/wall.tga textures/wall_glow.tga");
  CHECK(names.count("sound/a.wav") == 1 && names.count("sound/b.wav") == 0);
  // One held since an earlier map is not read again.
  files.clear(), names.clear();
  CHECK(take_own(own.files, walk, list, {own_held("sound/a.wav")}, files, names, error));
  CHECK(files.size() == 3 && names.count("sound/a.wav") == 1);
}

TEST(without_the_games_walk_all_but_the_other_maps_is_taken) {
  Own own({{"maps/dm.bsp", bytes("map")},
           {"maps/dm.lit", bytes("light")},
           {"maps/e1m1.bsp", bytes("another")},
           {"video/intro.cin", std::vector<uint8_t>((128u << 20) + 1)},
           {"gfx/palette.lmp", bytes("colours")}});
  FileList list;
  list.free = true;
  list.need = {"maps/dm.bsp"};
  std::vector<NamedFile> files;
  std::set<std::string> names;
  std::string error;
  CHECK(take_own(own.files, {}, list, {}, files, names, error));
  CHECK(names_of(files) == "gfx/palette.lmp maps/dm.bsp maps/dm.lit");
}

TEST(a_folder_is_taken_whole_from_the_list_and_from_the_walk) {
  Own own({{"maps/dm.bsp", bytes("map")},
           {"Gfx/Num_0.png", bytes("0")},
           {"gfx/sub/one.png", bytes("1")},
           {"scripts/a.shader", bytes("a")},
           {"scripts2/b.shader", bytes("b")}});
  FileList list;
  list.free = true;
  list.need = {"maps/dm.bsp"};
  list.own = {"gfx/", "none/"};
  OwnWalk walk;
  walk.map_files = [](std::string_view, const vfs::SearchPath&, std::vector<std::string>& names,
                      std::string&) {
    names = {"scripts/"};
    return true;
  };
  std::vector<NamedFile> files;
  std::set<std::string> names;
  std::string error;
  CHECK(take_own(own.files, walk, list, {}, files, names, error));
  CHECK(files.size() == 4 && names.count("gfx/num_0.png") == 1 && names.count("gfx/sub/one.png"));
  CHECK(names.count("scripts/a.shader") == 1 && names.count("scripts2/b.shader") == 0);
}

TEST(a_map_neither_has_is_said_with_what_to_do) {
  Own own({{"sound/a.wav", bytes("mine")}});
  FileList list;
  list.free = true;
  list.need = {"maps/dm4.bsp"};
  std::vector<NamedFile> files;
  std::set<std::string> names;
  std::string error;
  CHECK(!take_own(own.files, {}, list, {}, files, names, error));
  CHECK(error.find("dm4") != std::string::npos && error.find("Your files") != std::string::npos);
}

TEST(own_packs_mount_by_folder_then_number_then_name) {
  std::vector<std::string> n = {"1-pak0.pak", "0-zmap.pk3", "0-pak10.pak", "0-pak2.pak",
                                "0-pakx.pak"};
  own_order(n);
  CHECK(n == std::vector<std::string>(
                 {"0-pak2.pak", "0-pak10.pak", "0-pakx.pak", "0-zmap.pk3", "1-pak0.pak"}));
}

TEST(a_free_hubs_list_reads_back) {
  FileList list, back;
  list.pack = std::string(64, 'a');
  list.free = true;
  list.need = {"maps/dm 4.bsp"};
  list.own = {"sound/x.wav", "gfx.wad"};
  list.files = {listed("sound/a.wav", "free")};
  std::string error;
  CHECK(read_file_list(write_file_list(list), back, error));
  CHECK(back.free && back.need == list.need && back.own == list.own && back.files.size() == 1);
}
