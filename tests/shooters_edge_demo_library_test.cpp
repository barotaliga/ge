// The loaded game's recordings kept known for DEMOS (games/shooters_edge/client/demo_library.hpp):
// a real recording of each game this build plays read off a folder into the library's facts,
// another game's refused in words, and the packs' own handed to the page.
//
// ge:summary Tests: each game's sample recording found, read to its scores and searched
// ge:keywords test demo-library recording_reader show_game packed finish_packed demo_folders
// ge:skill replay shooter testing
#include <chrono>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

#include "check.hpp"
#include "console/console.hpp"
#include "replay/library_search.hpp"
#include "shooters_edge/client/client_module.hpp"
#include "shooters_edge/client/demo_library.hpp"
#include "shooters_edge/client/files.hpp"
#include "shooters_edge/client/game_adapter.hpp"
#include "shooters_edge/menu/game_menu.hpp"
#include "vfs/pak.hpp"

namespace fs = std::filesystem;
namespace cl = shooters_edge::client;
namespace gr = ge::replay;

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
    put(root / "mine" / ("match-" + std::string(m->id) + ext), m->sample_recording());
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
    for (const gr::RecordingRef& r : rows->list) {
      const gr::RecordingFacts& f = r->facts;
      if (f.name.starts_with("match-" + id + ".")) {
        ok++;
        CHECK_MSG(f.read == gr::ReadState::ok, id + ": " + f.why);
        CHECK_MSG(!f.map.empty() && f.players.size() >= 2 && f.duration_ms > 0, id);
        const auto hits = gr::search_recordings(*rows, "map:" + f.map, -2, gr::player_today());
        CHECK_MSG(!hits.empty(), id);
      } else if (f.read == gr::ReadState::ok) {
        CHECK_MSG(false, f.name + " is another game's and was read as " + id + "'s");
      } else {
        CHECK(!f.why.empty());
      }
    }
    CHECK_MSG(ok == 1, id);
    CHECK_MSG(menu.demos().count() == rows->size() + 1, id);
  }
  fs::remove_all(root, ec);
}
