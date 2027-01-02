// Games found on a disk (games/shooters_edge/classic/content/find_games.hpp) from fixtures only,
// never a game's data: packs made here that hold the maps a game's parts are told by. Folders under
// wrong names and in other letter case, two games in one folder, a copy found twice, a pack cut
// short, a zip with a bad file, a missing second pack, a game in two places put together, mods
// beside it, links in a circle and out of the search, a folder that cannot be opened, a game in a
// zip and on a disc image; and a found one taken in under the names an install has, with nothing
// where it was found changed.
//
// ge:summary Tests the game finder: odd folders, damaged and missing packs, copies, links,
// ge:summary taking in
// ge:keywords test find-games game-finder damaged cut-short missing copies combined symlink zip iso
// ge:keywords import_found parts_of
// ge:skill classic testing
#include <algorithm>
#include <filesystem>
#include <fstream>
#include <map>
#include <string>
#include <utility>
#include <vector>

#include "check.hpp"
#include "shooters_edge/classic/content/find_games.hpp"
#include "temp_dir.hpp"
#include "vfs/disc.hpp"
#include "vfs/pak.hpp"
#include "vfs/zip.hpp"

namespace content = ge::classic::content;
namespace vfs = ge::vfs;
namespace fs = std::filesystem;

namespace {

using Bytes = std::vector<uint8_t>;
using Files = std::vector<std::pair<std::string, Bytes>>;

fs::path fresh(const std::string& name) {
  const fs::path d = fs::temp_directory_path() / "ge_find_games_test" / name;
  ge::test::clear_dir(d);
  fs::create_directories(d);
  return fs::canonical(d);
}

void save(const fs::path& p, const Bytes& b) {
  fs::create_directories(p.parent_path());
  std::ofstream(p, std::ios::binary)
      .write(reinterpret_cast<const char*>(b.data()), std::streamsize(b.size()));
}

// The files of one part of a game: its maps, each beginning as `head`'s kind does, and its sign.
Files part_files(const char* game, const char* folder, const char* name, bool demo = false,
                 uint8_t fill = 1) {
  Files out;
  for (const content::DataPart& p : content::data_parts()) {
    if (p.game != game || p.folder != folder || p.name != name ||
        (p.use == content::PartUse::demo) != demo)
      continue;
    for (const std::string_view m : content::maps_of(p)) {
      Bytes b(64, fill);
      const std::string head = p.game == "q1" ? std::string("\x1d\0\0\0", 4) : "IBSP";
      std::copy(head.begin(), head.end(), b.begin());
      out.emplace_back("maps/" + std::string(m) + ".bsp", b);
    }
    if (!p.sign.empty()) {
      Bytes b(64, fill);
      if (p.sign.ends_with(".wad")) std::copy_n("WAD2", 4, b.begin());
      out.emplace_back(p.sign, b);
    }
  }
  return out;
}

Bytes pak(const Files& files) {
  Bytes out;
  std::string error;
  vfs::write_pak(files, &out, &error);
  return out;
}

Bytes q1_first() { return pak(part_files("q1", "id1", "pak0.pak")); }
Bytes q1_second() { return pak(part_files("q1", "id1", "pak1.pak")); }

const content::FoundGame* row(const content::FindReport& r, const char* game,
                              const char* pack = "") {
  for (const content::FoundGame& g : r.games)
    if (g.game->id == game && (g.pack == nullptr ? "" : g.pack->folder) == std::string_view(pack))
      return &g;
  return nullptr;
}

size_t rows(const content::FindReport& r, const char* game) {
  return size_t(std::ranges::count_if(r.games, [&](const auto& g) { return g.game->id == game; }));
}

bool says(const std::vector<std::string>& lines, const std::string& words) {
  return std::ranges::any_of(lines,
                             [&](const auto& l) { return l.find(words) != std::string::npos; });
}

// Every file under `dir` with its size and last write: what must be the same after a search.
std::map<std::string, std::pair<uint64_t, int64_t>> listing(const fs::path& dir) {
  std::map<std::string, std::pair<uint64_t, int64_t>> out;
  for (const auto& e : fs::recursive_directory_iterator(dir))
    if (e.is_regular_file())
      out[e.path().string()] = {e.file_size(), e.last_write_time().time_since_epoch().count()};
  return out;
}

}  // namespace

TEST(the_tables_agree_with_the_content_rows) {
  std::vector<uint64_t> sizes;
  for (const content::KnownPack& k : content::known_packs()) {
    const content::Profile* p = content::find_profile(k.game);
    CHECK_MSG(p != nullptr, std::string(k.game));
    CHECK_MSG(k.sha256.size() == 64, std::string(k.name));
    CHECK_MSG(std::ranges::find(sizes, k.size) == sizes.end(), "two packs of one size");
    sizes.push_back(k.size);
  }
  for (const content::Profile& p : content::kProfiles) {
    for (const content::MissionPack& m : p.packs) {  // the same releases, the same digests
      const content::KnownPack* k = content::known_pack_of_size(m.size);
      CHECK_MSG(k != nullptr && k->sha256 == m.sha256 && k->folder == m.folder,
                std::string(m.folder));
    }
    for (const content::ReleasePack& m : p.releases) {
      const content::KnownPack* k = content::known_pack_of_size(m.size);
      CHECK_MSG(k != nullptr && k->sha256 == m.sha256 && k->name == m.name, std::string(m.name));
    }
    if (!p.archives.empty()) continue;  // its list of archives says it (named_archive.hpp)
    CHECK_MSG(
        std::ranges::any_of(content::data_parts(), [&](const auto& d) { return d.game == p.id; }),
        "a game with no row of what its data must hold: " + std::string(p.id));
  }
}

TEST(a_game_is_known_by_what_its_packs_hold) {
  const fs::path d = fresh("odd");
  save(d / "Old Stuff/some GAME/PAK0.PAK", q1_first());
  save(d / "Old Stuff/some GAME/Pak1.pak", q1_second());
  save(d / "Old Stuff/some GAME/arena/pak0.pak", pak({{"maps/arena1.bsp", Bytes(64, 3)}}));
  // Two games' packs in one folder are two games.
  save(d / "mixed/pak0.pak", pak(part_files("q2", "baseq2", "pak0.pak")));
  save(d / "mixed/expansion.pak", pak(part_files("q1", "hipnotic", "pak0.pak")));
  save(d / "unknown/pak0.pak", pak({{"models/thing.mdl", Bytes(64, 3)}}));
  const auto before = listing(d);
  const content::FindReport r = content::find_games({d.string()});
  CHECK(before == listing(d));
  const content::FoundGame* q1 = row(r, "q1");
  CHECK(q1 != nullptr && q1->sound() && q1->edition == content::Edition::full);
  CHECK(q1 != nullptr && q1->missing.empty() && q1->files.size() == 2);
  CHECK(q1 != nullptr && q1->place == (d / "Old Stuff/some GAME").generic_string());
  CHECK(row(r, "q1", "hipnotic") != nullptr && row(r, "q1", "hipnotic")->sound());
  CHECK(row(r, "q2") != nullptr && row(r, "q2")->sound());
  CHECK(r.games.size() == 3);
  CHECK(r.mods.size() == 1 && r.mods[0].folder.ends_with("arena"));
  CHECK(r.other_packs.size() == 1 && r.other_packs[0].find("unknown") != std::string::npos);
}

TEST(what_is_missing_or_damaged_is_named) {
  const fs::path d = fresh("bad");
  save(d / "a/id1/pak0.pak", q1_first());  // the shareware's worth
  Bytes cut = pak(part_files("q2", "baseq2", "pak0.pak"));
  cut.resize(cut.size() / 2);
  save(d / "b/baseq2/pak0.pak", cut);
  Files lacks = part_files("q2", "xatrix", "pak0.pak");
  std::erase_if(lacks, [](const auto& f) { return f.first == "maps/xware.bsp"; });
  save(d / "b/xatrix/pak0.pak", pak(lacks));
  Files wrong = part_files("q1", "rogue", "pak0.pak");
  wrong[3].second.assign(64, 0);  // a map that is all zeroes
  save(d / "c/rogue/pak0.pak", pak(wrong));
  Bytes zip = vfs::write_stored_zip(part_files("q3", "baseq3", "pak0.pk3"));
  vfs::Zip listed;
  std::string why;
  CHECK(vfs::read_zip(zip, &listed, &why));
  const size_t at =
      std::search(zip.begin(), zip.end(), std::begin("IBSP"), std::end("IBSP") - 1) - zip.begin();
  zip[at + 20] ^= 0xff;
  save(d / "d/baseq3/pak0.pk3", zip);
  const content::FindReport r = content::find_games({d.string()});
  const content::FoundGame* q1 = row(r, "q1");
  CHECK(q1 != nullptr && q1->edition == content::Edition::demo && q1->sound());
  CHECK(q1 != nullptr && says(q1->missing, "id1/pak1.pak is missing (episodes 2 to 4)"));
  const content::FoundGame* q2 = row(r, "q2");
  CHECK(q2 != nullptr && !q2->sound() && q2->files[0].state == content::PackState::damaged);
  CHECK(q2 != nullptr && q2->files[0].problem.find("cut short") != std::string::npos);
  const content::FoundGame* x = row(r, "q2", "xatrix");
  CHECK(x != nullptr && !x->sound() && says(x->missing, "lacks maps/xware.bsp"));
  const content::FoundGame* rogue = row(r, "q1", "rogue");
  CHECK(rogue != nullptr && !rogue->sound() && rogue->files[0].bad.size() == 1 &&
        rogue->files[0].bad[0] == wrong[3].first);
  const content::FoundGame* q3 = row(r, "q3");
  CHECK(q3 != nullptr && !q3->sound() && q3->files[0].bad.size() == 1);
  // A quick look reads no file to its end, so only the list of files tells.
  content::FindOptions quick;
  quick.quick = true;
  const content::FindReport fast = content::find_games({d.string()}, quick);
  CHECK(row(fast, "q3") != nullptr && row(fast, "q3")->files[0].problem.empty());
  CHECK(row(fast, "q2") != nullptr && !row(fast, "q2")->sound());
}

TEST(the_same_data_is_one_row_and_a_damaged_copy_its_own) {
  const fs::path d = fresh("copies");
  for (const char* at : {"one/id1", "two/ID1", "three/id1"}) {
    save(d / at / "pak0.pak", q1_first());
    save(d / at / "pak1.pak", q1_second());
  }
  Bytes cut = q1_second();
  cut.resize(cut.size() - 100);
  save(d / "three/id1/pak1.pak", cut);
  const content::FindReport r = content::find_games({d.string()});
  CHECK(rows(r, "q1") == 2);
  CHECK(r.games[0].sound() && r.games[0].copies.size() == 1);
  CHECK(!r.games[1].sound() && r.games[1].place.find("three") != std::string::npos);
}

TEST(links_never_lead_a_search_round) {
  const fs::path d = fresh("links"), far = fresh("links_far");
  save(d / "games/id1/pak0.pak", q1_first());
  save(d / "games/id1/pak1.pak", q1_second());
  save(far / "q2/baseq2/pak0.pak", pak(part_files("q2", "baseq2", "pak0.pak")));
  save(d / "skipped/baseq3/pak0.pk3",
       vfs::write_stored_zip(part_files("q3", "baseq3", "pak0.pk3")));
  std::error_code ec;
  fs::create_directory_symlink(d, d / "games/up", ec);
  if (ec) return;  // a system where this user makes no links
  fs::create_directory_symlink(d / "games", d / "again", ec);
  fs::create_directory_symlink("/", d / "disk", ec);
  fs::create_directory_symlink(far, d / "far", ec);
  content::FindOptions o;
  o.skip = {(d / "skipped").string()};
  const content::FindReport r = content::find_games({d.string()}, o);
  CHECK(rows(r, "q1") == 1 && r.games[0].copies.empty());
  CHECK(r.games[0].place == (d / "games/id1").generic_string());  // not through the link
  CHECK(rows(r, "q2") == 1 && rows(r, "q3") == 0);
  CHECK(r.folders < 10 && !r.stopped);
  o.most_folders = 2;
  CHECK(content::find_games({d.string()}, o).stopped);
}

TEST(a_found_game_is_taken_in_under_its_own_names) {
  const fs::path d = fresh("add"), data = fresh("add_data");
  save(d / "stuff/first half.pak", q1_first());
  save(d / "stuff/first.txt", Bytes(5, 1));
  save(d / "elsewhere/x/pak1.pak", q1_second());
  save(d / "stuff/expansion/pak0.pak", pak(part_files("q1", "rogue", "pak0.pak")));
  Files in_zip;
  in_zip.emplace_back("Quake II/BASEQ2/PAK0.PAK", pak(part_files("q2", "baseq2", "pak0.pak")));
  in_zip.emplace_back("Quake II/baseq2/video/intro.cin", Bytes(900, 4));
  in_zip.emplace_back("filler.bin", Bytes(size_t(1) << 20, 9));
  save(d / "q2.zip", vfs::write_stored_zip(in_zip));
  save(d / "packs.iso",
       vfs::write_iso({{"DATA/XATRIX/PAK0.PAK", pak(part_files("q2", "xatrix", "pak0.pak"))},
                       {"FILL.DAT", Bytes(size_t(1) << 20, 9)}},
                      false));
  const auto before = listing(d);
  const content::FindReport r = content::find_games({d.string()});
  content::ImportReport done;
  std::string why;
  for (const auto& [game, pack] : {std::pair{"q1", "rogue"}, {"q2", ""}, {"q2", "xatrix"}}) {
    const content::FoundGame* g = row(r, game, pack);
    CHECK_MSG(g != nullptr && g->sound(), std::string(game) + " " + pack);
    if (g != nullptr) CHECK_MSG(content::import_found(*g, data.string(), &done, &why), why);
  }
  const content::FoundGame* q1 = row(r, "q1");
  CHECK(q1 != nullptr && q1->edition == content::Edition::demo);
  CHECK(q1 != nullptr && content::import_found(*q1, data.string(), &done, &why));
  CHECK(before == listing(d));
  const auto size = [&](const char* rel) {
    std::error_code ec;
    return fs::file_size(data / rel, ec);
  };
  CHECK(size("q1/id1/pak0.pak") == q1_first().size());
  CHECK(!fs::exists(data / "q1/id1/first.txt"));
  CHECK(size("q1/rogue/pak0.pak") == pak(part_files("q1", "rogue", "pak0.pak")).size());
  CHECK(size("q2/baseq2/pak0.pak") == in_zip[0].second.size());
  CHECK(size("q2/baseq2/video/intro.cin") == 900);
  CHECK(fs::exists(data / "q2/xatrix/pak0.pak"));
}

TEST(a_damaged_pack_the_game_plays_without_is_left_out) {
  const fs::path d = fresh("update");
  save(d / "q/baseq3/pak0.pk3", vfs::write_stored_zip(part_files("q3", "baseq3", "pak0.pk3")));
  Bytes later = vfs::write_stored_zip({{"maps/pro-q3dm6.bsp", Bytes(200, 7)}});
  later[120] ^= 0xff;  // a byte of the map, so its checksum is wrong
  save(d / "q/baseq3/pak6.pk3", later);
  const content::FindReport r = content::find_games({d.string()});
  const content::FoundGame* q3 = row(r, "q3");
  CHECK(q3 != nullptr);
  if (q3 == nullptr) return;
  CHECK(q3->sound() && q3->edition == content::Edition::full);
  CHECK(says(q3->notes, "it plays without baseq3/pak6.pk3, which is left out"));
  const fs::path to = fresh("update-data");
  content::ImportReport got;
  std::string error;
  CHECK_MSG(content::import_found(*q3, to.string(), &got, &error), error);
  CHECK(fs::exists(to / "q3/baseq3/pak0.pk3") && !fs::exists(to / "q3/baseq3/pak6.pk3"));
}
