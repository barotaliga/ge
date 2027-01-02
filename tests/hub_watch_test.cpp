// engine/hub/watch.hpp: the Watch page (the viewer pointed at the TV node's WebSocket, the match's
// scoreboard, the other broadcasts, the reason when there is no picture), the Demo page (the
// viewer on the demo's file by hash, the packs beside it handed over), the viewer's files and
// packs served and refused, the TV node's record naming its web port, and a live server played in
// the page through a forwarder that takes pages (the Join page, Play here on its card).
//
// ge:summary Test: the hub's Watch, Demo and Play pages, the viewer's files, the TV node's web port
// ge:keywords test hub watch demo web-viewer viewer-files websocket tv web-port play map-content
// ge:keywords theatre fullscreen
// ge:skill net testing
#include "hub/watch.hpp"

#include <filesystem>
#include <fstream>
#include <string>

#include "check.hpp"
#include "hops/forward/forward.hpp"
#include "hub/archive.hpp"
#include "hub/content.hpp"
#include "replay/stream.hpp"
#include "temp_dir.hpp"
#include "tv/net_link.hpp"
#include "tv/websocket.hpp"
#include "vfs/pak.hpp"

using namespace ge::net;
using namespace ge::hub;
namespace gr = ge::replay;
namespace fs = std::filesystem;

namespace {

bool has(const std::string& s, const std::string& part) {
  return s.find(part) != std::string::npos;
}

HubSpec spec() {
  HubSpec s;
  s.game = "Test Game";
  s.id = "test_game";
  return s;
}

HubNode game_node(uint32_t at, const std::string& name, const Address& tv, uint32_t stream) {
  HubNode n;
  n.address = sim_address(at, 27500);
  n.listed = n.have = true;
  n.status.name = name;
  n.status.mode = "4on4";
  n.status.map = "tower";
  n.status.phase = StatusPhase::playing;
  n.status.max_players = 8;
  for (int i = 0; i < 4; i++) {
    StatusPlayer p;
    p.name = "p<" + std::to_string(i) + ">";
    n.status.players.push_back(p);
  }
  StatusStream st;
  st.node = tv;
  st.stream = stream;
  n.status.streams.push_back(st);
  return n;
}

Poller sample(bool web) {
  Poller p;
  HubNode tv;
  tv.address = ipv4(10, 0, 0, 5, 28000);
  tv.kind = NodeKind::tv;
  tv.listed = tv.have = true;
  tv.status.kind = NodeKind::tv;
  tv.status.keys = {{"viewers", "7"}, {"delay_s", "30"}};
  if (web) tv.status.keys.emplace_back("web", "28080");
  p.nodes.push_back(tv);
  p.nodes.push_back(game_node(1, "Final <A>", tv.address, 2));
  p.nodes.push_back(game_node(2, "Other Match", tv.address, 3));
  return p;
}

fs::path viewer_dir(bool with_viewer) {
  const fs::path d = fs::temp_directory_path() / "ge-hub-watch-viewer";
  ge::test::clear_dir(d);
  fs::create_directories(d);
  if (with_viewer) {
    std::ofstream(d / "test_game_viewer.js") << "// the loader\n";
    std::ofstream(d / "test_game_viewer.wasm", std::ios::binary) << std::string("\0asm", 4);
  }
  return d;
}

std::vector<uint8_t> demo_file() {
  gr::StreamHeader h;
  h.game = "test_game";
  h.meta = {{"map", "tower"}, {"mode", "duel"}, {"title", "Final"}, {"player", "ann\tred"}};
  h.tracks = {{1, gr::TrackKind::meta, gr::TrackCodec::stored, "meta"}};
  std::vector<uint8_t> out;
  gr::StreamWriter w;
  gr::stream_begin(w, h, out);
  const uint8_t c[] = {1};
  gr::stream_add(w, 1, 0, c);
  gr::stream_end_block(w, true);
  gr::stream_finish(w, {{"duration_ms", "2000"}});
  return out;
}

}  // namespace

TEST(the_watch_page_points_the_viewer_at_the_nodes_websocket) {
  const Poller p = sample(true);
  Site site;
  site.viewer_dir = viewer_dir(true).string();
  CHECK(viewer_built(site, spec()));
  Answer a;
  CHECK(watch_answer(p, spec(), "/watch/10.0.0.5:28000/2", 0, site, a));
  CHECK(a.code == 200 && a.type.find("text/html") == 0);
  CHECK(has(a.body, "<canvas id=\"view\""));
  // The hub's own address, whole in the page: wss:// on https.
  CHECK(has(a.body, "\"--tv=/live/10.0.0.5:28000\",\"--stream=2\""));
  CHECK(has(a.body, "location.protocol.replace(\"http\",\"ws\")") && !has(a.body, "ws://"));
  // The page fetches the wasm itself (the bar follows it, 4 bytes in all), then starts the script.
  CHECK(has(a.body, "fetch(script.replace(/js$/,\"wasm\"))") && has(a.body, "X-Ge-Size"));
  CHECK(!has(a.body, "?v="));  // the same page whichever viewer was built
  CHECK(has(a.body, "s.src=script") && has(a.body, "Module.wasmBinary"));
  // A browser without JSPI gets the copy built for it; a hub without that copy says so at once.
  CHECK(has(a.body, "old?\"/viewer/test_game_viewer_older.js\":\"/viewer/test_game_viewer.js\""));
  CHECK(has(a.body, "This browser is too old to draw the game"));
  std::ofstream(fs::path(site.viewer_dir) / "test_game_viewer_older.js") << "// its copy\n";
  Answer both;
  CHECK(watch_answer(p, spec(), "/watch/10.0.0.5:28000/2", 0, site, both));
  CHECK(has(both.body, "test_game_viewer_older.js") && !has(both.body, "This browser is too old"));
  CHECK(has(a.body, "<progress id=\"viewer-bar\""));
  CHECK(has(a.body, "Final &lt;A&gt;") && has(a.body, "p&lt;0&gt;"));  // the match's scoreboard
  CHECK(has(a.body, "/watch/10.0.0.5:28000/3\">Other Match"));         // also live
  CHECK(has(a.body, "class=\"btn opens watch\" href=\"test-game://tv/10.0.0.5:28000/2\" title="));
  CHECK(has(a.body, "7 watching · 30 s behind"));
  // The page is loaded once: its scores and its count of watchers follow a fresh copy of it.
  CHECK(has(a.body, "fetch(location.pathname,{cache:\"no-store\"})") &&
        has(a.body, "visibilitychange") && has(a.body, "setInterval(live,5000);})();</script>"));
  CHECK(has(a.body, "id=\"live-score\"") && has(a.body, "id=\"live-watching\"") &&
        has(a.body, "id=\"live-match\""));
  CHECK(has(a.body, "id=\"viewer-status\""));
  // The controls lie inside the picture's box and show with the game's play bar; only the link to
  // the installed game stands under it.
  const size_t box = a.body.find("id=\"viewer\""), tools = a.body.find("class=\"tools\"");
  const size_t act = a.body.find("<p class=\"act\">"), link = a.body.find("test-game://tv/");
  CHECK(box < tools && tools < a.body.find("id=\"fullscreen\"") &&
        a.body.find("id=\"fullscreen\"") < act && act < link && link < a.body.find("</section>"));
  CHECK(has(a.body, "addEventListener(\"playbar\""));
  // Theatre and Fullscreen: glyphs on the picture, the choice kept, the size the picture is to
  // be drawn at handed to the viewer.
  CHECK(
      has(a.body, "<button class=\"btn glyph\" type=\"button\" id=\"theatre\" title=\"Theatre\""));
  CHECK(has(a.body, "id=\"fullscreen\" title=\"Fullscreen\"") &&
        has(a.body, "requestFullscreen()"));
  CHECK(has(a.body, "localStorage.setItem(\"theatre\"") && has(a.body, "c.dataset.w="));
  // A viewer that stops says so on the page: its abort, an error, a promise nobody caught.
  CHECK(has(a.body, "Module.onAbort=stopped") && has(a.body, "unhandledrejection"));
  // No WebGPU off a secure page: the line says so and names the page to open, before any fetch.
  CHECK(has(a.body, "if(!window.isSecureContext||!navigator.gpu)"));
  CHECK(a.body.find("isSecureContext") < a.body.find("fetch(\"/viewer/"));
  CHECK(has(a.body, "a browser draws the game only on a secure page") &&
        has(a.body, "http://localhost"));
  CHECK(!has(a.body, "--pack="));  // no pack beside the viewer: none handed to it
  ge::test::clear_dir(site.viewer_dir);
}

TEST(a_node_with_a_playlist_is_a_channel_with_a_watch_page_of_its_own) {
  Poller p = sample(true);
  CHECK(channels_html(p).empty());  // a node broadcasting a server is no channel
  HubNode& tv = p.nodes[0];
  tv.status.name = "Friday <night>";
  tv.status.keys.emplace_back(std::string(kPlaylistKey), "12");
  const std::string list = channels_html(p);
  CHECK(has(list, "<h3>Channels</h3>") &&
        has(list, "/watch/10.0.0.5:28000/0\">Friday &lt;night&gt;"));
  CHECK(has(list, "12 recordings · 7 watching"));
  Site site;
  site.viewer_dir = viewer_dir(true).string();
  Answer a;
  CHECK(watch_answer(p, spec(), "/watch/10.0.0.5:28000/0", 0, site, a));
  CHECK(a.code == 200 && has(a.body, "<h2>Friday &lt;night&gt;</h2>"));
  CHECK(has(a.body, "\"--tv=/live/10.0.0.5:28000\",\"--stream=0\""));
  CHECK(has(a.body, "7 watching · 12 recordings") && !has(a.body, "s behind"));
  CHECK(has(a.body, "copy it to share that moment"));
  ge::test::clear_dir(site.viewer_dir);
}

TEST(the_watch_page_says_why_there_is_no_picture) {
  Site none;
  Answer a;
  CHECK(watch_answer(sample(true), spec(), "/watch/10.0.0.5:28000/2", 0, none, a));
  CHECK(a.code == 200 && !has(a.body, "<canvas") && !has(a.body, "Module="));
  CHECK(has(a.body, "does not serve the game's viewer"));
  Site site;
  site.viewer_dir = viewer_dir(true).string();
  CHECK(watch_answer(sample(false), spec(), "/watch/10.0.0.5:28000/2", 0, site, a));
  CHECK(!has(a.body, "<canvas") && has(a.body, "takes no viewers in a browser"));
  CHECK(watch_answer(sample(true), spec(), "/watch/10.0.0.9:28000/2", 0, site, a));
  CHECK(!has(a.body, "<canvas") && has(a.body, "has not heard from this broadcast"));
  CHECK(has(a.body, "http-equiv=\"refresh\""));  // and asks again until the node answers
  CHECK(watch_answer(sample(true), spec(), "/watch/nonsense", 0, site, a) && a.code == 404);
  CHECK(watch_answer(sample(true), spec(), "/watch/10.0.0.5:28000/x", 0, site, a) && a.code == 404);
  CHECK(!watch_answer(sample(true), spec(), "/demos", 0, site, a));
  ge::test::clear_dir(site.viewer_dir);
}

TEST(the_demo_page_plays_the_file_by_hash) {
  const fs::path dir = fs::temp_directory_path() / "ge-hub-watch-archive";
  ge::test::clear_dir(dir);
  Archive archive;
  std::string error;
  CHECK(archive_open(archive, dir.string(), error));
  DemoRow row;
  CHECK(archive_add(archive, demo_file(), 1, {}, error, &row) == AddResult::added);
  Site site;
  site.archive = &archive;
  site.viewer_dir = viewer_dir(true).string();
  Answer a;
  std::ofstream(fs::path(site.viewer_dir) / "pak1.pak") << "PACK";
  std::ofstream(fs::path(site.viewer_dir) / "pak0.pak") << "PACK";
  CHECK(watch_answer(Poller{}, spec(), "/demo/" + row.sha, 0, site, a) && a.code == 200);
  CHECK(has(a.body, "\"--demo=/" + archive_path(row.sha) +
                        "\",\"--pack=/viewer/pak0.pak\",\"--pack=/viewer/pak1.pak\""));
  CHECK(has(a.body, "test-game://demo/" + row.sha) && has(a.body, "class=\"btn save\""));
  CHECK(has(a.body, "Final") && has(a.body, "ann"));
  CHECK(!has(a.body, "/radar/"));  // no radar track, no Map link
  CHECK(watch_answer(Poller{}, spec(), "/demo/" + std::string(64, 'f'), 0, site, a));
  CHECK(a.code == 404 && has(a.body, "no demo with that hash"));
  ge::test::clear_dir(site.viewer_dir);
  ge::test::clear_dir(dir);
}

TEST(the_viewer_files_are_served_and_names_refused) {
  Site site;
  site.viewer_dir = viewer_dir(true).string();
  Answer a;
  CHECK(watch_answer(Poller{}, spec(), "/viewer/test_game_viewer.wasm", 0, site, a));
  CHECK(a.code == 200 && a.type == "application/wasm" && a.body.size() == 4 && a.encoding.empty());
  // The build's gzip copy goes to a reader that takes gzip, the file itself to one that does not.
  std::ofstream(fs::path(site.viewer_dir) / "test_game_viewer.wasm.gz") << "GZIPPED";
  site.gzip = true;
  CHECK(watch_answer(Poller{}, spec(), "/viewer/test_game_viewer.wasm", 0, site, a));
  CHECK(a.code == 200 && a.type == "application/wasm" && a.body == "GZIPPED" &&
        a.encoding == "gzip");
  CHECK(watch_answer(Poller{}, spec(), "/viewer/test_game_viewer.js", 0, site, a));
  CHECK(a.code == 200 && a.encoding.empty());  // no copy of this one: the file
  site.gzip = false;
  CHECK(watch_answer(Poller{}, spec(), "/viewer/test_game_viewer.js", 0, site, a));
  CHECK(a.code == 200 && a.type == "text/javascript" && !a.etag.empty());
  std::ofstream(fs::path(site.viewer_dir) / "pak0.pak") << "PACK";
  CHECK(watch_answer(Poller{}, spec(), "/viewer/pak0.pak", 0, site, a));
  CHECK(a.code == 200 && a.type == "application/octet-stream" && a.body == "PACK");
  for (const char* bad :
       {"/viewer/../secret.js", "/viewer/a/b.js", "/viewer/x.html", "/viewer/missing.js"}) {
    CHECK(watch_answer(Poller{}, spec(), bad, 0, site, a) && a.code == 404);
  }
  Site none;
  CHECK(watch_answer(Poller{}, spec(), "/viewer/test_game_viewer.js", 0, none, a));
  CHECK(a.code == 404 && has(a.body, "--viewer=<dir>"));
  ge::test::clear_dir(site.viewer_dir);
}

TEST(a_tv_nodes_record_names_its_web_port) {
  ge::tv::TvHost h;
  bool named = false;
  for (const auto& kv : ge::tv::tv_host_status(h).keys) named = named || kv.first == "web";
  CHECK(!named);  // no WebSocket listener: no port
  ge::tv::TvWeb web;
  std::string error;
  if (!ge::tv::tv_web_listen(web, loopback_v4(0), error)) {
    std::printf("SKIP: no loopback TCP here: %s\n", error.c_str());
    return;
  }
  h.web = &web;
  std::string port;
  for (const auto& [k, v] : ge::tv::tv_host_status(h).keys)
    if (k == "web") port = v;
  CHECK(port == std::to_string(web.listener.local.port) && port != "0");
  ge::tv::tv_web_close(web);
}

TEST(the_play_pages_list_the_maps_and_start_the_player_on_one) {
  const fs::path dir = fs::temp_directory_path() / "ge-hub-watch-play";
  ge::test::clear_dir(dir);
  Archive archive;
  std::string error;
  CHECK(archive_open(archive, (dir / "archive").string(), error));
  Site site;
  site.archive = &archive;
  site.viewer_dir = (dir / "viewer").string();
  fs::create_directories(site.viewer_dir);
  std::ofstream(fs::path(site.viewer_dir) / "test_game_play.js") << "// the player\n";
  std::vector<uint8_t> pak;
  const std::vector<uint8_t> map = {'B', 'S', 'P'}, pic = {1, 2, 3};
  CHECK(ge::vfs::write_pak(
      {{"maps/tower.bsp", map}, {"maps/Yard.bsp", map}, {"gfx/a.lmp", pic}, {"sound/b.wav", pic}},
      &pak, &error));
  std::ofstream(fs::path(site.viewer_dir) / "pak0.pak", std::ios::binary)
      .write(reinterpret_cast<const char*>(pak.data()), static_cast<std::streamsize>(pak.size()));
  HubSpec s = spec();
  Answer a;
  CHECK(!watch_answer(Poller{}, s, "/play", 0, site, a));  // a game that names no map's files
  s.map_files = [](std::string_view m, const ge::vfs::SearchPath&, std::vector<std::string>& names,
                   std::string&) {
    names = {"maps/" + std::string(m) + ".bsp", "gfx/"};
    return true;
  };
  CHECK(viewer_maps(site) == std::vector<std::string>({"tower", "yard"}));
  CHECK(watch_answer(Poller{}, s, "/play", 0, site, a) && a.code == 200);
  CHECK(has(a.body, "href=\"/play/tower\"") && has(a.body, "href=\"/play/yard\""));
  CHECK(has(a.body, ">Play</a>"));  // the nav's Play
  CHECK(watch_answer(Poller{}, s, "/play/tower", 0, site, a) && a.code == 200);
  ContentPack pack;
  CHECK_MSG(map_content(site, s, "tower", pack, error), error);
  CHECK(pack.files == 2 && pack.missing == 0);  // the map and the folder's one picture
  CHECK(has(a.body, "\"--play=tower\",\"--bots=3\",\"--pack=/" + content_path(pack.sha) + "\""));
  CHECK(has(a.body, "/viewer/test_game_play.js\"") && has(a.body, "/play/yard"));
  CHECK(watch_answer(Poller{}, s, "/play/nowhere", 0, site, a) && a.code == 404);
  CHECK(watch_answer(Poller{}, s, "/play/..%2fx", 0, site, a) && a.code == 404);
  CHECK(!map_content(site, s, "Tower", pack, error) && has(error, "not a map's name"));
  ge::test::clear_dir(dir);
}

TEST(a_server_is_played_in_the_page_through_a_forwarder_that_takes_pages) {
  Site site;
  site.viewer_dir = viewer_dir(false).string();
  std::ofstream(fs::path(site.viewer_dir) / "test_game_play.js") << "// the player\n";
  Poller p = sample(true);
  const Address server = p.nodes[1].address;
  Answer a;
  // No forwarder takes pages yet: the page says so, and no card offers Play here.
  CHECK(watch_answer(p, spec(), "/join/" + to_string(server), 0, site, a) && a.code == 200);
  CHECK(has(a.body, "No forwarder this hub knows") && !has(a.body, "--join="));
  CHECK(has(a.body, "test-game://join/" + to_string(server)));
  CHECK(!has(servers_page(p, spec(), "", 0), "Play here"));
  CHECK(poller_page_forward(p, server) == nullptr);
  CHECK(has(a.body, "setTimeout(ask,15000)") && !has(a.body, "Looking for a way"));

  // A hub just started looks first, and asks again soon: until its second list, then until the
  // forwarder on it has answered or given no answer, and never past two minutes.
  p.config.masters = {ipv4(10, 0, 0, 1, 27900)};
  const auto looks = [&](int64_t now_us) {
    CHECK(watch_answer(p, spec(), "/join/" + to_string(server), now_us, site, a) && a.code == 200);
    CHECK(has(a.body, "No forwarder this hub knows") != has(a.body, "Looking for a way into"));
    return has(a.body, "Looking for a way into") && has(a.body, "setTimeout(ask,3000)");
  };
  p.stats.lists = 1;
  CHECK(looks(0) && looks(kPollerLookUs - 1) && !looks(kPollerLookUs));
  p.stats.lists = 2;
  CHECK(!looks(0));
  p.nodes.push_back({});
  p.nodes.back().address = ipv4(10, 0, 0, 9, 30000);
  p.nodes.back().kind = NodeKind::forward;
  CHECK(looks(0));
  p.nodes.back().silent = true;
  CHECK(!looks(0));
  p.nodes.pop_back();

  HubNode fwd;
  fwd.address = ipv4(10, 0, 0, 9, 30000);
  fwd.kind = NodeKind::forward;
  fwd.listed = fwd.have = true;
  fwd.status.kind = NodeKind::forward;
  fwd.status.keys = {{"open", "0"},
                     {std::string(ge::forward::kReachKey), to_string(server)},
                     {std::string(ge::forward::kWebTransportKey), "4433"}};
  const std::string hash(64, 'a');
  ge::forward::status_put_cert(fwd.status.keys, hash);
  p.nodes.push_back(fwd);
  CHECK(poller_page_forward(p, server) != nullptr);
  CHECK(poller_page_forward(p, p.nodes[2].address) == nullptr);  // not in its reach
  CHECK(watch_answer(p, spec(), "/join/" + to_string(server), 0, site, a) && a.code == 200);
  CHECK(has(a.body, "\"--join=https://10.0.0.9:4433/play?to=" + to_string(server) +
                        "\",\"--cert=" + hash + "\""));
  CHECK(has(a.body, "/viewer/test_game_play.js\"") && has(a.body, "p&lt;0&gt;"));
  const std::string front = servers_page(p, spec(), "", 0);
  // It plays in the page, so it goes without the mark of the buttons that open the game.
  CHECK(has(front, "<a class=\"btn play\" href=\"/join/" + to_string(server) + "\">Play here"));
  // A hub without the page's player has nothing to play with: no card offers it.
  CHECK(!has(servers_page(p, spec(), "", 0, nullptr, false, "", false), "Play here"));
  CHECK(!has(front, "href=\"/join/" + to_string(p.nodes[2].address) + "\""));
  CHECK(watch_answer(p, spec(), "/join/10.0.0.9:30000", 0, site, a) && a.code == 404);
  CHECK(watch_answer(p, spec(), "/join/nowhere", 0, site, a) && a.code == 404);

  // A forward with the WebSocket face too: the page is handed both ways in, WebTransport first.
  p.nodes.back().status.keys.emplace_back(std::string(ge::forward::kWebSocketKey), "4434");
  CHECK(watch_answer(p, spec(), "/join/" + to_string(server), 0, site, a) && a.code == 200);
  CHECK(has(a.body, "\"--cert=" + hash +
                        "\",\"--join=/live/10.0.0.9:30000?to=" + to_string(server) + "\""));
  // One with only the WebSocket face still takes pages, with no certificate to hand.
  p.nodes.back().status.keys = {{std::string(ge::forward::kReachKey), to_string(server)},
                                {std::string(ge::forward::kWebSocketKey), "4434"}};
  CHECK(poller_page_forward(p, server) != nullptr);
  CHECK(watch_answer(p, spec(), "/join/" + to_string(server), 0, site, a) && a.code == 200);
  CHECK(has(a.body, "\"--join=/live/10.0.0.9:30000?to=" + to_string(server) + "\"") &&
        !has(a.body, "--join=https") && !has(a.body, "--cert="));
  ge::test::clear_dir(site.viewer_dir);
}
