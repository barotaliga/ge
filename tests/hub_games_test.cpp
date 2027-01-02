// engine/hub/games.hpp: a hub of several games. Each game's own files are opened once, off the
// pages' thread; two games with a map of one name get a pack each, out of their own files; a map
// fetched later is found; a game with no files says why on its Watch and Demo pages; the switch
// stands on every page, with no server on too, its links keep the game, and a cookie does. A hub
// of one game's pages are as they were.
//
// ge:summary Test: a hub of several games: files a game, the switch on every page, its cookie
// ge:keywords test hub games several-games switch tabs cookie map-pack same-name opening
// ge:skill net testing
#include "hub/games.hpp"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <string>
#include <thread>
#include <vector>

#include "check.hpp"
#include "hub/archive.hpp"
#include "hub/config.hpp"
#include "hub/content.hpp"
#include "hub/http.hpp"
#include "hub/pages.hpp"
#include "hub/relay_demos.hpp"
#include "hub/results.hpp"
#include "hub/watch.hpp"
#include "replay/stream.hpp"
#include "temp_dir.hpp"
#include "vfs/pak.hpp"

using namespace ge::hub;
namespace fs = std::filesystem;
namespace gn = ge::net;
namespace gr = ge::replay;

namespace {

bool has(const std::string& s, const std::string& part) { return s.find(part) != s.npos; }

std::vector<uint8_t> pak_of(const std::vector<std::string>& maps, const std::string& of) {
  std::vector<std::pair<std::string, std::vector<uint8_t>>> files;
  for (const std::string& m : maps) {
    const std::string text = std::string(of).append("'s ").append(m);
    files.push_back({"maps/" + m + ".bsp", {text.begin(), text.end()}});
  }
  std::vector<uint8_t> out;
  std::string error;
  CHECK(ge::vfs::write_pak(files, &out, &error));
  return out;
}

HubGame game(const std::string& id, const std::string& name, const std::vector<std::string>& maps) {
  HubGame g;
  g.id = id;
  g.name = name;
  g.open = [=](std::string_view content, ge::vfs::SearchPath& out, std::string& error) {
    if (content != "local" || maps.empty()) {
      error = "This computer has no " + name + ". Put its packs in <games>/" + id + ".";
      return false;
    }
    return ge::vfs::add_archive(&out, id + ".pak", pak_of(maps, name), id, &error);
  };
  g.map_files = [](std::string_view map, const ge::vfs::SearchPath&,
                   std::vector<std::string>& names, std::string& error) {
    names = {"maps/" + std::string(map) + ".bsp"};
    error = "the map does not read";
    if (map == "box") return false;
    return true;
  };
  g.map_shown = [](std::string_view map) { return map != "box"; };
  return g;
}

HubSpec spec() {
  HubSpec s;
  s.game = "The Arcade";
  s.id = "arcade";
  s.games = {"alpha", "beta", "gamma"};
  s.modes = {{"duel", 1}};
  s.results = true;
  s.plays = {game("alpha", "Alpha One", {"yard", "tower", "box"}),
             game("beta", "Beta Two", {"yard"}), game("gamma", "Gamma <3>", {})};
  s.game_of = [](const gn::Status& st) { return st.name.substr(0, st.name.find(' ')); };
  s.demo_game = [](const DemoRow& r) { return r.server; };
  s.demo_files = [](std::span<const uint8_t>, std::vector<std::string>& names, std::string&) {
    names = {"maps/yard.bsp"};
    return true;
  };
  return s;
}

std::vector<uint8_t> demo_of(const std::string& game) {
  gr::StreamHeader h;
  h.game = "arcade";
  h.meta = {{"map", "yard"}, {"mode", "duel"}, {"server", game}};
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

struct Fixture {
  fs::path dir = fs::temp_directory_path() / "ge-hub-games-test";
  HubSpec s = spec();
  Archive archive;
  Games games;
  Site site;
  Poller p;

  // `watched`: a game that is only watched here, not played in a page.
  explicit Fixture(std::string_view watched = {}) {
    for (HubGame& g : s.plays) g.played_in_page = g.id != watched;
    ge::test::clear_dir(dir);
    fs::create_directories(dir / "viewer");
    for (const char* one : {"arcade_viewer", "arcade_play"}) {
      std::ofstream(dir / "viewer" / (std::string(one) + ".js")) << "// the loader\n";
      std::ofstream(dir / "viewer" / (std::string(one) + ".wasm")) << "wasm";
    }
    // A pack beside the viewer belongs to no game: it is never handed on.
    std::ofstream(dir / "viewer" / "pak0.pak") << "PACK";
    std::string error;
    CHECK(archive_open(archive, (dir / "archive").string(), error));
    archive.plays = s.demo_game;
    games.start(s, {}, "local", (dir / "viewer").string(), false);
    site.archive = &archive;
    site.viewer_dir = (dir / "viewer").string();
    site.games = &games;
  }
  ~Fixture() { fs::remove_all(dir); }

  std::string page(const std::string& target) { return hub_answer(p, s, target, 0, site).body; }
  // A server of `game` on `map`, its match on a broadcast.
  std::string live(const std::string& game, const std::string& map) {
    const uint32_t at = 10 + static_cast<uint32_t>(p.nodes.size());
    HubNode n, tv;
    n.address = gn::sim_address(at, 27500);
    n.kind = gn::NodeKind::game;
    n.have = tv.have = true;
    n.status.name = game + " server";
    n.status.map = map;
    n.status.mode = "duel";
    n.status.players.resize(2);
    n.status.players[0].name = game + "-ann";
    n.status.players[1].name = game + "-bo";
    tv.address = gn::sim_address(at + 100, 28000);
    tv.kind = gn::NodeKind::tv;
    tv.status.keys = {{"web", "28080"}, {"viewers", "0"}};
    n.status.streams.push_back({});
    n.status.streams.back().node = tv.address;
    n.status.streams.back().stream = 1;
    p.nodes.push_back(n);
    p.nodes.push_back(tv);
    return watch_path(tv.address, 1);
  }
};

// The packs handed to the viewer on a page.
size_t packs(const std::string& page) {
  size_t n = 0;
  for (size_t at = page.find("--pack="); at != page.npos; at = page.find("--pack=", at + 1)) n++;
  return n;
}

}  // namespace

TEST(two_games_with_a_map_of_one_name_get_a_pack_each) {
  Fixture f;
  ContentPack a, b;
  std::string error;
  CHECK_MSG(map_content(f.site, f.s, "yard", a, error, "alpha"), error);
  CHECK_MSG(map_content(f.site, f.s, "yard", b, error, "beta"), error);
  CHECK(a.files == 1 && b.files == 1 && a.sha != b.sha);
  CHECK(fs::exists(f.dir / "archive/content/map-alpha-yard.txt"));
  CHECK(fs::exists(f.dir / "archive/content/map-beta-yard.txt"));
  // The list by the map's name says whose map it is.
  Answer out;
  CHECK(content_answer("/content/map/beta/yard.files", f.site, out, &f.s) && out.code == 200);
  CHECK(has(out.body, b.sha) && !has(out.body, a.sha));
  CHECK(content_answer("/content/map/beta/tower.files", f.site, out, &f.s) && out.code == 404);
  // A channel's page names no game: two games' map is refused, one game's is its.
  CHECK(content_answer("/content/map/yard.files", f.site, out, &f.s) && out.code == 404);
  CHECK(content_answer("/content/map/tower.files", f.site, out, &f.s) && out.code == 200);
  CHECK(!map_content(f.site, f.s, "tower", b, error, "beta") && b.missing_maps.size() == 1);
  CHECK(!map_content(f.site, f.s, "yard", b, error, "gamma") && has(error, "no Gamma"));
}

TEST(a_hub_of_one_game_shows_its_records_and_a_tv_node_that_names_none) {
  const HubSpec s = spec();
  gn::Status server, tv;
  server.name = "beta server";
  tv.name = "far away";
  tv.kind = gn::NodeKind::tv;
  CHECK(hub_shows(s, {}, server) && hub_shows(s, {"beta"}, server));
  CHECK(!hub_shows(s, {"alpha"}, server));
  CHECK(hub_shows(s, {"alpha"}, tv));  // it does not say its game
  tv.keys = {{std::string(gn::kVariantKey), "beta"}};
  CHECK(!hub_shows(s, {"alpha"}, tv) && hub_shows(s, {"beta"}, tv));
}

TEST(a_watch_page_hands_on_its_matchs_map_alone) {
  Fixture f;
  const std::string a = f.live("alpha", "yard"), b = f.live("beta", "yard"),
                    lacking = f.live("beta", "tower"), none = f.live("gamma", "yard");
  const std::string pa = f.page(a), pb = f.page(b);
  ContentPack ca, cb;
  std::string error;
  CHECK(map_content(f.site, f.s, "yard", ca, error, "alpha"));
  CHECK(map_content(f.site, f.s, "yard", cb, error, "beta"));
  CHECK(has(pa, "--game=alpha") && has(pa, ca.sha) && packs(pa) == 1);
  CHECK(has(pb, "--game=beta") && has(pb, cb.sha) && packs(pb) == 1);
  CHECK(!has(pa, "pak0.pak"));
  // A map the game's files lack, and a game with no files: the words in the picture's place.
  const std::string pl = f.page(lacking), pn = f.page(none);
  CHECK(has(pl, "The picture needs the map tower") && packs(pl) == 0);
  CHECK(has(pn, "This computer has no Gamma &lt;3&gt;. Put its packs in &lt;games&gt;/gamma."));
  CHECK(packs(pn) == 0 && !has(pn, "<canvas"));
}

TEST(a_channels_viewer_asks_for_each_map_by_its_name) {
  Fixture f;
  HubNode tv;
  tv.address = gn::sim_address(90, 28000);
  tv.kind = gn::NodeKind::tv;
  tv.have = true;
  tv.status.name = "the channel";
  tv.status.keys = {{"web", "28080"}, {"viewers", "0"}, {"playlist", "12"}};
  f.p.nodes.push_back(tv);
  const std::string h = f.page(watch_path(tv.address, 0));
  CHECK(has(h, "--tv=/live/") && packs(h) == 0 && !has(h, "--game="));
}

TEST(a_demos_pack_is_made_from_its_own_game) {
  Fixture f;
  DemoRow a, b, c;
  std::string error;
  CHECK(archive_add(f.archive, demo_of("alpha"), 1, {}, error, &a) == AddResult::added);
  CHECK(archive_add(f.archive, demo_of("beta"), 2, {}, error, &b) == AddResult::added);
  CHECK(archive_add(f.archive, demo_of("gamma"), 3, {}, error, &c) == AddResult::added);
  ContentPack pa, pb;
  CHECK_MSG(demo_content(f.site, f.s, a.sha, pa, error), error);
  CHECK_MSG(demo_content(f.site, f.s, b.sha, pb, error), error);
  CHECK(pa.sha != pb.sha && pa.missing == 0 && pb.missing == 0);
  const std::string h = f.page("/demo/" + b.sha);
  CHECK(has(h, "--game=beta") && has(h, pb.sha) && packs(h) == 1);
  CHECK(has(f.page("/demo/" + c.sha), "This computer has no Gamma"));
  content_forget_demo(f.site, a.sha);
  CHECK(!fs::exists(f.dir / "archive/content" / (a.sha + "-alpha.txt")));
  // The Demos page lists the game's own, and its search keeps the game.
  const std::string list = f.page("/demos?game=beta");
  CHECK(has(list, b.sha) && !has(list, a.sha));
  CHECK(has(list, "<input type=\"hidden\" name=\"game\" value=\"beta\">"));
  CHECK(has(f.page("/demos"), a.sha));
}

TEST(play_lists_each_games_maps) {
  Fixture f;
  const std::string all = f.page("/play");
  CHECK(has(all, "<h3>Alpha One</h3>") && has(all, "<h3>Beta Two</h3>") && !has(all, "<h3>Gamma"));
  CHECK(has(all, "/play/alpha/yard") && has(all, "/play/beta/yard") && !has(all, "/box"));
  const std::string beta = f.page("/play?game=beta");
  CHECK(has(beta, "/play/beta/yard") && !has(beta, "/play/alpha/") && !has(beta, "<h3>"));
  CHECK(has(f.page("/play?game=gamma"), "This computer has no Gamma"));
  const std::string h = f.page("/play/beta/yard");
  CHECK(has(h, "<nav class=\"games\"") && has(h, "href=\"/play?game=alpha\">"));
  CHECK(has(h, "href=\"/play?game=beta\" class=\"on\""));  // its own game marked
  CHECK(has(h, "--play=yard") && has(h, "--game=beta") && packs(h) == 1);
  CHECK(has(f.page("/play/alpha/yard"), "href=\"/play/alpha/tower\""));
  CHECK(has(f.page("/play/yard"), "--game=alpha"));  // an old address: the first that holds it
  CHECK(hub_answer(f.p, f.s, "/play/beta/tower", 0, f.site).code == 404);
}

TEST(play_puts_a_games_maps_in_its_order) {
  Fixture f;
  f.s.plays[0].popular_maps = {"yard"};  // "tower" comes before it by name
  Games again;
  again.start(f.s, {}, "local", "", false);
  f.site.games = &again;
  const std::string h = f.page("/play");
  CHECK(h.find("<h4>Popular</h4>") < h.find("/play/alpha/yard"));
  CHECK(h.find("/play/alpha/yard") < h.find("<h4>More maps</h4>"));
  CHECK(h.find("<h4>More maps</h4>") < h.find("/play/alpha/tower"));
  CHECK(has(h, "id=\"mapfind\"") && !has(h, "http-equiv"));
}

TEST(play_leaves_out_a_game_not_played_in_a_page) {
  Fixture f("beta");
  f.site.free_dir = (f.dir / "viewer").string();  // the form for a visitor's own map too
  const std::string h = f.page("/play");
  CHECK(has(h, "A map of your own") && has(h, "<option value=\"alpha\""));
  CHECK(!has(h, "<option value=\"beta\"") && !has(h, "/play/beta/"));
  const Answer a = hub_answer(f.p, f.s, "/play/beta/yard", 0, f.site);
  CHECK(a.code == 404 && has(a.body, "Beta Two is only watched here."));
  CHECK(has(f.page("/play/alpha/yard"), "--play=yard"));
}

TEST(a_fetched_map_is_found_when_it_has_come) {
  Fixture f;
  ContentPack c;
  std::string error;
  CHECK(!map_content(f.site, f.s, "tower", c, error, "beta"));
  const fs::path maps = f.dir / "viewer/fetched-beta/maps";
  fs::create_directories(maps);
  std::ofstream(maps / "tower.bsp") << "fetched";
  CHECK_MSG(map_content(f.site, f.s, "tower", c, error, "beta"), error);
  CHECK(!map_content(f.site, f.s, "crypt", c, error, "beta"));
  const std::vector<uint8_t> pak = pak_of({"crypt"}, "someone");
  std::ofstream(maps / "crypt.pak", std::ios::binary)
      .write(reinterpret_cast<const char*>(pak.data()), static_cast<std::streamsize>(pak.size()));
  fs::last_write_time(maps, fs::last_write_time(maps) + std::chrono::seconds(2));
  CHECK_MSG(map_content(f.site, f.s, "crypt", c, error, "beta"), error);
  CHECK(has(f.page("/play?game=beta"), "/play/beta/crypt"));
}

TEST(the_switch_stands_on_every_page_with_no_server_on) {
  Fixture f;
  Results results;
  for (const std::string path : {"/", "/players", "/demos", "/play", "/results"}) {
    for (const std::string picked : {"", "beta", "gamma"}) {
      std::string target = path;
      if (!picked.empty()) target.append("?game=").append(picked);
      Answer a;
      if (path == "/results") {
        CHECK(results_answer(f.s, &results, target, 0, a));
        switch_on(a, f.games, f.p, f.s, target, nullptr);
      } else {
        a = hub_answer(f.p, f.s, target, 0, f.site);
      }
      const std::string row =
          "</header>\n<nav class=\"games\" aria-label=\"Game\"><a href=\"" + path + "?game=\"";
      CHECK_MSG(has(a.body, row), target);
      CHECK_MSG(has(a.body, path + "?game=alpha\"") && has(a.body, path + "?game=beta\""), target);
      // A game with neither files nor a match has a tab only while it is the one picked.
      CHECK_MSG(has(a.body, path + "?game=gamma\"") == (picked == "gamma"), target);
      CHECK(a.vary_cookie);
      // The bar's links keep the game.
      for (const char* to : {"/", "/players", "/demos", "/results", "/play"}) {
        const std::string link =
            "<a href=\"" + std::string(to) + (picked.empty() ? "" : "?game=" + picked) + "\"";
        CHECK_MSG(has(a.body.substr(0, a.body.find("</header>")), link), target + " " + to);
      }
    }
  }
  CHECK(has(f.page("/?game=beta"), "No Beta Two matches right now."));
  CHECK(has(f.page("/"), "Nobody is playing right now."));
  CHECK(has(f.page("/demos?game=beta"), "No Beta Two demo matches."));
  // A server of it on: the game has a tab.
  f.live("gamma", "yard");
  CHECK(has(f.page("/"), "/?game=gamma\">Gamma &lt;3&gt;</a>"));
}

TEST(each_page_shows_the_picked_game_alone) {
  Fixture f;
  f.live("alpha", "yard");
  f.live("beta", "yard");
  CHECK(has(f.page("/?game=beta"), "beta server") && !has(f.page("/?game=beta"), "alpha server"));
  const std::string who = f.page("/players?game=beta");
  CHECK(has(who, "beta-ann") && !has(who, "alpha-ann") && has(who, "<b>1</b> server"));
  CHECK(has(f.page("/players"), "alpha-ann") && has(f.page("/players"), "beta-ann"));
  Results r;
  for (const char* g : {"alpha", "beta"}) {
    ClassicResult c;
    c.game = g;
    c.name = std::string(g) + " result";
    r.kept.push_back(c);
  }
  Answer a;
  CHECK(results_answer(f.s, &r, "/results?game=beta", 0, a));
  CHECK(has(a.body, "beta result") && !has(a.body, "alpha result"));
  CHECK(results_answer(f.s, &r, "/v1/results", 0, a) && has(a.body, "alpha result"));
  // A relay's recording said to be of another game is left out; one that says nothing stays.
  RelayDemos rd;
  rd.rows.resize(3);
  rd.rows[0].game = "alpha";
  rd.rows[1].game = "beta";
  DemoQuery q;
  q.plays = "beta";
  CHECK(relay_demos_find(rd, q).size() == 2);
}

TEST(a_cookie_keeps_the_game_picked) {
  Fixture f;
  const auto ask = [&](const char* t) { return hub_answer(f.p, f.s, t, 0, f.site); };
  CHECK(ask("/?game=beta").cookie.rfind("game=beta; Path=/; SameSite=Lax; Max-Age=31536000", 0) ==
        0);
  CHECK(ask("/players?game=").cookie == "game=; Path=/; SameSite=Lax; Max-Age=0");
  CHECK(ask("/demos").cookie.empty());
  const auto at = [&](const char* target, const char* cookies) {
    return remembered_target(f.games, target, cookies);
  };
  CHECK(at("/demos?map=yard", "a=b; game=beta") == "/demos?map=yard&game=beta");
  CHECK(at("/", "game=beta") == "/?game=beta");
  CHECK(at("/?game=", "game=beta") == "/?game=");            // "All games" was asked for
  CHECK(at("/?game=alpha", "game=beta") == "/?game=alpha");  // the address wins
  CHECK(at("/", "game=delta") == "/" && at("/", "xgame=beta") == "/");
  CHECK(at("/v1/servers", "game=beta") == "/v1/servers");  // the API is asked as written
  // On the wire.
  HttpRequest req;
  CHECK(http_parse("GET / HTTP/1.1\r\nCookie: game=beta\r\n\r\n", req) == HttpParse::ok);
  CHECK(req.cookies == "game=beta");
  const std::string head = http_response(ask("/?game=beta"), true);
  CHECK(has(head, "\r\nSet-Cookie: game=beta;") && has(head, "\r\nVary: Cookie\r\n"));
}

TEST(files_are_opened_off_the_pages_thread) {
  HubSpec s = spec();
  std::atomic<bool> go{false};
  const auto open = s.plays[0].open;
  s.plays[0].open = [&, open](std::string_view c, ge::vfs::SearchPath& out, std::string& error) {
    while (!go) std::this_thread::yield();
    return open(c, out, error);
  };
  Fixture f;  // for its folders; its games are not asked
  Games games;
  games.start(s, {"alpha"}, "local", "");
  f.site.games = &games;
  const std::string at = f.live("alpha", "yard");
  const Answer wait = hub_answer(f.p, s, at, 0, f.site);
  CHECK(has(wait.body, "Opening the game") && packs(wait.body) == 0 && wait.max_age_s == 0);
  CHECK(has(hub_answer(f.p, s, "/play/alpha/yard", 0, f.site).body, "Opening the game"));
  go = true;
  while (games.files("alpha").state == FilesState::opening) std::this_thread::yield();
  CHECK(packs(hub_answer(f.p, s, at, 0, f.site).body) == 1);
  CHECK(games.take_said().size() == 1 && games.take_said().empty());
  CHECK(games.files("beta").state == FilesState::none);  // not one of hub_games
}

TEST(a_hub_of_one_game_has_no_switch) {
  Fixture f;
  HubSpec one = f.s;
  one.plays.clear();
  Games none;
  none.start(one, {}, "local", "", false);
  f.site.games = &none;
  for (const char* t : {"/", "/players", "/demos", "/?game=beta"}) {
    const Answer a = hub_answer(f.p, one, t, 0, f.site);
    CHECK(!has(a.body, "<nav class=\"games\"") && a.cookie.empty() && !a.vary_cookie);
  }
  CHECK(remembered_target(none, "/", "game=beta") == "/");
}

TEST(a_map_whose_files_cannot_be_packed_is_not_called_missing) {
  Fixture f;
  const std::string page = f.page(f.live("alpha", "box"));
  CHECK(has(page, "could not be made ready") && !has(page, "does not have"));
  CHECK(packs(page) == 0);
  // One the hub's files lack is still said to be missing.
  const std::string lacking = f.page(f.live("alpha", "castle"));
  CHECK(has(lacking, "castle") && has(lacking, "does not have"));
}
