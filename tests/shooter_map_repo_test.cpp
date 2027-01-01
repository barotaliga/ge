// A MAP REPOSITORY, fetched from a file server on loopback standing in for it: the address forms;
// a map asked in its three shapes (its pack, the map alone, a package folder listed and fetched
// several files at once and written as the map's pack); a second repository tried when the first
// lacks the map; a large-file pointer followed to the media address; what a package may not bring
// passed over; and what came kept in a game folder and played out of it. A machine with no
// loopback socket (a sandbox) skips the served cases.
//
// ge:summary Test: a map fetched from a map repository in each shape, kept and read back
// ge:keywords test shooter map-repo map-repository github package listing lfs-pointer loopback
// ge:skill shooter net testing
#include <filesystem>
#include <fstream>
#include <map>
#include <string>
#include <utility>
#include <vector>

#include "check.hpp"
#include "net/address.hpp"
#include "net/file_server.hpp"
#include "shooter/map_pack_slot.hpp"
#include "shooter/map_repo.hpp"
#include "shooter/map_repo_index.hpp"
#include "temp_dir.hpp"
#include "vfs/map_pack.hpp"
#include "vfs/pak.hpp"
#include "vfs/search.hpp"
#include "vfs/zip.hpp"

namespace {

namespace fs = std::filesystem;
namespace gn = ge::net;
namespace sh = ge::shooter;
namespace vfs = ge::vfs;

std::vector<uint8_t> text(const std::string& s) { return {s.begin(), s.end()}; }

struct Served {
  gn::FileServer server;
  std::map<std::string, std::vector<uint8_t>> files;
  std::vector<std::string> asked;
};

bool open(Served& s) {
  std::string err;
  const bool ok = gn::file_server_open(
      s.server, gn::loopback_v4(0), {},
      [&s](const std::string& path, std::vector<uint8_t>& out) {
        s.asked.push_back(path);
        const auto f = s.files.find(path);
        if (f == s.files.end()) return false;
        out = f->second;
        return true;
      },
      err);
  if (!ok) ge::test::skip("no loopback TCP socket here: " + err);
  return ok;
}

// A repository at the served folder `under`, its listings under `lists/`.
sh::MapRepo repo_at(const Served& s, const std::string& under) {
  const std::string host = "http://127.0.0.1:" + std::to_string(s.server.listener.local.port) + "/";
  sh::MapRepo r;
  r.named = under;
  r.files = host + under + "/";
  r.list_head = host + "lists/" + under + "/";
  r.list_tail = ".json?recursive=1";
  r.media = host + "media/" + under + "/";
  r.page = "https://example.invalid/" + under;
  return r;
}

bool run(Served& s, sh::MapRepoFetch& f, double& now) {
  for (int i = 0; i < 400000; ++i) {
    now += 0.001;
    gn::file_server_step(s.server, now);
    if (sh::map_repo_step(f, now)) return true;
  }
  return false;
}

std::string listing(const std::vector<std::string>& blobs) {
  std::string out = R"({"sha":"x","tree":[{"path":"maps","type":"tree"})";
  for (const std::string& b : blobs) out += R"(,{"path":")" + b + R"(","type":"blob","size":1})";
  return out + R"(],"truncated":false})";
}

}  // namespace

TEST(a_repository_is_read_from_its_address) {
  sh::MapRepo r;
  CHECK(sh::read_map_repo("github:FortressOne/map-repo", &r));
  CHECK(r.files == "https://raw.githubusercontent.com/FortressOne/map-repo/HEAD/");
  CHECK(r.list_head == "https://api.github.com/repos/FortressOne/map-repo/git/trees/HEAD:");
  CHECK(r.list_tail == "?recursive=1");
  CHECK(r.media == "https://media.githubusercontent.com/media/FortressOne/map-repo/HEAD/");
  CHECK(r.page == "https://github.com/FortressOne/map-repo/tree/HEAD");
  CHECK(sh::read_map_repo("https://github.com/o/r/tree/v2/packs/all/", &r));
  CHECK(r.files == "https://raw.githubusercontent.com/o/r/v2/packs/all/");
  CHECK(r.list_head == "https://api.github.com/repos/o/r/git/trees/v2:packs/all/");
  CHECK(sh::read_map_repo("github:o/r.git@main", &r));
  CHECK(r.files == "https://raw.githubusercontent.com/o/r/main/");
  CHECK(sh::read_map_repo("https://maps.example.org/files", &r));
  CHECK(r.files == "https://maps.example.org/files/" && r.list_head.empty() && r.media.empty());
  CHECK(sh::read_map_repo("https://archive.org/details/quake-tf-maps", &r));
  CHECK(r.files == "https://archive.org/download/quake-tf-maps/" && r.list_head.empty());
  CHECK(r.page == "https://archive.org/details/quake-tf-maps");
  CHECK(sh::read_map_repo("archive:quake-tf-maps/sets/one", &r));
  CHECK(r.files == "https://archive.org/download/quake-tf-maps/sets/one/");
  CHECK(!sh::read_map_repo("archive:", &r) && !sh::read_map_repo("archive:../x", &r));
  CHECK(sh::map_repo_folder_ok("fortress") && sh::map_repo_folder_ok("quake/fortress"));
  CHECK(sh::map_repo_folder_ok("."));
  CHECK(!sh::map_repo_folder_ok("") && !sh::map_repo_folder_ok("quake//x"));
  CHECK(!sh::map_repo_folder_ok("../x") && !sh::map_repo_folder_ok("/quake"));
  CHECK(!sh::read_map_repo("github:nothing", &r));
  CHECK(!sh::read_map_repo("ftp://x/y", &r));
  CHECK(!sh::read_map_repo("maps", &r));
  const std::vector<sh::MapRepo> two =
      sh::read_map_repos("github:a/b, nonsense;https://c.example/d  ");
  CHECK(two.size() == 2 && two[0].named == "github:a/b" && two[1].named == "https://c.example/d");
  CHECK(sh::map_repo_name_ok("2fort5r") && sh::map_repo_name_ok("ff-bases_b1"));
  CHECK(!sh::map_repo_name_ok("") && !sh::map_repo_name_ok("../x") && !sh::map_repo_name_ok("a/b"));
  CHECK(!sh::map_repo_name_ok("a b") && !sh::map_repo_name_ok(".hidden"));
}

TEST(a_map_is_fetched_in_each_shape_and_kept) {
  Served s;
  if (!open(s)) return;
  std::vector<uint8_t> keep_pak, wrong_pak;
  std::string error;
  CHECK(vfs::write_pak({{"maps/keep.bsp", text("KEEP")}, {"sound/keep.wav", text("wind")}},
                       &keep_pak, &error));
  CHECK(vfs::write_pak({{"maps/other.bsp", text("OTHER")}}, &wrong_pak, &error));
  // Repository one: keep's pack; a pack named for `wrong` that is another map's, and wrong's map.
  s.files["one/fortress/maps/keep.pak"] = keep_pak;
  s.files["one/fortress/maps/wrong.pak"] = wrong_pak;
  s.files["one/fortress/maps/wrong.bsp"] = text("WRONG");
  // Repository two: a package folder for `yard`, one file a large-file pointer, one not served.
  s.files["lists/two/fortress/package/yard.json"] = text(
      listing({"pak0.txt", "yard.txt", "maps/Yard.bsp", "maps/yard.ent", "sound/yard/#hum.wav",
               "progs/flag.mdl", "progs/gone.mdl", "run.cfg", "../up.wav", "maps/x/../y.ent"}));
  s.files["two/fortress/package/yard/maps/Yard.bsp"] =
      text("version https://git-lfs.github.com/spec/v1\noid sha256:0\nsize 4\n");
  s.files["media/two/fortress/package/yard/maps/Yard.bsp"] = text("YARD");
  s.files["two/fortress/package/yard/maps/yard.ent"] = text("ents");
  s.files["two/fortress/package/yard/sound/yard/#hum.wav"] = text("hum");
  s.files["two/fortress/package/yard/progs/flag.mdl"] = text("flag");
  s.files["two/fortress/package/yard/yard.txt"] = text("notes");
  s.files["two/fortress/package/yard/pak0.txt"] = text("never asked");
  s.files["two/fortress/package/yard/run.cfg"] = text("never asked");
  const std::vector<sh::MapRepo> repos = {repo_at(s, "one"), repo_at(s, "two")};
  const fs::path dir = fs::temp_directory_path() / "ge_shooter_map_repo";
  ge::test::clear_dir(dir);
  double now = 0;
  sh::MapRepoFetch f;
  std::string kept;

  // 1. The map's pack, as it came.
  sh::map_repo_start(f, repos, "fortress", "Keep", {}, now);
  CHECK(run(s, f, now));
  CHECK(f.state == sh::MapRepoState::done && f.shape == sh::MapRepoShape::pack && f.repo == 0);
  CHECK(f.files.size() == 1 && f.files[0].first == "maps/keep.pak" &&
        f.files[0].second == keep_pak);
  CHECK(sh::map_repo_page(f) == "https://example.invalid/one");
  CHECK_MSG(sh::map_repo_keep(f, dir.string(), &kept, &error), error);
  CHECK(kept == "maps/keep.pak" && fs::file_size(dir / "maps" / "keep.pak") == keep_pak.size());

  // 2. A pack that is not this map's is passed over for the map alone.
  sh::map_repo_start(f, repos, "fortress", "wrong", {}, now);
  CHECK(run(s, f, now));
  CHECK(f.state == sh::MapRepoState::done && f.shape == sh::MapRepoShape::map);
  CHECK(f.files.size() == 1 && f.files[0].first == "maps/wrong.bsp");
  CHECK(f.said.size() == 1 && f.said[0].find("not this map's pack") != std::string::npos);
  CHECK_MSG(sh::map_repo_keep(f, dir.string(), &kept, &error), error);
  CHECK(kept == "maps/wrong.bsp");

  // 3. A package folder in the second repository: listed, fetched, written as the map's pack.
  s.asked.clear();
  sh::map_repo_start(f, repos, "fortress", "yard", {}, now);
  CHECK(run(s, f, now));
  CHECK(f.state == sh::MapRepoState::done && f.shape == sh::MapRepoShape::package && f.repo == 1);
  CHECK(f.files.size() == 5);  // the map, its entities, the sound, the model, the map's note
  CHECK(f.files[0].first == "maps/Yard.bsp" &&
        f.files[0].second == text("YARD"));  // by the pointer
  CHECK(f.said.size() == 1 && f.said[0] == "yard: progs/gone.mdl did not come");
  for (const std::string& a : s.asked) {
    CHECK(a.find("pak0.txt") == std::string::npos && a.find("run.cfg") == std::string::npos);
    CHECK(a.find("up.wav") == std::string::npos && a.find("y.ent") == std::string::npos);
  }
  CHECK(sh::map_repo_received(f) == 4 + 4 + 3 + 4 + 5);
  CHECK_MSG(sh::map_repo_keep(f, dir.string(), &kept, &error), error);
  CHECK(kept == "maps/yard.pak");

  // What was kept plays: each map out of the game folder, yard's sound out of its pack.
  vfs::SearchPath mounted;
  CHECK_MSG(vfs::add_directory(&mounted, dir.string(), "fortress", &error), error);
  sh::MapPackSlot slot;
  const sh::MapPackPlaces places{&mounted, dir.string(), ".bsp"};
  std::vector<uint8_t> store;
  const auto yard = sh::read_through_map_pack(slot, places, "maps/yard.bsp", store, false);
  CHECK(std::string(yard.begin(), yard.end()) == "YARD");
  const auto hum = sh::read_through_map_pack(slot, places, "sound/yard/#hum.wav", store, false);
  CHECK(std::string(hum.begin(), hum.end()) == "hum");

  // A folder of the operator's own in place of the game folder's name, and the repository's top.
  s.files["one/quake/fortress/maps/deep.bsp"] = text("DEEP");
  s.files["one/maps/top.bsp"] = text("TOP");
  sh::map_repo_start(f, repos, "quake/fortress", "deep", {}, now);
  CHECK(run(s, f, now));
  CHECK(f.state == sh::MapRepoState::done && f.files[0].second == text("DEEP"));
  sh::map_repo_start(f, repos, ".", "top", {}, now);
  CHECK(run(s, f, now));
  CHECK(f.state == sh::MapRepoState::done && f.files[0].second == text("TOP"));
  sh::MapRepoHost told;
  told.repos = sh::read_map_repos("github:a/b https://c.example/d");
  std::string game;
  std::vector<sh::MapRepo> back;
  CHECK(sh::read_map_repo_told(sh::map_repo_told(told, "quake/fortress"), &game, &back));
  CHECK(game == "quake/fortress" && back.size() == 2);

  // 4. No repository holds it; a name that may not be asked; no repository at all.
  sh::map_repo_start(f, repos, "fortress", "nowhere", {}, now);
  CHECK(run(s, f, now));
  CHECK(f.state == sh::MapRepoState::failed && f.error == "no map repository holds nowhere");
  sh::map_repo_start(f, repos, "fortress", "../etc", {}, now);
  CHECK(f.state == sh::MapRepoState::failed);
  sh::map_repo_start(f, {}, "fortress", "keep", {}, now);
  CHECK(f.state == sh::MapRepoState::failed && f.error == "no map repository is set");
  CHECK(!sh::map_repo_keep(f, dir.string(), &kept, &error));
  gn::file_server_close(s.server);
  ge::test::clear_dir(dir);
}

// A flat mirror at a repository's top: the map, the map's pk3 and a zip holding the map, each by
// its name with no `maps/` folder; a zip without the map passed over; not tried under a folder.
TEST(a_flat_mirror_serves_maps_by_name) {
  Served s;
  if (!open(s)) return;
  std::vector<uint8_t> pk3 = vfs::write_stored_zip({{"maps/arena.bsp", text("ARENA")}});
  s.files["flat/aerowalk.bsp"] = text("AERO");
  s.files["flat/arena.pk3"] = pk3;
  s.files["flat/q2dm9.bsp.zip"] = vfs::write_stored_zip({{"Q2DM9.BSP", text("NINE")}});
  s.files["flat/empty.bsp.zip"] = vfs::write_stored_zip({{"readme.txt", text("no map")}});
  sh::MapRepo flat = repo_at(s, "flat");
  flat.list_head.clear();
  flat.list_tail.clear();
  flat.media.clear();
  const std::vector<sh::MapRepo> repos = {flat};
  double now = 0;
  sh::MapRepoFetch f;
  sh::map_repo_start(f, repos, ".", "aerowalk", {}, now);
  CHECK(run(s, f, now));
  CHECK(f.state == sh::MapRepoState::done && f.shape == sh::MapRepoShape::map);
  CHECK(f.files.size() == 1 && f.files[0].first == "maps/aerowalk.bsp" &&
        f.files[0].second == text("AERO"));
  sh::map_repo_start(f, repos, ".", "arena", {}, now);
  CHECK(run(s, f, now));
  CHECK(f.state == sh::MapRepoState::done && f.shape == sh::MapRepoShape::pack);
  CHECK(f.files[0].first == "maps/arena.pk3" && f.files[0].second == pk3);
  sh::map_repo_start(f, repos, ".", "q2dm9", {}, now);
  CHECK(run(s, f, now));
  CHECK(f.state == sh::MapRepoState::done && f.shape == sh::MapRepoShape::map);
  CHECK(f.files[0].first == "maps/q2dm9.bsp" && f.files[0].second == text("NINE"));
  sh::map_repo_start(f, repos, ".", "empty", {}, now);
  CHECK(run(s, f, now));
  CHECK(f.state == sh::MapRepoState::failed);
  CHECK(!f.said.empty() && f.said[0].find("holds no maps/empty.bsp") != std::string::npos);
  s.asked.clear();
  sh::map_repo_start(f, repos, "fortress", "aerowalk", {}, now);
  CHECK(run(s, f, now));
  CHECK(f.state == sh::MapRepoState::failed);
  for (const std::string& a : s.asked) CHECK(a.find("fortress/") != std::string::npos);
  gn::file_server_close(s.server);
}

// Of a map with several versions, the one wanted: the others are passed over, out of a pack and a
// zip too, and a repository with only another version gives way to the next.
TEST(the_version_wanted_is_found_among_the_repositories) {
  Served s;
  if (!open(s)) return;
  s.files["a/dm4.pk3"] = vfs::write_stored_zip({{"maps/dm4.bsp", text("PACKED")}});
  s.files["a/dm4.bsp"] = text("NEWER");
  s.files["b/dm4.bsp.zip"] = vfs::write_stored_zip({{"dm4.bsp", text("FIRST")}});
  const std::vector<sh::MapRepo> repos = {repo_at(s, "a"), repo_at(s, "b")};
  double now = 0;
  const auto fetch = [&](const std::string& wanted) {
    sh::MapRepoFetch f;
    sh::MapRepoOptions o;
    o.accept = [&](std::span<const uint8_t> map) {
      return std::string(map.begin(), map.end()) == wanted;
    };
    sh::map_repo_start(f, repos, ".", "dm4", o, now);
    CHECK(run(s, f, now));
    return f;
  };
  const sh::MapRepoFetch first = fetch("FIRST");
  CHECK(first.state == sh::MapRepoState::done && first.repo == 1);
  CHECK(!first.files.empty() && first.files[0].second == text("FIRST"));
  CHECK(!first.said.empty() && first.said[0].find("another version") != std::string::npos);
  CHECK(fetch("PACKED").shape == sh::MapRepoShape::pack);
  CHECK(fetch("NEWER").shape == sh::MapRepoShape::map);
  CHECK(fetch("NONE").state == sh::MapRepoState::failed);
  gn::file_server_close(s.server);
}

// A site asked by the map's name alone (`%m`): its answer is a pack, a zip holding the map, the map,
// or a page of words, which is none.
TEST(a_site_asked_by_the_maps_name_gives_a_pack_or_a_map) {
  sh::MapRepo site;
  CHECK(sh::read_map_repo("https://host.invalid/maps/download/%m", &site));
  CHECK(site.by_name && site.page == "https://host.invalid/maps/download/");
  CHECK(!sh::read_map_repo("https://%m.invalid/maps/", &site));
  Served s;
  if (!open(s)) return;
  const std::vector<uint8_t> pk3 = vfs::write_stored_zip({{"maps/arena.bsp", text("ARENA")}});
  s.files["get/arena"] = pk3;
  s.files["get/well"] = text("WELL");
  s.files["get/deep"] = vfs::write_stored_zip({{"games/maps/Deep.BSP", text("DEEP")}});
  s.files["get/none"] = text("<html>no such map</html>");
  s.files["flat/none.pk3"] = vfs::write_stored_zip({{"maps/none.bsp", text("NONE")}});
  s.files["flat/arena.bsp"] = text("LOOSE");
  const std::string host = "http://127.0.0.1:" + std::to_string(s.server.listener.local.port);
  const std::vector<sh::MapRepo> repos =
      sh::read_map_repos(host + "/get/%m " + host + "/flat/");
  CHECK(repos.size() == 2);
  double now = 0;
  const auto fetch = [&](const std::string& map, const sh::MapRepoOptions& o = {}) {
    sh::MapRepoFetch f;
    sh::map_repo_start(f, repos, ".", map, o, now);
    CHECK(run(s, f, now));
    return f;
  };
  sh::MapRepoFetch f = fetch("arena");
  CHECK(f.shape == sh::MapRepoShape::pack && f.files[0].first == "maps/arena.pk3");
  CHECK(f.files[0].second == pk3 && sh::map_repo_page(f) == host + "/get/");
  f = fetch("well");
  CHECK(f.shape == sh::MapRepoShape::map && f.files[0].second == text("WELL"));
  f = fetch("deep");
  CHECK(f.shape == sh::MapRepoShape::map && f.files[0].first == "maps/deep.bsp" &&
        f.files[0].second == text("DEEP"));
  f = fetch("none");  // the page passed over, the next site's pack taken
  CHECK(f.shape == sh::MapRepoShape::pack && f.repo == 1);
  // A pack wanted by its own bytes: another pack is another version, a loose map is never taken.
  sh::MapRepoOptions o;
  o.accept_pack = [&](std::span<const uint8_t> pack) {
    return std::equal(pack.begin(), pack.end(), pk3.begin(), pk3.end());
  };
  CHECK(fetch("arena", o).shape == sh::MapRepoShape::pack);
  CHECK(fetch("well", o).state == sh::MapRepoState::failed);
  f = fetch("none", o);
  CHECK(f.state == sh::MapRepoState::failed && !f.said.empty() &&
        f.said.back().find("another version") != std::string::npos);
  gn::file_server_close(s.server);
}

// A map carrying its own files as a zip on its end opens them as its pack when it is read.
TEST(a_map_with_its_files_appended_is_its_own_pack) {
  const std::vector<uint8_t> zip = vfs::write_stored_zip(
      {{"sound/well/drip.wav", text("drip")}, {"lits/well.lit", text("light")}});
  std::vector<uint8_t> map = text("BSP-BYTES-OF-THE-MAP");
  const size_t map_size = map.size();
  map.insert(map.end(), zip.begin(), zip.end());
  CHECK(vfs::appended_zip_at(map) == map_size);
  CHECK(vfs::appended_zip_at(zip) == 0);  // a zip from its first byte
  CHECK(vfs::appended_zip_at(text("no zip here at all, only a map")) == 0);
  std::vector<uint8_t> pak;
  std::string error;
  CHECK(vfs::write_pak({{"maps/well.bsp", map}, {"maps/plain.bsp", text("PLAIN")}}, &pak, &error));
  vfs::SearchPath mounted;
  CHECK_MSG(vfs::add_archive(&mounted, "pak0.pak", pak, "base", &error), error);
  sh::MapPackSlot slot;
  const sh::MapPackPlaces places{&mounted, "", ".bsp"};
  std::vector<uint8_t> store;
  sh::note_map_read(slot, places, "maps/plain.bsp", text("PLAIN"));
  CHECK(sh::open_map_pack(slot).map.empty());
  sh::note_map_read(slot, places, "sound/well/drip.wav", map);  // not a map's name
  CHECK(sh::open_map_pack(slot).map.empty());
  sh::note_map_read(slot, places, "Maps/Well.bsp", map);
  CHECK(sh::open_map_pack(slot).map == "maps/well.bsp");
  CHECK(sh::open_map_pack(slot).name == "maps/well.bsp" && sh::open_map_pack(slot).files == 2);
  const auto drip = sh::read_through_map_pack(slot, places, "sound/well/drip.wav", store, false);
  CHECK(std::string(drip.begin(), drip.end()) == "drip");
}

// sv_map_repo_keep: the book of kept maps lists what repositories gave; a map played renews its
// time; past the cap the least recently played go, never the one spared, and a file gone from the
// disk drops out of the book.
TEST(the_maps_kept_from_repositories_are_trimmed_least_recently_played_first) {
  const fs::path dir = fs::temp_directory_path() / "ge_shooter_map_repo_keep";
  ge::test::clear_dir(dir);
  const auto put = [&dir](const std::string& name, size_t size) {
    fs::create_directories((dir / name).parent_path());
    std::ofstream(dir / name, std::ios::binary) << std::string(size, 'm');
  };
  put("maps/a.pak", 1000);
  put("maps/b.bsp", 1000);
  put("maps/c.pak", 1000);
  put("maps/own.bsp", 5000);  // the server's own: never in the book
  std::string error;
  CHECK_MSG(sh::write_map_repo_book(dir.string(),
                                    {{100, "maps/a.pak"},
                                     {200, "maps/b.bsp"},
                                     {300, "maps/c.pak"},
                                     {50, "maps/gone.pak"},
                                     {10, "../outside.pak"}},
                                    &error),
            error);
  sh::map_repo_played(dir.string(), "a", 400);  // a played last now: b is the oldest
  std::vector<std::string> removed;
  CHECK_MSG(sh::map_repo_trim(dir.string(), 0, "", &removed, &error), error);
  CHECK(removed.empty());  // no cap: nothing removed, the gone file dropped from the book
  std::vector<sh::MapRepoKept> book = sh::read_map_repo_book(dir.string());
  CHECK(book.size() == 3);
  CHECK_MSG(sh::map_repo_trim(dir.string(), 2000, "maps/b.bsp", &removed, &error), error);
  CHECK(removed == std::vector<std::string>{"maps/c.pak"});  // b spared, c the oldest after it
  CHECK(!fs::exists(dir / "maps/c.pak") && fs::exists(dir / "maps/b.bsp"));
  CHECK(fs::exists(dir / "maps/own.bsp"));
  book = sh::read_map_repo_book(dir.string());
  CHECK(book.size() == 2 && book[0].file == "maps/b.bsp" && book[1].file == "maps/a.pak");
  CHECK(book[1].played == 400);
  ge::test::clear_dir(dir);
}

TEST(a_repositorys_index_lists_its_maps_and_one_without_adds_none) {
  size_t passed = 0;
  CHECK(sh::read_map_repo_index("dm6 The Dark Zone\n\n  # a note\nE1M1\ndm6\nbad/one  \n..x\n",
                                &passed) == (std::vector<std::string>{"dm6", "e1m1"}));
  CHECK(passed == 2);

  Served s;
  if (!open(s)) return;
  s.files["a/id1/maps/index.txt"] = text("ztndm3\ndm6 # kept here\n");
  s.files["b/maps/index.txt"] = text("aerowalk\nDM6\n");
  sh::MapRepoIndex x;
  double now = 0;
  sh::map_repo_index_start(x, {repo_at(s, "a"), repo_at(s, "none"), repo_at(s, "b")}, "id1", {},
                           now);
  bool over = false;
  for (int i = 0; i < 400000 && !over; ++i) {
    now += 0.001;
    gn::file_server_step(s.server, now);
    over = sh::map_repo_index_step(x, now);
  }
  CHECK(over && x.state == sh::MapRepoState::done);
  // The third repository's maps lie under `id1` too: its index was not found there.
  CHECK(x.names == (std::vector<std::string>{"dm6", "ztndm3"}));
  CHECK_MSG(x.said.size() == 2, std::to_string(x.said.size()) + " lines said");

  // The folder `.`: the indexes at the repositories' tops.
  sh::map_repo_index_start(x, {repo_at(s, "b")}, ".", {}, now);
  over = false;
  for (int i = 0; i < 400000 && !over; ++i) {
    now += 0.001;
    gn::file_server_step(s.server, now);
    over = sh::map_repo_index_step(x, now);
  }
  CHECK(x.names == (std::vector<std::string>{"aerowalk", "dm6"}));
}
