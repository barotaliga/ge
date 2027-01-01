// Servers found and joined from a game's CLI (servers_find.cpp, servers_join.cpp): two games of a
// made-up series, each with its own protocol and filter, answered by stand-in servers on the
// loopback.
//
// ge:summary Tests servers find, filters and join: every game, each filter, what stops a join
// ge:keywords test gamecli servers-find servers-join servers-filters password full map-missing
// ge:skill agent-interface net testing
#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <string>
#include <thread>
#include <utility>
#include <vector>

#include "check.hpp"
#include "cli/game/gamecli.hpp"
#include "core/json_read.hpp"
#include "net/udp_socket.hpp"
#include "serverlist/server_browser.hpp"
#include "temp_dir.hpp"

namespace fs = std::filesystem;
namespace gc = ge::gamecli;
namespace gn = ge::net;

namespace {

// A game asks "<its letter>?" and a server of it answers "<letter>!name|map|mode|people|slots",
// then "|lock" or "|open", "|ff" or "|no" and the players' names.
template <char kGame>
size_t ask(uint8_t* out, size_t cap) {
  if (cap < 2) return 0;
  out[0] = static_cast<uint8_t>(kGame);
  out[1] = '?';
  return 2;
}
template <char kGame>
bool hear(const uint8_t* data, size_t size, gn::ServerInfo& out) {
  const std::string text(reinterpret_cast<const char*>(data), size);
  if (text.size() < 2 || text[0] != kGame || text[1] != '!') return false;
  std::vector<std::string> part(1);
  for (const char c : text.substr(2)) c == '|' ? part.emplace_back() : part.back() += c;
  if (part.size() < 7) return false;
  out = {};
  out.name = part[0];
  out.map = part[1];
  out.mode = part[2];
  out.players = std::atoi(part[3].c_str());
  out.max_players = std::atoi(part[4].c_str());
  out.locked = part[5] == "lock";
  out.keys = {{"ff", part[6] == "ff" ? "1" : "0"}};
  for (size_t i = 7; i < part.size(); i++) {
    gn::ServerPlayer p;
    p.name = part[i];
    p.bot = p.name.starts_with('*');
    out.bots += p.bot ? 1 : 0;
    out.roster.push_back(p);
  }
  return true;
}

struct StandIn {
  char game;
  std::string says;
  std::atomic<int> then{-1};  // the people on in every answer after the next one
  int people = -1;            // in place of what `says` counts
  gn::UdpSocket sock;
  std::atomic<bool> stop{false};
  std::thread thread;

  StandIn(char g, std::string s) : game(g), says(std::move(s)) {}
  bool open() {
    std::string error;
    if (!gn::udp_open(sock, gn::loopback_v4(0), &error)) return false;
    thread = std::thread([this] {
      std::array<uint8_t, 512> packet{};
      while (!stop) {
        gn::Address from;
        const int got = gn::udp_receive(sock, packet.data(), packet.size(), from);
        if (got == 2 && (game == '*' || packet[0] == static_cast<uint8_t>(game)) &&
            packet[1] == '?') {
          const std::string r = std::string(1, static_cast<char>(packet[0])) + "!" + said();
          gn::udp_send(sock, from, reinterpret_cast<const uint8_t*>(r.data()), r.size());
          people = then;
        }
        if (got <= 0) std::this_thread::sleep_for(std::chrono::milliseconds(1));
      }
    });
    return true;
  }
  std::string said() const {
    const int n = people;
    if (n < 0) return says;
    size_t at = 0;
    for (int bar = 0; bar < 3; bar++) at = says.find('|', at) + 1;
    return says.substr(0, at) + std::to_string(n) + says.substr(says.find('|', at));
  }
  std::string address() const { return "127.0.0.1:" + std::to_string(sock.local.port); }
  ~StandIn() {
    stop = true;
    if (thread.joinable()) thread.join();
    gn::udp_close(sock);
  }
};

bool no_beta = false;  // Beta's files are not added

// Nobody answers there.
constexpr gn::ShippedServer kShipped[] = {{"first", "127.0.0.1:1", "b"},
                                          {"second", "127.0.0.1:2", "b"}};

bool is_b(const gc::Ctx& ctx) { return ctx.flag("base") == "b"; }

gc::Spec series() {
  gc::Spec s;
  s.game = "my_series";
  s.title = "My Series";
  s.cli = "mycli";
  s.window = "mygame";
  s.flags = {{"base", "<a|b>", "the game"}};
  s.game_words = {{"alpha", "base", "a"}, {"first", "base", "a"}, {"beta", "base", "b"}};
  s.asks_of = [](const gc::Ctx& ctx) {
    gc::Asks a;
    a.lan_first = 1;  // no broadcast
    a.lan_last = 0;
    a.query.status = is_b(ctx) ? ask<'b'> : ask<'a'>;
    a.query.read_status = is_b(ctx) ? hear<'b'> : hear<'a'>;
    a.shared_game = is_b(ctx) ? "b" : "a";
    return a;
  };
  s.locate = [](const gc::Ctx& ctx, gc::Places& p, std::string& error) {
    if (is_b(ctx) && no_beta) {
      error = "Beta's files are not here";
      return false;
    }
    p.game = is_b(ctx) ? "Beta" : "Alpha";
    return true;
  };
  s.masters.shipped = kShipped;
  s.browser_game = [](const gc::Ctx& ctx, ge::serverlist::BrowserGame& g) {
    g.shipped = {};  // as the page of a game the player has not added yet
    g.servers_folder.clear();
    if (is_b(ctx))
      g.filters = {{"FRIENDLY FIRE", "", "ff", {{1, "NO FRIENDLY FIRE", "1", false}}, 0, "0"}};
    g.has_map = [](const std::string& map) { return map != "far"; };
  };
  s.join_words = [](const gc::Ctx& ctx, const std::string& a, std::vector<std::string>& w) {
    if (ctx.has("password")) w.insert(w.end(), {"+password", ctx.flag("password")});
    w.insert(w.end(), {"+base", ctx.flag("base"), "+connect", a});
  };
  s.spectate_words = [](const gc::Ctx&, const std::string& a, std::vector<std::string>& w) {
    w.insert(w.end(), {"+observe", a});
  };
  return s;
}

struct Cli {
  fs::path root;
  explicit Cli(const char* name) : root(fs::temp_directory_path() / name) {
    std::error_code ec;
    fs::remove_all(root, ec);
    fs::create_directories(root / "set", ec);
  }
  ~Cli() { ge::test::clear_dir(root); }
  int run(std::vector<std::string> args, std::string& out) const {
    args.push_back("--settings=" + (root / "set").string());
    args.push_back("--state=" + (root / "state").string());
    args.push_back("--logs=" + (root / "logs").string());
    if (args[0] == "servers") args.push_back("--shared-servers=" + (root / "servers").string());
    return gc::run(series(), args, out, (root / "bin").string());
  }
  ge::core::FlatJson json(std::vector<std::string> args, int want = 0) const {
    std::string out, error;
    args.emplace_back("--json");
    const int rc = run(args, out);
    CHECK_MSG(rc == want, out);
    ge::core::FlatJson j;
    CHECK_MSG(ge::core::read_flat(out, j, error, true), error + "\n" + out);
    return j;
  }
};

std::vector<std::string> names(const ge::core::FlatJson& j) {
  std::vector<std::string> out;
  for (int i = 0; j.count("result.servers." + std::to_string(i) + ".name") != 0; i++)
    out.push_back(j.at("result.servers." + std::to_string(i) + ".name").text);
  std::sort(out.begin(), out.end());
  return out;
}
using Names = std::vector<std::string>;
bool has(const std::string& s, const std::string& part) { return s.find(part) != s.npos; }

}  // namespace

TEST(a_search_goes_over_every_game_with_the_browsers_own_filters) {
  StandIn duel('a', "Duel house|dm6|duel|1|2|open|no|Ann"),
      busy('a', "Busy|far|ffa|3|8|open|no|Bo|Cy|*Di"), beta('b', "Beta den|q2dm1|ffa|0|8|lock|ff");
  if (!duel.open() || !busy.open() || !beta.open()) {
    ge::test::skip("no loopback socket here");
    return;
  }
  const Cli cli("ge_gamecli_find");
  const std::string at = "--server=" + duel.address() + "," + busy.address() + "," + beta.address();
  // A game's server answers that game alone, so the others' questions wait for nobody.
  const auto find = [&](std::vector<std::string> more) {
    more.insert(more.begin(), {"servers", "find"});
    more.insert(more.end(), {at, "--wait=0.4"});
    return cli.json(more);
  };
  ge::core::FlatJson j = find({});
  CHECK(names(j) == Names({"Beta den", "Busy", "Duel house"}));
  CHECK(j["result.found"].number == 3);
  CHECK(names(find({"--game=beta"})) == Names({"Beta den"}));
  CHECK(names(find({"--game=b"})) == Names({"Beta den"}));
  CHECK(names(find({"duel"})) == Names({"Duel house"}));
  CHECK(names(find({"--map=dm6"})) == Names({"Duel house"}));  // not q2dm1's
  CHECK(names(find({"--player=ann"})) == Names({"Duel house"}));
  CHECK(names(find({"--people=1"})) == Names({"Busy", "Duel house"}));
  CHECK(names(find({"--free=2", "--not-empty"})) == Names({"Busy"}));
  CHECK(names(find({"--mode=ffa", "--no-password"})) == Names({"Busy"}));
  CHECK(names(find({"is:downloads"})) == Names({"Busy"}));
  CHECK(names(find({"--game=beta", "--filter=friendly fire=no friendly fire"})).empty());
  CHECK(names(find({"--limit=1", "--sort=players"})) == Names({"Busy"}));
  j = find({"--game=alpha", "--people=3"});
  CHECK(names(j).empty() && has(j["next"].text, "loosen the search: 2"));
  // What an answer says of one.
  j = find({"busy"});
  CHECK(j["result.servers.0.people"].number == 2 && j["result.servers.0.bots"].number == 1);
  CHECK(j["result.servers.0.game"].text == "alpha" && j["result.servers.0.map_missing"].boolean);
  CHECK(j["result.servers.0.join"].text ==
        "mycli servers join " + busy.address() + " --game=alpha");
  // `servers` is one game's.
  j = cli.json({"servers", at, "--wait=0.4"});
  CHECK(names(j) == Names({"Busy", "Duel house"}));

  std::string out;
  CHECK(cli.run({"servers", "find", "--ping=near"}, out) == 2 && has(out, "servers filters"));
  CHECK(cli.run({"servers", "find", "--game=gamma"}, out) == 2 && has(out, "alpha, beta, all"));
  CHECK(cli.run({"servers", "find", "--sort=age"}, out) == 2 && has(out, "timelimit"));
  CHECK(cli.run({"servers", "find", "--filter=COLOUR=RED"}, out) == 2);
}

// A server that answers both games' questions is one row, the first game's.
TEST(a_server_of_two_games_is_told_once) {
  StandIn s('*', "Both|dm6|ffa|1|8|open|no|Ann");
  if (!s.open()) {
    ge::test::skip("no loopback socket here");
    return;
  }
  const Cli cli("ge_gamecli_both");
  const ge::core::FlatJson j =
      cli.json({"servers", "find", "--server=" + s.address(), "--wait=0.4"});
  CHECK(names(j) == Names({"Both"}));
  CHECK(j.at("result.servers.0.game").text == "alpha");
  CHECK(j.at("result.asked").number == 1 && j.at("result.games.1.found").number == 0);
}

// One match at several addresses is one row, and a bot known by its name is no person.
TEST(one_match_at_many_ports_is_one_row) {
  const std::string says = "Many|dm6|ffa|3|8|open|no|Ann|Bo|WallFly[BZZZ]";
  StandIn a('a', says), b('a', says), c('a', says), other('a', "Many|dm4|ffa|1|8|open|no|Cy");
  if (!a.open() || !b.open() || !c.open() || !other.open()) {
    ge::test::skip("no loopback socket here");
    return;
  }
  const Cli cli("ge_gamecli_ports");
  const ge::core::FlatJson j = cli.json(
      {"servers", "find", "--game=alpha", "--sort=players", "--wait=0.4",
       "--server=" + a.address() + "," + b.address() + "," + c.address() + "," + other.address()});
  CHECK(names(j) == Names({"Many", "Many"}));
  CHECK(j.at("result.servers.0.people").number == 2 && j.at("result.servers.0.bots").number == 1);
  CHECK(j.count("result.servers.0.also_at.1") == 1);
  CHECK(j.count("result.servers.1.also_at.0") == 0);
  CHECK(j.at("result.left_out").number == 0);
  const int low = std::min({a.sock.local.port, b.sock.local.port, c.sock.local.port});
  CHECK(j.at("result.servers.0.address").text == "127.0.0.1:" + std::to_string(low));
}

TEST(people_who_gave_a_name_come_first) {
  StandIn silent('a', "Silent|dm6|duel|1|2|open|no|UnnamedPlayer"),
      lively('a', "Lively|dm6|duel|1|2|open|no|Ann");
  if (!silent.open() || !lively.open()) {
    ge::test::skip("no loopback socket here");
    return;
  }
  const Cli cli("ge_gamecli_named");
  const ge::core::FlatJson j =
      cli.json({"servers", "find", "--game=alpha", "--people=1", "--wait=0.4",
                "--server=" + silent.address() + "," + lively.address()});
  CHECK(j.at("result.servers.0.name").text == "Lively");
  CHECK(j.at("result.servers.0.named").number == 1 && j.at("result.servers.1.named").number == 0);
}

TEST(a_strangers_words_are_printed_as_plain_short_text) {
  StandIn s('a', "Hi\n\x1b[2J" + std::string(200, 'x') + "|dm6|ffa|0|8|open|no");
  if (!s.open()) {
    ge::test::skip("no loopback socket here");
    return;
  }
  const Cli cli("ge_gamecli_strangers");
  const ge::core::FlatJson j =
      cli.json({"servers", "find", "--game=alpha", "--server=" + s.address()});
  const std::string name = j.at("result.servers.0.name").text;
  CHECK_MSG(name.size() < 70 && name.starts_with("Hi9[2Jx"), name);
}

// No list reached is said as that, never as nobody playing.
TEST(a_search_that_reached_no_list_says_so) {
  const Cli cli("ge_gamecli_offline");
  const ge::core::FlatJson j =
      cli.json({"servers", "find", "--game=alpha", "--master=127.0.0.1:1", "--wait=0.3"});
  CHECK(j.at("result.lists").number == 1 && j.at("result.lists_answered").number == 0);
  CHECK(has(j.at("summary").text, "none of the 1 server lists answered"));
}

// A new player: no settings, no servers folder, the game's files not added.
TEST(a_first_search_asks_the_lists_the_game_ships) {
  const Cli cli("ge_gamecli_first");
  ge::test::clear_dir(cli.root);
  no_beta = true;
  const ge::core::FlatJson j = cli.json({"servers", "find", "--game=beta", "--wait=0.3"});
  no_beta = false;
  CHECK(j.at("result.masters").number == 2 && j.at("result.lists").number == 2);
  CHECK(!has(j.at("next").text, "no master is asked"));
}

TEST(the_filters_are_listed_with_each_games_own) {
  const Cli cli("ge_gamecli_filters");
  const ge::core::FlatJson j = cli.json({"servers", "filters"});
  CHECK(j.at("result.games.1.title").text == "Beta");
  CHECK(j.at("result.games.1.filters.0.choices.0").text == "NO FRIENDLY FIRE");
  CHECK(j.at("result.games.0.saved.1.name").text == "NEAR");
}

TEST(a_join_says_what_stands_in_the_way_first) {
  StandIn open('a', "Open|far|ffa|1|8|open|no|Ann"), locked('b', "Locked|q2dm1|ffa|0|8|lock|no"),
      full('a', "Full|dm6|duel|2|2|open|no|Ann|Bo");
  if (!open.open() || !locked.open() || !full.open()) {
    ge::test::skip("no loopback socket here");
    return;
  }
  const Cli cli("ge_gamecli_join");
  const auto join = [&](const StandIn& s, std::vector<std::string> more, int want = 0) {
    more.insert(more.begin(), {"servers", "join", s.address()});
    more.emplace_back("--dry-run");
    return cli.json(more, want);
  };
  // The game is asked of the server, and a map that must be fetched is no reason to refuse.
  ge::core::FlatJson j = join(open, {});
  CHECK(has(j["result.command"].text, "+base a +connect " + open.address()));
  CHECK(has(j["summary"].text, "the map far is not here"));
  j = join(locked, {}, 1);
  CHECK(has(j["error"].text, "takes a password") && has(j["next"].text, "--game=beta"));
  j = join(locked, {"--password=hush"});
  CHECK(has(j["result.command"].text, "+password *** +base b +connect"));
  j = join(full, {}, 1);
  CHECK(has(j["error"].text, "is full (2/2)") && has(j["next"].text, "--when-free"));
  CHECK(has(join(full, {"--spectate"})["result.command"].text, "+observe " + full.address()));
  CHECK(has(join(full, {"--anyway"})["result.command"].text, "+connect"));
  // Its rules and its players, without naming the game either.
  j = cli.json({"server", "info", locked.address()});
  CHECK(j["result.name"].text == "Locked" && has(j["next"].text, "--game=beta"));
  j = cli.json({"players", open.address()});
  CHECK(j["result.players.0.name"].text == "Ann");
  // Nobody there.
  j = cli.json({"servers", "join", "127.0.0.1:1", "--wait=0.3"}, 1);
  CHECK(has(j["error"].text, "did not answer"));
  // A place comes free: then the game would start, if this machine had it.
  full.then = 1;
  j = cli.json({"servers", "join", full.address(), "--when-free=1"}, 1);
  CHECK_MSG(has(j["error"].text, "mygame"), j["error"].text);
}
