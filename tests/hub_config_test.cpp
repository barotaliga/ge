// engine/hub/config.hpp and demo_folders.hpp: hub.cfg sets the hub's settings and the flags win
// over it; a line it does not know is refused with its file and line; `hub_servers` reads `local`
// and port ranges; `hub_games` takes only the games the hub knows and the archive's search shows
// only theirs; a demo folder's recordings are taken where they lie, once, a game's own packed by
// it, one still being written left for the next look.
//
// ge:summary Test: hub.cfg, local servers and demo folders, the games shown
// ge:keywords test hub hub-cfg config hub_servers hub_demos hub_games demo-folders local
// ge:skill net testing
#include "hub/config.hpp"

#include <chrono>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

#include "check.hpp"
#include "hub/archive.hpp"
#include "hub/demo_folders.hpp"
#include "replay/stream.hpp"
#include "temp_dir.hpp"

using namespace ge::hub;
namespace gr = ge::replay;
namespace fs = std::filesystem;

namespace {

fs::path scratch(const char* name) {
  const fs::path dir = fs::temp_directory_path() / "ge_hub_config_test" / name;
  ge::test::clear_dir(dir);
  fs::create_directories(dir);
  return dir;
}

void write(const fs::path& p, const std::string& text) {
  std::ofstream out(p, std::ios::binary);
  out << text;
}

void write(const fs::path& p, const std::vector<uint8_t>& bytes) {
  std::ofstream out(p, std::ios::binary);
  out.write(reinterpret_cast<const char*>(bytes.data()),
            static_cast<std::streamsize>(bytes.size()));
}

// A replay file of `map`, its `variant` word set when given.
std::vector<uint8_t> demo(const std::string& map, const std::string& variant = "") {
  gr::StreamHeader h;
  h.game = "test_game";
  h.meta = {{"map", map}, {"mode", "ffa"}, {"start", "1794450000"}};
  if (!variant.empty()) h.meta.emplace_back("variant", variant);
  h.tracks = {{1, gr::TrackKind::meta, gr::TrackCodec::stored, "meta"}};
  std::vector<uint8_t> out;
  gr::StreamWriter w;
  gr::stream_begin(w, h, out);
  const uint8_t bytes[] = {1, 2, 3};
  gr::stream_add(w, 1, 0, bytes);
  gr::stream_end_block(w, true);
  gr::stream_finish(w, {{"duration_ms", "1000"}});
  return out;
}

// A file written a minute ago (a recording long finished).
void age(const fs::path& p) {
  fs::last_write_time(p, fs::file_time_type::clock::now() - std::chrono::seconds(60));
}

HubSpec two_games() {
  HubSpec s;
  s.games = {"alpha", "beta"};
  s.local_servers = "127.0.0.1:27500-27502 127.0.0.1:27910";
  s.demo_game = [](const DemoRow& r) { return r.variant.empty() ? "alpha" : r.variant; };
  // A game's own recording ("<map>" as text in a `.rec`) packed into a replay file of beta.
  s.demo_endings = {".rec"};
  s.demo_pack = [](std::string_view name, std::span<const uint8_t> rec, std::vector<uint8_t>& out,
                   std::string& error) {
    if (rec.empty()) {
      error = "empty";
      return false;
    }
    out = demo(std::string(rec.begin(), rec.end()), name.ends_with(".rec") ? "beta" : "");
    return true;
  };
  return s;
}

int64_t now_s() {
  return std::chrono::duration_cast<std::chrono::seconds>(
             std::chrono::system_clock::now().time_since_epoch())
      .count();
}

}  // namespace

TEST(hub_cfg_sets_the_settings_and_the_flags_win) {
  const fs::path dir = scratch("cfg");
  write(dir / "hub.cfg",
        "// a community's hub\n"
        "hub_http 8081\n"
        "hub_master \"m.example.org:27900\"\n"
        "hub_games \"alpha\"\n"
        "hub_servers \"\"\n"
        "hub_keep_days 30\n");
  HubOptions o;
  std::string err;
  CHECK(load_hub_cfg((dir / "hub.cfg").string(), o, err));
  CHECK(o.http == 8081 && o.masters == "m.example.org:27900" && o.games == "alpha");
  CHECK(o.servers.empty() && o.demos == "local" && o.keep_days == 30 && o.list_s == 60);
  CHECK(hub_options({"--http=9000", "--cfg=x"}, o, err) && o.http == 9000 && o.keep_days == 30);
  CHECK(o.cfg == (dir / "hub.cfg").string());
  CHECK(hub_cfg_path({"--cfg=/srv/hub.cfg"}) == "/srv/hub.cfg");
}

TEST(hub_cfg_refuses_a_line_it_does_not_know) {
  const fs::path dir = scratch("bad");
  write(dir / "hub.cfg", "hub_http 8081\nhub_htttp 8082\n");
  HubOptions o;
  std::string err;
  CHECK(!load_hub_cfg((dir / "hub.cfg").string(), o, err));
  CHECK(err.find("hub.cfg:2") != std::string::npos && err.find("hub_htttp") != std::string::npos);
  CHECK(!load_hub_cfg((dir / "missing.cfg").string(), o, err) &&
        err.find("--cfg") != std::string::npos);
}

TEST(hub_servers_reads_local_and_port_ranges) {
  const HubSpec s = two_games();
  std::vector<ge::net::Address> out;
  std::string err;
  CHECK(hub_server_list(s, "local", out, err) && out.size() == 4);
  CHECK(out.size() == 4 && out[0] == ge::net::ipv4(127, 0, 0, 1, 27500) &&
        out[3] == ge::net::ipv4(127, 0, 0, 1, 27910));
  CHECK(hub_server_list(s, "local, 10.0.0.2:27500", out, err) && out.size() == 5);
  CHECK(hub_server_list(s, "", out, err) && out.empty());
  CHECK(!hub_server_list(s, "10.0.0.2", out, err) && err.find("host:port") != std::string::npos);
  CHECK(!hub_server_list(s, "10.0.0.2:1-9000", out, err));
}

TEST(hub_games_takes_only_the_games_the_hub_knows) {
  const HubSpec s = two_games();
  std::vector<std::string> games;
  std::string err;
  CHECK(hub_game_list(s, "beta alpha beta", games, err) && games.size() == 2);
  CHECK(hub_game_list(s, "", games, err) && games.empty());
  CHECK(!hub_game_list(s, "gamma", games, err) && err.find("alpha beta") != std::string::npos);
  HubSpec one;
  CHECK(!hub_game_list(one, "alpha", games, err) && err.find("one game") != std::string::npos);
}

TEST(hub_shows_only_the_games_it_is_set_to) {
  Archive a;
  std::string err;
  CHECK(archive_add(a, demo("dm1"), 100, {}, err) == AddResult::added);
  CHECK(archive_add(a, demo("q2dm1", "beta"), 100, {}, err) == AddResult::added);
  const HubSpec s = two_games();
  a.shown = [&](const DemoRow& r) { return s.demo_game(r) == "beta"; };
  const DemoPage page = archive_search(a, DemoQuery{}, 200);
  CHECK(page.total == 1 && page.rows.size() == 1 && page.rows[0]->map == "q2dm1");
  CHECK(archive_find(a, a.rows[0].sha) != nullptr);  // kept, only not listed
}

TEST(demo_folders_take_recordings_where_they_lie) {
  const fs::path dir = scratch("demos"), store = scratch("archive");
  fs::create_directories(dir / "q1" / "demos");
  write(dir / "q1" / "demos" / "duel.ged", demo("dm6"));
  write(dir / "q1" / "demos" / "mine.rec", std::string("e1m1"));
  write(dir / "q1" / "demos" / "packed.rec", std::string("e1m2"));
  write(dir / "q1" / "demos" / "packed.ged", demo("e1m2", "beta"));
  write(dir / "q1" / "demos" / "empty.rec", std::string());
  write(dir / "notes.txt", std::string("not a demo"));
  for (const auto& e : fs::recursive_directory_iterator(dir))
    if (e.is_regular_file()) age(e.path());
  write(dir / "q1" / "demos" / "live.rec", std::string("dm4"));  // still being written
  Archive a;
  std::string err;
  CHECK(archive_open(a, store.string(), err));
  const HubSpec s = two_games();
  DemoFolders f;
  f.dirs = hub_demo_folders(s, dir.string());
  std::vector<std::string> errors;
  CHECK(demo_folders_scan(f, a, s, now_s(), errors) == 3);
  CHECK(a.rows.size() == 3 && errors.size() == 1 && errors[0].find("empty") != std::string::npos);
  for (const DemoRow& r : a.rows) {
    CHECK(r.tags.size() == 1 && r.tags[0] == kLocalTag);
    if (r.map == "e1m1") CHECK(r.variant == "beta");  // packed by the game, its ending's game
  }
  CHECK(fs::exists(dir / "q1" / "demos" / "duel.ged"));  // left where it lies
  errors.clear();
  CHECK(demo_folders_scan(f, a, s, now_s(), errors) == 0 && errors.empty());
  age(dir / "q1" / "demos" / "live.rec");
  CHECK(demo_folders_scan(f, a, s, now_s(), errors) == 1 && a.rows.size() == 4);
  ge::test::clear_dir(fs::temp_directory_path() / "ge_hub_config_test");
}
