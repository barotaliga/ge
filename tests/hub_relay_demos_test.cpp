// engine/hub/relay_demos.hpp: the relays' recordings. The words (host:port and `browsed`), a list
// read (CRLF, a hash before the name, paths, hidden names and other endings dropped, a ".gz" kept),
// the rows sorted newest first by the game's time then the list's place, relays learnt from browsed
// servers only, the Demos page's section and its search, `/relay-demo` (404 for a name not listed,
// a fetch to a closed port failing with Try again, asked again after 10 s started again), a list
// and a recording fetched from a loopback relay into the archive tagged `relay`; and the Demos
// page's Watch first when the hub serves a viewer.
//
// ge:summary Test: the relays' recordings listed, searched, fetched, and the Demos page's buttons
// ge:keywords test hub relay-demos demo_filenames list fetch relay-demo demos-page watch-first
// ge:skill net testing
#include "hub/relay_demos.hpp"

#include <algorithm>
#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <string>
#include <thread>
#include <vector>

#include "check.hpp"
#include "hub/pages.hpp"
#include "hub/spec.hpp"
#include "net/tcp_socket.hpp"
#include "replay/stream.hpp"
#include "temp_dir.hpp"

using namespace ge::hub;
namespace gn = ge::net;
namespace gr = ge::replay;
namespace fs = std::filesystem;

namespace {

constexpr int64_t kS = 1'000'000;

bool has(const std::string& s, const std::string& part) {
  return s.find(part) != std::string::npos;
}

// A replay file naming `map`: what the game's pack makes of a recording.
std::vector<uint8_t> replay_of(const std::string& map) {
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

// The game: names `<time>_<mode>_<map>_<a>-<b>.mvd` read, a recording's text taken as its map.
HubSpec spec() {
  HubSpec s;
  s.game = "Test Game";
  s.id = "test_game";
  s.modes = {{"duel", 2}, {"4on4", 3}};
  s.demo_endings = {".mvd"};
  s.demo_pack = [](std::string_view, std::span<const uint8_t> rec, std::vector<uint8_t>& out,
                   std::string& error) {
    if (rec.empty()) {
      error = "an empty recording";
      return false;
    }
    out = replay_of(std::string(rec.begin(), rec.end()));
    return true;
  };
  s.relay_demo = [](std::string_view name, RelayDemoRow& row) {
    std::vector<std::string> parts;
    std::string cur;
    for (const char c : name.substr(0, name.find('.'))) {
      if (c == '_') {
        parts.push_back(cur);
        cur.clear();
      } else {
        cur += c;
      }
    }
    parts.push_back(cur);
    if (parts.size() != 4) return false;
    row.time_s = std::atoll(parts[0].c_str());
    row.mode = parts[1];
    row.map = parts[2];
    const size_t dash = parts[3].find('-');
    row.sides = {parts[3].substr(0, dash), parts[3].substr(dash + 1)};
    return true;
  };
  return s;
}

RelayDemos with_list(const std::string& body) {
  RelayDemosConfig c;
  std::string error;
  CHECK(relay_demo_words("relay.test:28000", c, error));
  RelayDemos r;
  relay_demos_init(r, c, {".mvd"}, 0);
  relay_demos_take(r, 0, body, spec());
  return r;
}

const std::string kList =
    "100_duel_dm2_alice-bob.mvd\r\n"
    "ab12cd 300_4on4_dm3_red-blue.mvd\r\n"
    "notes.txt\n"
    "../escape.mvd\n"
    "sub/deep.mvd\n"
    ".hidden.mvd\n"
    "plainname.MVD.gz\n"
    "200_duel_e1m2_carol-dave.mvd\n";

// A relay on loopback: each request answered from `paths` by its path (404 otherwise), then closed.
struct Relay {
  gn::TcpListener listener;
  std::vector<std::pair<std::string, std::string>> paths;
  std::vector<gn::TcpStream> streams;
  std::vector<std::string> requests;
};

void serve(Relay& s) {
  for (gn::TcpStream in; gn::tcp_accept(s.listener, in); in = {}) {
    s.streams.push_back(in);
    s.requests.emplace_back();
  }
  for (size_t i = 0; i < s.streams.size(); ++i) {
    gn::TcpStream& t = s.streams[i];
    if (t.handle == -1) continue;
    gn::tcp_pump(t);
    std::vector<uint8_t> got;
    gn::tcp_take_bytes(t, got);
    s.requests[i].append(got.begin(), got.end());
    if (s.requests[i].find("\r\n\r\n") == std::string::npos) continue;
    const std::string& q = s.requests[i];
    const std::string path = q.substr(4, q.find(' ', 4) - 4);
    std::string reply = "HTTP/1.1 404 Not Found\r\nContent-Length: 0\r\n\r\n";
    for (const auto& [p, body] : s.paths)
      if (p == path)
        reply =
            "HTTP/1.1 200 OK\r\nContent-Length: " + std::to_string(body.size()) + "\r\n\r\n" + body;
    gn::tcp_send_bytes(t, reinterpret_cast<const uint8_t*>(reply.data()), reply.size());
    for (int k = 0; k < 100000 && !t.out.empty(); ++k) gn::tcp_pump(t);
    gn::tcp_close(t);
  }
}

}  // namespace

TEST(words_are_relays_and_browsed) {
  RelayDemosConfig c;
  std::string error;
  CHECK(relay_demo_words("a.example.org:28000, browsed  10.0.0.2:27500,a.example.org:28000", c,
                         error));
  CHECK(c.browsed);
  CHECK(c.relays.size() == 2);
  CHECK(!relay_demo_words("noport", c, error));
  CHECK(has(error, "'noport'"));
  CHECK(!relay_demo_words("host:0", c, error));
  CHECK(!relay_demo_words("host:70000", c, error));
}

TEST(a_list_keeps_plain_names_of_the_games_endings) {
  const std::vector<std::string> names = relay_demo_list(kList, {".mvd"}, 200);
  CHECK(names.size() == 4);
  CHECK(names[0] == "100_duel_dm2_alice-bob.mvd");
  CHECK(names[1] == "300_4on4_dm3_red-blue.mvd");  // the hash before it dropped
  CHECK(names[2] == "plainname.MVD.gz");           // any case, a .gz after the ending
  CHECK(names[3] == "200_duel_e1m2_carol-dave.mvd");
  CHECK(relay_demo_list(kList, {".mvd"}, 2).size() == 2);
  CHECK(!relay_demo_name_ok(std::string(201, 'a') + ".mvd", {".mvd"}));
  CHECK(!relay_demo_name_ok("a\x01.mvd", {".mvd"}));
  CHECK(!relay_demo_name_ok("a\\b.mvd", {".mvd"}));
  CHECK(!relay_demo_name_ok(".mvd", {".mvd"}));
}

TEST(rows_sort_newest_first_by_the_games_time_then_place) {
  const RelayDemos r = with_list(kList);
  CHECK(r.rows.size() == 4);
  CHECK(r.rows[0].time_s == 300 && r.rows[0].mode == "4on4" && r.rows[0].map == "dm3");
  CHECK(r.rows[1].time_s == 200);
  CHECK(r.rows[2].time_s == 100 && r.rows[2].sides.size() == 2 && r.rows[2].sides[1] == "bob");
  CHECK(r.rows[3].name == "plainname.MVD.gz" && r.rows[3].time_s == 0 && r.rows[3].map.empty());
  CHECK(r.rows[3].place == 2);
  CHECK(r.rows[0].relay == "relay.test:28000");
}

TEST(relays_learnt_from_browsed_servers_only) {
  RelayDemosConfig c;
  std::string error;
  CHECK(relay_demo_words("browsed", c, error));
  RelayDemos r;
  relay_demos_init(r, c, {".mvd"}, 0);
  CHECK(r.on && r.relays.empty());
  Poller p;
  HubNode browsed, own;
  browsed.browsed = true;
  gn::ServerRelay relay;
  CHECK(gn::parse_address("10.0.0.5:28000", relay.at));
  browsed.relays = {relay};
  CHECK(gn::parse_address("10.0.0.6:28000", relay.at));
  own.relays = {relay};
  p.nodes = {browsed, own};
  relay_demos_learn(r, p);
  relay_demos_learn(r, p);  // once
  CHECK(r.relays.size() == 1);
  CHECK(r.relays[0].at == "10.0.0.5:28000" && r.relays[0].browsed);
  // Without the word, no relay is learnt.
  RelayDemos named;
  CHECK(relay_demo_words("relay.test:28000", c, error));
  relay_demos_init(named, c, {".mvd"}, 0);
  relay_demos_learn(named, p);
  CHECK(named.relays.size() == 1);
}

TEST(the_demos_section_and_its_search) {
  const fs::path dir = fs::temp_directory_path() / "ge-hub-relay-demos-test";
  ge::test::clear_dir(dir);
  Archive a;
  std::string error;
  CHECK(archive_open(a, (dir / "archive").string(), error));
  const HubSpec s = spec();
  RelayDemos r;
  RelayDemosConfig c;
  CHECK(relay_demo_words("relay.test:28000 down.test:28000", c, error));
  relay_demos_init(r, c, {".mvd"}, 0);
  Site site{&a, 0, "", "", false};
  site.relay_demos = &r;
  std::string page = demos_page(site, s, "/demos");
  CHECK(has(page, "From the community's relays"));
  CHECK(has(page, "asked for when the hub starts"));
  relay_demos_take(r, 0, kList, s);
  r.relays[1].error = "demo_filenames: Couldn't connect to server";
  page = demos_page(site, s, "/demos");
  CHECK(has(page, "4 recordings on 1 of 2 relays"));
  CHECK(has(page, "/relay-demo?at=relay.test%3A28000&amp;name=300_4on4_dm3_red-blue.mvd"));
  CHECK(has(page, "http://relay.test:28000/demos/300_4on4_dm3_red-blue.mvd"));
  CHECK(has(page, "red vs blue"));
  // A phone hides the archive table's third and fifth columns; here those are the map and Watch.
  CHECK(has(page, "class=\"demos relayed\"") && has(page, "own local time"));
  CHECK(has(hub_stylesheet(),
            "table.demos:not(.relayed) :is(th,td):is(:nth-child(3),:nth-child(5))"));
  CHECK(has(page, "Relays whose list did not come") && has(page, "down.test:28000</code>"));
  page = demos_page(site, s, "/demos?mode=duel&map=E1");
  CHECK(has(page, "carol vs dave") && !has(page, "alice vs bob") && !has(page, "red vs blue"));
  page = demos_page(site, s, "/demos?player=ALI");
  CHECK(has(page, "alice vs bob") && !has(page, "carol"));
  page = demos_page(site, s, "/demos?map=plainname");  // part of the name
  CHECK(has(page, "plainname.MVD.gz"));
  page = demos_page(site, s, "/demos?player=nobody");
  CHECK(has(page, "No recording matches"));
  ge::test::clear_dir(dir);
}

TEST(relay_demo_page_refuses_unknown_and_retries_a_failed_fetch_after_10s) {
  gn::TcpListener l;
  std::string error;
  if (!gn::tcp_listen(l, gn::loopback_v4(0), &error)) {
    ge::test::skip("no loopback TCP socket here: " + error);
    return;
  }
  const std::string at = "127.0.0.1:" + std::to_string(l.local.port);
  gn::tcp_close_listener(l);  // closed: a fetch there fails at once
  RelayDemosConfig c;
  CHECK(relay_demo_words(at, c, error));
  RelayDemos r;
  relay_demos_init(r, c, {".mvd"}, 0);
  const HubSpec s = spec();
  relay_demos_take(r, 0, kList, s);
  r.relays[0].next_us = 1000 * kS;  // no list read in this test
  Answer out;
  CHECK(!relay_demo_answer(r, s, "/demos", 0, out));
  CHECK(relay_demo_answer(r, s, "/relay-demo?at=" + at + "&name=other.mvd", 0, out));
  CHECK(out.code == 404 && has(out.body, "the Demos page"));
  const std::string ask = "/relay-demo?at=" + at + "&name=100_duel_dm2_alice-bob.mvd";
  CHECK(relay_demo_answer(r, s, ask, 0, out));
  CHECK(out.code == 200 && has(out.body, "Fetching it from the relay at"));
  CHECK(has(out.body, "http-equiv=\"refresh\" content=\"1\""));
  // A connect to a closed port fails at once on Linux and macOS, but Windows retries it for about
  // two seconds of real time before it is refused: wait up to five.
  int64_t now = 0;
  for (int i = 0; i < 5000 && r.fetches[0].state == RelayFetchState::going; i++) {
    now += 1000;
    relay_demos_update(r, s, nullptr, now, 0);
    if (r.fetches[0].state == RelayFetchState::going)
      std::this_thread::sleep_for(std::chrono::milliseconds(1));
  }
  CHECK(r.fetches[0].state == RelayFetchState::failed);
  CHECK(relay_demo_answer(r, s, ask, now + kS, out));
  CHECK(out.code == 502 && has(out.body, "Try again"));
  CHECK(r.fetches.size() == 1);
  CHECK(relay_demo_answer(r, s, ask, now + 11 * kS, out));  // asked again later: started again
  CHECK(out.code == 200 && has(out.body, "Fetching"));
  CHECK(r.fetches.size() == 1 && r.fetches[0].state == RelayFetchState::going);
}

TEST(a_list_and_a_recording_fetched_from_a_relay_into_the_archive) {
  Relay relay;
  std::string error;
  if (!gn::tcp_listen(relay.listener, gn::loopback_v4(0), &error)) {
    ge::test::skip("no loopback TCP socket here: " + error);
    return;
  }
  // The first name of the list gone: its `.txt` is read at once.
  relay.paths = {{"/demo_filenames.txt", "100_duel_dm2_alice-bob.mvd\n"},
                 {"/demos/100_duel_dm2_alice-bob.mvd", "dm2"}};
  const fs::path dir = fs::temp_directory_path() / "ge-hub-relay-demos-fetch-test";
  ge::test::clear_dir(dir);
  Archive a;
  CHECK(archive_open(a, (dir / "archive").string(), error));
  const std::string at = "127.0.0.1:" + std::to_string(relay.listener.local.port);
  RelayDemosConfig c;
  CHECK(relay_demo_words(at, c, error));
  RelayDemos r;
  relay_demos_init(r, c, {".mvd"}, 0);
  const HubSpec s = spec();
  int64_t now = 0;
  for (int i = 0; i < 20000 && !r.relays[0].read; i++) {
    serve(relay);
    now += 1000;
    relay_demos_update(r, s, &a, now, 1000);
  }
  CHECK(r.relays[0].read && r.rows.size() == 1);
  CHECK(r.relays[0].next_us > now);  // the next read a period away
  Answer out;
  const std::string ask = "/relay-demo?at=" + at + "&name=100_duel_dm2_alice-bob.mvd";
  CHECK(relay_demo_answer(r, s, ask, now, out));
  CHECK(relay_demo_answer(r, s, ask, now, out));  // a second ask joins the first
  CHECK(r.fetches.size() == 1);
  for (int i = 0; i < 20000 && r.fetches[0].state == RelayFetchState::going; i++) {
    serve(relay);
    now += 1000;
    relay_demos_update(r, s, &a, now, 1000);
  }
  CHECK(r.fetches[0].state == RelayFetchState::done);
  CHECK(a.rows.size() == 1 && a.rows[0].map == "dm2");
  CHECK(std::find(a.rows[0].tags.begin(), a.rows[0].tags.end(), "relay") != a.rows[0].tags.end());
  CHECK(relay_demo_answer(r, s, ask, now, out));
  CHECK(has(out.body, "url=/demo/" + a.rows[0].sha));
  for (gn::TcpStream& t : relay.streams) gn::tcp_close(t);
  gn::tcp_close_listener(relay.listener);
  ge::test::clear_dir(dir);
}

TEST(demos_page_puts_watch_first_when_the_hub_serves_a_viewer) {
  const fs::path dir = fs::temp_directory_path() / "ge-hub-relay-demos-watch-test";
  ge::test::clear_dir(dir);
  Archive a;
  std::string error;
  CHECK(archive_open(a, (dir / "archive").string(), error));
  DemoRow row;
  CHECK(archive_add(a, replay_of("dm2"), 1, {}, error, &row) == AddResult::added);
  const HubSpec s = spec();
  Site site{&a, 0, "", "", false};
  std::string page = demos_page(site, s, "/demos");
  CHECK(
      has(page, "<a class=\"btn opens\" href=\"test-game://demo/" + row.sha +
                    "\" title=\"Watch in Test Game\" aria-label=\"Watch in Test Game\">Watch</a>"));
  CHECK(!has(page, "class=\"btn watch"));  // no viewer: nothing says it plays in the page
  CHECK(has(page, ">Details</a>"));
  const fs::path viewer = dir / "viewer";
  fs::create_directories(viewer);
  std::ofstream(viewer / "test_game_viewer.js") << "// the loader\n";
  std::ofstream(viewer / "test_game_viewer.wasm", std::ios::binary) << std::string("\0asm", 4);
  site.viewer_dir = viewer.string();
  page = demos_page(site, s, "/demos");
  CHECK(has(page, "<a class=\"btn watch inpage\" href=\"/demo/" + row.sha +
                      "\" title=\"In this browser\">Watch</a>"));
  CHECK(
      has(page, "<a class=\"btn opens\" href=\"test-game://demo/" + row.sha +
                    "\" title=\"Watch in Test Game\" aria-label=\"Watch in Test Game\">Watch</a>"));
  ge::test::clear_dir(dir);
}

// /v1/demos lists the relays' recordings beside the archive's, searched the same way.
TEST(v1_demos_lists_the_relays_recordings) {
  const fs::path dir = fs::temp_directory_path() / "ge-hub-relay-demos-api-test";
  ge::test::clear_dir(dir);
  Archive a;
  std::string error;
  CHECK(archive_open(a, (dir / "archive").string(), error));
  const HubSpec s = spec();
  RelayDemos r = with_list(kList);
  Site site{&a, 0, "", "", false};
  Poller p;
  std::string body = hub_answer(p, s, "/v1/demos", 0, site).body;
  CHECK(!has(body, "relay_demos"));  // no relays: the archive's answer as it was
  site.relay_demos = &r;
  body = hub_answer(p, s, "/v1/demos", 0, site).body;
  CHECK(has(body, "\"total\":0"));
  CHECK(has(body, "\"relay_total\":4") && has(body, "\"relays_read\":1"));
  CHECK(
      has(body, "\"watch\":\"/relay-demo?at=relay.test%3A28000&name=300_4on4_dm3_red-blue.mvd\""));
  CHECK(has(body, "\"file\":\"http://relay.test:28000/demos/300_4on4_dm3_red-blue.mvd\""));
  CHECK(has(body, "\"sides\":[\"red\",\"blue\"]") && has(body, "\"map\":\"dm3\""));
  body = hub_answer(p, s, "/v1/demos/?player=ali", 0, site).body;
  CHECK(has(body, "alice") && !has(body, "carol"));
  body = hub_answer(p, s, "/v1/demos?page=2", 0, site).body;
  CHECK(has(body, "\"relay_demos\":[]") && has(body, "\"relay_total\":4"));
  ge::test::clear_dir(dir);
}
