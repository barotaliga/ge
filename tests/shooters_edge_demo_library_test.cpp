// The loaded game's recordings kept known for DEMOS
// (games/shooters_edge/client/demos/demo_library.hpp): a real recording of each game this build
// plays read off a folder into the library's facts, another game's left out of the list, and the
// packs' own handed to the page.
//
// ge:summary Tests: each game's sample recording found, read to its scores and searched
// ge:keywords test demo-library recording_reader show_game packed finish_packed demo_folders
// ge:keywords other_game open_own_demo shared-folder
// ge:skill replay shooter testing
#include <chrono>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

#include "assets/sha256.hpp"
#include "check.hpp"
#include "console/console.hpp"
#include "core/file_time.hpp"
#include "replay/demo_name.hpp"
#include "replay/library_search.hpp"
#include "replay/metadata_index.hpp"
#include "replay/metadata_own.hpp"
#include "shooters_edge/client/content/files.hpp"
#include "shooters_edge/client/demos/demo_beside.hpp"
#include "shooters_edge/client/demos/demo_facts.hpp"
#include "shooters_edge/client/demos/demo_library.hpp"
#include "shooters_edge/client/demos/demo_v2.hpp"
#include "shooters_edge/client/module/client_module.hpp"
#include "shooters_edge/client/module/game_adapter.hpp"
#include "shooters_edge/menu/game_menu.hpp"
#include "vfs/pak.hpp"

namespace fs = std::filesystem;
namespace cl = shooters_edge::client;
namespace gr = ge::replay;
namespace md = ge::replay::metadata;

namespace {

void put(const fs::path& p, const std::vector<uint8_t>& bytes) {
  fs::create_directories(p.parent_path());
  std::ofstream(p, std::ios::binary)
      .write(reinterpret_cast<const char*>(bytes.data()),
             static_cast<std::streamsize>(bytes.size()));
  // Long finished: one written this second waits, as a recording under way does.
  fs::last_write_time(p, fs::file_time_type::clock::now() - std::chrono::hours(24));
}

}  // namespace

TEST(demo_library_reads_each_games_recordings_with_its_own_reader) {
  const fs::path root = fs::temp_directory_path() / "ge_se_demo_library";
  std::error_code ec;
  fs::remove_all(root, ec);
  std::vector<const cl::ClientModule*> games;
  for (const cl::ClientModule* m : cl::client_modules())
    if (m->sample_recording != nullptr) games.push_back(m);
  CHECK(!games.empty());
  for (const cl::ClientModule* m : games) {
    const cl::GameAdapter& adapter = cl::adapter_of(m->id);
    const std::string ext(adapter.game->demo_extensions.front());
    std::vector<uint8_t> ged;
    std::string error;
    CHECK_MSG(cl::pack_demo(m->sample_recording(), ged, error), error);
    put(root / "mine" / ("match-" + std::string(m->id) + ext), m->sample_recording());
    put(root / "mine" / ("match-" + std::string(m->id) + ".ged"), ged);
  }
  for (const cl::ClientModule* m : games) {
    const std::string id(m->id);
    const cl::GameAdapter& adapter = cl::adapter_of(m->id);
    // The same recording in the game's packs too.
    std::vector<uint8_t> pak;
    std::string error;
    CHECK(ge::vfs::write_pak(
        {{"demos/own" + std::string(adapter.game->demo_extensions.front()), m->sample_recording()}},
        &pak, &error));
    cl::SearchPath files;
    CHECK_MSG(cl::add_archive(files, "pak0.pak", std::move(pak), error), error);
    ge::console::Console con;
    shooters_edge::menu::GameMenu menu;
    cl::DemoLibrary demos;
    con.add_command("playdemo", "", [](ge::console::Console&, const ge::console::Args&) {});
    menu.add_cvars(con);
    demos.attach(con, menu, {});
    gr::add_recording_folder(con.cvars(), (root / "mine").string());
    demos.show_game(adapter, files.vfs, (root / "game").string());
    demos.library().run_now();
    demos.finish_packed();
    shooters_edge::menu::Host host{.console = &con};
    menu.show(host, "demos");
    const auto rows = demos.library().rows();
    size_t ok = 0;
    bool scored = false;  // a recording that tells no score cannot be known for another's copy
    for (const gr::RecordingRef& r : rows->list) {
      const gr::RecordingFacts& f = r->facts;
      if (f.name.starts_with("match-" + id + ".")) {
        ok++;
        CHECK_MSG(f.read == gr::ReadState::ok, id + ": " + f.why);
        CHECK_MSG(!f.map.empty() && f.players.size() >= 2 && f.duration_ms > 0, id);
        for (const gr::RecordedPlayer& p : f.players) scored = scored || p.score != gr::kNoFigure;
        const auto hits = gr::search_recordings(*rows, "map:" + f.map, -2, gr::player_today());
        CHECK_MSG(!hits.empty(), id);
      } else {
        CHECK_MSG(false, f.name + " is another game's and stands in " + id + "'s list");
      }
    }
    CHECK_MSG(ok == 2, id);  // its own form and ours, in the folder they all share
    // Two forms of one match are copies, one row; the packs' own another.
    CHECK_MSG(menu.demos().count() == (scored ? 2 : 3),
              id + ": " + std::to_string(menu.demos().count()));
  }
  fs::remove_all(root, ec);
}

// A folder two games share: the ending they share (.ged, ours) is told by what the file holds, and
// each game opens its own alone. Nothing is wrong with the other's, so it is no unreadable demo.
TEST(demo_library_tells_whose_recording_a_shared_ending_is) {
  std::vector<const cl::ClientModule*> games;
  for (const cl::ClientModule* m : cl::client_modules())
    if (m->sample_recording != nullptr) games.push_back(m);
  for (const cl::ClientModule* of : games) {
    const std::vector<uint8_t> plain = of->sample_recording();
    std::vector<uint8_t> ged;
    std::string error;
    CHECK_MSG(cl::pack_demo(plain, ged, error), std::string(of->id) + ": " + error);
    for (const cl::ClientModule* m : games) {
      std::string who(of->id);
      who.append("'s asked for by ").append(m->id).append(": ");
      const cl::GameAdapter& adapter = cl::adapter_of(m->id);
      for (const std::vector<uint8_t>& bytes : {ged, plain}) {
        gr::RecordingFacts facts;
        std::string why;
        const cl::ListedDemo read = cl::list_demo_bytes(bytes, "match.ged", &adapter, facts, why);
        CHECK_MSG(read == (m == of ? cl::ListedDemo::read : cl::ListedDemo::other_game), who + why);
        if (m != of) CHECK_MSG(why.find("another game") != std::string::npos, who + why);
      }
    }
  }
}

// What only one game's players record is never looked for by another.
TEST(demo_library_lists_a_games_own_endings) {
  const auto takes = [](const cl::GameAdapter& a, std::string_view ending) {
    for (const std::string_view e : a.game->demo_extensions)
      if (e == ending) return true;
    return false;
  };
  for (const cl::ClientModule* m : cl::client_modules()) {
    const cl::GameAdapter& a = cl::adapter_of(m->id);
    CHECK_MSG(takes(a, ".ged"), std::string(m->id));
    CHECK_MSG(takes(a, ".mvd") == (m->id == std::string_view("q1")), std::string(m->id));
    CHECK_MSG(takes(a, ".dem") == (m->id == std::string_view("q1")), std::string(m->id));
  }
}

// A `.ged` that carries its own description is listed by it, to the last letter of a coloured name,
// and never read past its end; one of another game is still another game's.
TEST(demo_library_lists_a_recording_by_its_own_description) {
  const fs::path file = fs::temp_directory_path() / "ge_se_demo_own" / "own.ged";
  for (const cl::ClientModule* m : cl::client_modules()) {
    if (m->sample_recording == nullptr || m->metadata_games.empty()) continue;
    const std::string id(m->id);
    std::vector<uint8_t> ged;
    std::string why;
    CHECK_MSG(cl::pack_demo(m->sample_recording(), ged, why), why);
    md::Demo own;
    own.game = std::string(m->metadata_games.front());
    own.start = "2008-08-12T00:21:18";
    md::Player anna;
    anna.id = 1, anna.name = "anna", anna.raw_name = md::raw_text("\xe1nna");
    own.players = {anna};
    md::Match match;
    match.map = "only_said_here";
    md::MatchPlayer row;
    row.player = 1, row.score = 7;
    match.players = {row};
    own.matches = {match};
    CHECK_MSG(md::write_own(ged, own, why), why);
    put(file, ged);
    for (const bool whole : {false, true}) {
      gr::RecordingFacts f;
      f.path = "kept";
      const cl::GameAdapter& adapter = cl::adapter_of(m->id);
      const cl::ListedDemo read = whole ? cl::list_demo_bytes(ged, "own.ged", &adapter, f, why)
                                        : cl::list_demo_file(file.string(), &adapter, f, why);
      CHECK_MSG(read == cl::ListedDemo::read, why);
      CHECK_MSG(f.map == "only_said_here" && f.path == "kept" && f.game == id, id + " " + f.map);
      CHECK_MSG(f.players.size() == 1 && f.players[0].name == "\xe1nna" && f.players[0].score == 7,
                id);
      // No zone said: the same clock on this machine's wall.
      CHECK(f.start_s + gr::local_utc_offset(f.start_s) == 1218500478);
    }
    for (const cl::ClientModule* other : cl::client_modules()) {
      if (other == m) continue;
      gr::RecordingFacts f;
      CHECK(cl::list_demo_file(file.string(), &cl::adapter_of(other->id), f, why) ==
            cl::ListedDemo::other_game);
    }
  }
  std::error_code ec;
  fs::remove_all(file.parent_path(), ec);
}

// What lies beside a demo tells of it only when it is about these very bytes: its own metadata file
// first, then an index of its folder or of one above it.
TEST(demo_library_lists_a_demo_by_the_metadata_beside_it) {
  const fs::path root = fs::temp_directory_path() / "ge_se_demo_beside";
  std::error_code ec;
  fs::remove_all(root, ec);
  for (const cl::ClientModule* m : cl::client_modules()) {
    if (m->sample_recording == nullptr || m->metadata_games.empty()) continue;
    const std::string id(m->id);
    const std::vector<uint8_t> bytes = m->sample_recording();
    // No ending of the game's own needed: the bytes tell whose it is.
    const fs::path file = root / id / "old" / "duel.demo";
    const fs::path index = root / id / md::kIndexName;
    put(file, bytes);
    const auto put_text = [](const fs::path& p, const std::string& text) {
      put(p, std::vector<uint8_t>(text.begin(), text.end()));
    };
    const auto told = [&](const char* map) {
      md::Demo d;
      d.filename = "old/duel.demo";
      d.game = std::string(m->metadata_games.front());
      d.size = static_cast<int64_t>(bytes.size());
      d.maps = std::vector<std::string>{map};
      return d;
    };
    const auto put_index = [&](const md::Demo& d) {
      md::Metadata all;
      all.index = true;
      all.demos = {d};
      put_text(index, md::write_index(all));
    };
    const auto listed = [&](const cl::ClientModule* game = nullptr) {
      gr::RecordingFacts f;
      std::string why;
      const cl::ListedDemo read =
          cl::list_demo_file(file.string(), &cl::adapter_of((game ? game : m)->id), f, why);
      return read == cl::ListedDemo::read ? f.map : read == cl::ListedDemo::refused ? "-" : "other";
    };
    const std::string played = listed();
    const std::string sha = ge::assets::sha256_hex(bytes);

    md::Demo d = told("by_time");
    d.modified = md::date_text(ge::core::unix_seconds(fs::last_write_time(file)));
    put_index(d);
    CHECK_MSG(listed() == "by_time", id + " " + listed());
    for (const cl::ClientModule* other : cl::client_modules())
      if (other != m) CHECK_MSG(listed(other) == "other", id + " as " + std::string(other->id));

    d = told("by_hash_"), d.modified = "2001-01-01T00:00:00Z", d.sha256 = sha;
    put_index(d);
    CHECK_MSG(listed() == "by_hash_", id + " " + listed());

    d = told("another_file"), d.sha256 = std::string(64, '0');
    put_index(d);
    CHECK_MSG(listed() == played, id + " " + listed());
    d = told("told_in_part"), d.sha256 = sha, d.problems = std::vector<std::string>{"cut short"};
    put_index(d);
    CHECK_MSG(listed() == played, id + " " + listed());

    d = told("indexed"), d.sha256 = sha;
    put_index(d);
    d.filename = "duel.demo", d.maps = std::vector<std::string>{"corrected"};
    put_text(md::metadata_beside(file), md::write_metadata(d));
    CHECK_MSG(listed() == "corrected", id + " " + listed());
    put_text(md::metadata_beside(file), "{ not json");
    CHECK_MSG(listed() == "indexed", id + " " + listed());
  }
  fs::remove_all(root, ec);
}

TEST(demo_library_notices_what_is_put_beside_a_demo) {
  const fs::path root = fs::temp_directory_path() / "ge_se_demo_beside_number";
  std::error_code ec;
  fs::remove_all(root, ec);
  const fs::path file = root / "old" / "duel.mvd";
  put(file, {1, 2, 3});
  const uint64_t alone = cl::beside_number(file.string());
  put(file.string() + ".json", {'{', '}'});
  const uint64_t beside = cl::beside_number(file.string());
  put(root / md::kIndexName, {'{', '}'});
  const uint64_t both = cl::beside_number(file.string());
  CHECK(beside != alone && both != beside && both != alone);
  CHECK(cl::beside_number(file.string()) == both);
  put(root / md::kIndexName, {'{', ' ', '}'});
  CHECK(cl::beside_number(file.string()) != both);
  fs::remove(file.string() + ".json", ec);
  fs::remove(root / md::kIndexName, ec);
  CHECK(cl::beside_number(file.string()) == alone);
  CHECK(cl::beside_number((root / "old" / "duel.ged").string()) == 0);
  fs::remove_all(root, ec);
}
