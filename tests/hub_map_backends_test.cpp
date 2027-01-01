// engine/hub/map_backends.hpp, with the folders beside the viewer's packs (content.hpp) and the
// browse's words (browse.hpp): a map name handed on only when plain, a content path read as its
// map, each game's text and folder handed to the game at start, the settings `hub_map_backends_*`
// in hub.cfg; a subfolder's loose map listed and packed; a demo whose map the packs lack waits
// while the fake game fetches it, is packed again once it is in, and says why when it failed; a
// browse word that does not resolve is left out with the others kept, and the status line's next
// step when no master answers.
//
// ge:summary Test: maps the hub lacks fetched by a fake game, folders beside packs, browse words
// ge:keywords test hub map-backends fetched map_gate subfolder loose-map browse_words browse_line
// ge:skill net testing
#include "hub/map_backends.hpp"

#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

#include "check.hpp"
#include "hub/archive.hpp"
#include "hub/browse.hpp"
#include "hub/config.hpp"
#include "hub/content.hpp"
#include "hub/main.hpp"
#include "hub/stills.hpp"
#include "hub/watch.hpp"
#include "replay/stream.hpp"
#include "temp_dir.hpp"
#include "vfs/pak.hpp"
#include "web/file_list.hpp"

using namespace ge::hub;
namespace gr = ge::replay;
namespace fs = std::filesystem;

namespace {

bool has(const std::string& s, const std::string& part) {
  return s.find(part) != std::string::npos;
}

std::vector<uint8_t> bytes(const std::string& s) { return {s.begin(), s.end()}; }

std::vector<uint8_t> demo_file(const std::string& map) {
  gr::StreamHeader h;
  h.game = "test_game";
  h.meta = {{"map", map}, {"mode", "duel"}};
  h.tracks = {{1, gr::TrackKind::meta, gr::TrackCodec::stored, "meta"}};
  std::vector<uint8_t> out;
  gr::StreamWriter w;
  gr::stream_begin(w, h, out);
  const uint8_t c[] = {1};
  gr::stream_add(w, 1, 0, c);
  gr::stream_end_block(w, true);
  gr::stream_finish(w, {{"duration_ms", "1000"}});
  return out;
}

void write(const fs::path& p, const std::vector<uint8_t>& b) {
  fs::create_directories(p.parent_path());
  std::ofstream(p, std::ios::binary)
      .write(reinterpret_cast<const char*>(b.data()), static_cast<std::streamsize>(b.size()));
}

// The fake game: what it says of each map, and what it was asked.
struct Game {
  MapWanted next;
  std::vector<std::string> asked;
  std::vector<std::string> started;  // game|text|dir
};

HubSpec spec(Game* g) {
  HubSpec s;
  s.game = "Test Game";
  s.id = "test_game";
  s.demo_files = [](std::span<const uint8_t> demo, std::vector<std::string>& names,
                    std::string& error) {
    gr::StreamReader r;
    if (!gr::read_stream_header(demo, r, error)) return false;
    for (const auto& [k, v] : r.header.meta)
      if (k == "map") names = {"maps/" + v + ".bsp", "maps/" + v + ".lit"};
    return true;
  };
  s.map_files = [](std::string_view map, const ge::vfs::SearchPath&,
                   std::vector<std::string>& names, std::string&) {
    names = {"maps/" + std::string(map) + ".bsp"};
    return true;
  };
  if (g != nullptr) {
    s.map_backends = [g](std::string_view game, std::string_view text, const std::string& dir,
                         std::string& error) {
      g->started.push_back(std::string(game) + "|" + std::string(text) + "|" + dir);
      if (text == "refuse") {
        error = "no such source";
        return false;
      }
      return true;
    };
    s.map_wanted = [g](std::string_view game, std::string_view map) {
      g->asked.push_back(std::string(game) + ":" + std::string(map));
      return g->next;
    };
  }
  return s;
}

struct Fixture {
  fs::path dir, viewer;
  Archive archive;
  Site site;
  DemoRow far;

  explicit Fixture(const char* name) {
    dir = fs::temp_directory_path() / name;
    ge::test::clear_dir(dir);
    viewer = dir / "viewer";
    fs::create_directories(viewer);
    std::ofstream(viewer / "test_game_viewer.js") << "// the loader\n";
    std::ofstream(viewer / "test_game_viewer.wasm", std::ios::binary) << std::string("\0asm", 4);
    std::ofstream(viewer / "test_game_play.js") << "// the player\n";
    std::ofstream(viewer / "test_game_play.wasm", std::ios::binary) << std::string("\0asm", 4);
    std::vector<uint8_t> pak;
    std::string error;
    CHECK(ge::vfs::write_pak({{"maps/near.bsp", bytes("near")}}, &pak, &error));
    write(viewer / "pak0.pak", pak);
    CHECK(archive_open(archive, (dir / "archive").string(), error));
    CHECK(archive_add(archive, demo_file("far"), 1, {}, error, &far) == AddResult::added);
    site.archive = &archive;
    site.viewer_dir = viewer.string();
  }
  ~Fixture() { ge::test::clear_dir(dir); }
};

}  // namespace

TEST(only_plain_map_names_are_handed_on) {
  const HubSpec s = spec(nullptr);
  CHECK(map_fetch_name_ok("dm2") && map_fetch_name_ok("q3dm17") && map_fetch_name_ok("a+b-c_d.e"));
  CHECK(!map_fetch_name_ok("") && !map_fetch_name_ok(".x") && !map_fetch_name_ok("a/b"));
  CHECK(!map_fetch_name_ok("a b") && !map_fetch_name_ok(std::string(65, 'a')));
  CHECK(map_of_path(s, "maps/aerowalk.bsp") == "aerowalk");
  CHECK(map_of_path(s, "MAPS/Ztndm3.BSP") == "ztndm3");
  CHECK(map_of_path(s, "maps/aerowalk.lit").empty());
  CHECK(map_of_path(s, "maps/sub/x.bsp").empty());
  CHECK(map_of_path(s, "sound/x.bsp").empty());
  CHECK(fetched_dir("v", "q1") == (fs::path("v") / "fetched-q1").string());
  CHECK(fetched_dir("v", "") == (fs::path("v") / "fetched").string());
}

TEST(each_games_text_and_folder_handed_over_at_start) {
  Game g;
  HubSpec s = spec(&g);
  s.games = {"q1", "q2"};
  const fs::path dir = fs::temp_directory_path() / "ge-hub-map-backends-start";
  ge::test::clear_dir(dir);
  const std::vector<std::string> lines = map_backends_start(
      s, {{"q1", "https://maps.example/core/"}, {"q2", "refuse"}, {"q9", "x"}, {"", ""}},
      dir.string());
  CHECK(g.started.size() == 2);
  CHECK(g.started[0] == "q1|https://maps.example/core/|" + fetched_dir(dir.string(), "q1"));
  CHECK(fs::is_directory(fetched_dir(dir.string(), "q1")));
  CHECK(lines.size() == 2);
  CHECK(has(lines[0], "hub_map_backends_q2: no such source"));
  CHECK(has(lines[1], "hub_map_backends_q9 names no game"));
  CHECK(has(map_backends_start(s, {{"q1", "x"}}, "")[0], "needs the viewer's folder"));
  ge::test::clear_dir(dir);
}

TEST(map_backends_settings_in_hub_cfg) {
  HubSpec s = spec(nullptr);
  s.games = {"q1", "q3"};
  HubOptions o;
  seed_map_backends(s, o);
  const fs::path dir = fs::temp_directory_path() / "ge-hub-map-backends-cfg";
  ge::test::clear_dir(dir);
  fs::create_directories(dir);
  std::ofstream(dir / "hub.cfg") << "hub_map_backends_q1 \"https://maps.example/core/\"\n"
                                    "hub_demo_relays \"relay.example:28000 browsed\"\n"
                                    "hub_demo_relays_every 60\n";
  std::string error;
  CHECK(load_hub_cfg((dir / "hub.cfg").string(), o, error));
  CHECK(o.map_backends["q1"] == "https://maps.example/core/");
  CHECK(o.map_backends["q3"].empty());
  CHECK(o.demo_relays == "relay.example:28000 browsed" && o.demo_relays_every == 60);
  CHECK(hub_options({"--map-backends-q3=x", "--demo-relays=a:1"}, o, error));
  CHECK(o.map_backends["q3"] == "x" && o.demo_relays == "a:1");
  CHECK(!hub_options({"--demo-relays-every=5"}, o, error));
  ge::test::clear_dir(dir);
}

TEST(a_subfolders_loose_map_is_listed_and_packed) {
  Fixture f("ge-hub-map-backends-folders");
  const HubSpec s = spec(nullptr);
  CHECK(viewer_maps(f.site) == std::vector<std::string>{"near"});
  write(f.viewer / "extra" / "maps" / "loose.bsp", bytes("loose map"));
  write(f.viewer / ".hidden" / "maps" / "secret.bsp", bytes("no"));
  std::vector<uint8_t> pak;
  std::string error;
  CHECK(ge::vfs::write_pak({{"maps/packed.bsp", bytes("in its own pack")}}, &pak, &error));
  write(f.viewer / "extra" / "maps" / "packed.pak", pak);
  const std::vector<std::string> maps = viewer_maps(f.site);  // the folder's change seen
  CHECK((maps == std::vector<std::string>{"loose", "near", "packed"}));
  ContentPack pack;
  CHECK(map_content(f.site, s, "loose", pack, error));
  CHECK(pack.files == 1 && pack.missing_maps.empty());
  CHECK(map_content(f.site, s, "packed", pack, error));
  CHECK(pack.files == 1);
  CHECK(!map_content(f.site, s, "secret", pack, error));
  CHECK(pack.missing_maps == std::vector<std::string>{"secret"});
}

TEST(a_lacking_map_waits_is_packed_once_in_and_says_why_it_failed) {
  Fixture f("ge-hub-map-backends-demo");
  Game g;
  const HubSpec s = spec(&g);
  Poller p;
  ContentPack pack;
  std::string error;
  CHECK(demo_content(f.site, s, f.far.sha, pack, error));
  CHECK(pack.missing_maps == std::vector<std::string>{"far"});  // the .lit is no map
  // On its way: the page waits and asks again each second, with no viewer yet.
  g.next = {MapWant::fetching, 2048, "maps.example", ""};
  Answer a;
  CHECK(watch_answer(p, s, "/demo/" + f.far.sha, 0, f.site, a));
  CHECK(has(a.body, "Fetching the map from maps.example: 2 kB</p>"));
  CHECK(has(a.body, "class=\"mapname\">far</span>") && has(a.body, "class=\"run\""));
  CHECK(has(a.body, "http-equiv=\"refresh\" content=\"1\""));
  CHECK(!has(a.body, "<canvas"));
  CHECK(a.max_age_s == 0);
  CHECK(g.asked.back() == ":far");
  // Failed: the page says so with the reason, and shows the viewer as before.
  g.next = {MapWant::failed, 0, "", "no source has it"};
  CHECK(watch_answer(p, s, "/demo/" + f.far.sha, 0, f.site, a));
  CHECK(has(a.body, "does not have the map <b>far</b>") && has(a.body, "no source has it"));
  CHECK(has(a.body, "<canvas"));
  // No source: today's line alone.
  g.next = {};
  CHECK(watch_answer(p, s, "/demo/" + f.far.sha, 0, f.site, a));
  CHECK(has(a.body, "does not have the map <b>far</b>"));
  // In: the game wrote it into its folder; the pack is made again with it.
  write(fetched_dir(f.site.viewer_dir, "") + "/maps/far.bsp", bytes("the far map"));
  g.next = {MapWant::ready, 0, "", ""};
  CHECK(watch_answer(p, s, "/demo/" + f.far.sha, 0, f.site, a));
  CHECK(!has(a.body, "Fetching") && !has(a.body, "does not have the map"));
  CHECK(demo_content(f.site, s, f.far.sha, pack, error));
  CHECK(pack.missing_maps.empty() && pack.files == 1);
  CHECK(has(a.body, content_path(pack.sha)));
}

TEST(map_gate_reads_every_lacking_map) {
  Game g;
  const HubSpec s = spec(&g);
  g.next = {MapWant::ready, 0, "", ""};
  CHECK(map_gate(s, "q1", {"a", "b"}).state == MapWant::ready);
  CHECK(g.asked == (std::vector<std::string>{"q1:a", "q1:b"}));
  CHECK(map_gate(s, "q1", {"bad/name"}).state == MapWant::none);  // never handed on
  CHECK(g.asked.size() == 2);
  CHECK(map_gate(spec(nullptr), "q1", {"a"}).state == MapWant::none);
}

// A record that does not say its game (a classic server's own status): every game is asked in
// order.
TEST(a_map_of_an_unknown_game_is_asked_of_every_game) {
  Game g;
  HubSpec s = spec(&g);
  s.games = {"q1", "q2"};
  s.map_wanted = [&](std::string_view game, std::string_view) {
    g.asked.push_back(std::string(game));
    return game == "q2" ? MapWanted{MapWant::fetching, 10, "maps.example", ""}
                        : MapWanted{MapWant::failed, 0, "", "not there"};
  };
  CHECK(map_gate(s, "", {"far"}).state == MapWant::fetching);
  CHECK(g.asked == (std::vector<std::string>{"q1", "q2"}));
  const MapGate known = map_gate(s, "q1", {"far"});  // a known game is asked alone
  CHECK(known.state == MapWant::failed && has(known.html, "not there") && g.asked.size() == 3);
  map_fetch_log_reset();
}

// A live broadcast of a match on a map the packs lack: the Watch page waits while it is fetched,
// then hands the viewer every pack and the map's own pack after them (the viewer finds a map in a
// folder beside the packs only so).
TEST(a_live_matchs_fetched_map_reaches_the_watch_page) {
  Fixture f("ge-hub-map-backends-watch");
  Game g;
  HubSpec s = spec(&g);
  s.game_of = [](const ge::net::Status&) { return std::string("q1"); };
  map_fetch_log_reset();
  Poller p;
  HubNode tv;
  tv.address = ge::net::sim_address(1, 27970);
  tv.kind = ge::net::NodeKind::tv;
  tv.have = true;
  tv.status.keys = {{"web", "27971"}, {"viewers", "0"}, {"delay_s", "2"}};
  HubNode server;
  server.address = ge::net::sim_address(2, 28501);
  server.kind = ge::net::NodeKind::game;
  server.have = true;
  server.status.name = "Dallas";
  server.status.map = "aerowalk";
  ge::net::StatusStream st;
  st.node = tv.address;
  st.stream = 1;
  server.status.streams.push_back(st);
  p.nodes = {tv, server};
  const std::string path = "/watch/sim:1:27970/1";
  g.next = {MapWant::fetching, 4096, "maps.example", ""};
  Answer a;
  CHECK(watch_answer(p, s, path, 0, f.site, a));
  CHECK(has(a.body, "Fetching the map from maps.example: 4 kB</p>"));
  CHECK(has(a.body, "http-equiv=\"refresh\" content=\"1\"") && !has(a.body, "<canvas"));
  CHECK(g.asked.back() == "q1:aerowalk");
  write(fetched_dir(f.site.viewer_dir, "q1") + "/maps/aerowalk.bsp", bytes("the aerowalk map"));
  g.next = {MapWant::ready, 0, "", ""};
  CHECK(watch_answer(p, s, path, 0, f.site, a));
  CHECK(!has(a.body, "Fetching") && !has(a.body, "does not have the map"));
  ContentPack pack;
  std::string error;
  CHECK(map_content(f.site, s, "aerowalk", pack, error));
  const size_t packs = a.body.find("--pack=/viewer/pak0.pak");
  const size_t own = a.body.find("--pack=/" + content_path(pack.sha));
  CHECK(packs != std::string::npos && own != std::string::npos && packs < own);
  CHECK(has(a.body, "--tv=/live/"));
  // The log: the fetch begun, then in.
  const std::vector<std::string> lines = map_fetch_lines(s, 0);
  CHECK(lines.size() == 2);
  CHECK(lines[0] == "fetching the map aerowalk of q1 from maps.example");
  CHECK(lines[1] == "the map aerowalk of q1 fetched from maps.example: 4 kB");
  // A map the packs hold: the viewer gets the packs alone, as before.
  p.nodes[1].status.map = "near";
  CHECK(watch_answer(p, s, path, 0, f.site, a));
  CHECK(has(a.body, "--pack=/viewer/pak0.pak") && !has(a.body, "--pack=/content/"));
}

// The log follows a fetch that ends with no page asked: `map_fetch_lines` asks the game again.
TEST(the_map_fetch_log_follows_a_fetch_to_its_end) {
  Game g;
  const HubSpec s = spec(&g);
  map_fetch_log_reset();
  g.next = {MapWant::fetching, 100, "maps.example", ""};
  CHECK(map_gate(s, "q1", {"dm9"}).state == MapWant::fetching);
  CHECK(map_gate(s, "q1", {"dm9"}).state == MapWant::fetching);  // one line, not two
  CHECK(map_fetch_lines(s, 0) ==
        std::vector<std::string>{"fetching the map dm9 of q1 from maps.example"});
  g.next = {MapWant::failed, 0, "", "no source has it"};
  CHECK(map_fetch_lines(s, 500000).empty());  // asked again at most once a second
  CHECK(map_fetch_lines(s, 1000000) ==
        std::vector<std::string>{"the map dm9 of q1 could not be fetched: no source has it"});
  CHECK(map_fetch_lines(s, 3000000).empty());
  g.next = {};  // a map no source is asked for says nothing
  map_gate(s, "q1", {"dm10"});
  CHECK(map_fetch_lines(s, 4000000).empty());
}

// The front page's pictures: a live match's map the content lacks is fetched ahead, one at a time.
TEST(a_live_matchs_lacking_map_is_fetched_ahead) {
  HubStills hooks;
  hooks.render = [](std::string_view, std::string_view, std::string_view, int, int, CardPicture&,
                    std::string&) { return false; };
  hooks.key = [](std::string_view, std::string_view, std::string_view map, int, int) {
    return map == "held" ? std::string("k") : std::string();
  };
  StillsConfig sc;
  sc.thread = false;
  const Stills stills(hooks, sc);
  Game g;
  HubSpec s = spec(&g);
  s.games = {"q1"};
  Poller p;
  for (const char* map : {"held", "far", "farther", "idle"}) {
    HubNode n;
    n.have = true;
    n.kind = ge::net::NodeKind::game;
    n.status.map = map;
    if (n.status.map != "idle") n.status.players.resize(1);
    p.nodes.push_back(n);
  }
  MapsAhead a;
  g.next = {MapWant::fetching, 0, "maps.example", ""};
  maps_ahead(a, s, p, stills, 0);
  CHECK(a.map == "far" && g.asked == std::vector<std::string>{"q1:far"});
  maps_ahead(a, s, p, stills, 5'000'000);
  CHECK(a.map == "far");  // still on its way: the next waits
  g.next = {MapWant::ready, 0, "", ""};
  maps_ahead(a, s, p, stills, 10'000'000);
  CHECK(a.map.empty() && g.asked.back() == "q1:farther");
  const size_t asked = g.asked.size();
  maps_ahead(a, s, p, stills, 15'000'000);
  CHECK(g.asked.size() == asked);  // each asked for once, and nobody plays on `idle`
}

TEST(a_browse_word_that_does_not_resolve_is_left_out) {
  std::vector<ge::net::Address> out;
  const std::vector<std::string> lines =
      browse_words("127.0.0.1:27000, master.example:99999 127.0.0.1:27001", out);
  CHECK(out.size() == 2);
  CHECK(lines.size() == 1 && has(lines[0], "master.example:99999 left out, the others are asked"));
  Browse b;
  CHECK(!has(browse_line(b), "next:"));
  b.list.stats.master_asks = 3;
  CHECK(has(browse_line(b), "3 master asks, 0 answered") && has(browse_line(b), "send UDP out"));
  b.list.stats.master_replies = 1;
  CHECK(!has(browse_line(b), "send UDP out"));
}

// A page that asks for a map's files by address: a wait while it is fetched, then the list.
TEST(a_lacking_maps_list_is_a_wait_until_it_is_in) {
  Fixture f("ge-hub-map-backends-list");
  Game g;
  const HubSpec s = spec(&g);
  f.site.unix_s = 5000;
  const auto get = [&](const std::string& map) {
    Answer a;
    CHECK(content_answer("/content/map/" + map + ".files", f.site, a, &s));
    return a;
  };
  CHECK(get("near").code == 200 && g.asked.empty());
  g.next = {MapWant::fetching, 2048, "maps.example", "", 4096};
  const Answer wait = get("far-v9c6fe4bf");
  ge::web::ListWait w;
  CHECK(wait.code == 202 && wait.max_age_s == 0 && ge::web::read_list_wait(wait.body, w));
  CHECK(w.bytes == 2048 && w.total == 4096 && w.source == "maps.example");
  CHECK(g.asked == std::vector<std::string>{":far-v9c6fe4bf"});
  write(f.viewer / "fetched" / "maps" / "far-v9c6fe4bf.bsp", bytes("far"));
  g.next = {MapWant::ready, 0, "", ""};
  const Answer in = get("far-v9c6fe4bf");
  CHECK(in.code == 200 && has(in.body, "maps/far-v9c6fe4bf.bsp"));
  g.next = {MapWant::failed, 0, "", "no source has it"};
  const Answer none = get("gone");
  CHECK(none.code == 404 && has(none.body, "no source has it"));
  // A visitor cannot make the hub ask for name after name.
  for (int i = 0; i < 60; i++) get("junk" + std::to_string(i));
  CHECK(g.asked.size() == kAsksEach);
  CHECK(has(get("junk99").body, "try later"));
  f.site.unix_s += kAsksEveryS;
  CHECK(has(get("junk99").body, "no source has it"));
}
