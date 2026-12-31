// What you play shown on Discord (client/window/discord_presence.hpp), against the simulated
// Discord app: the words of each kind of game, the one form a join's words may have, the
// application's number that turns it all on, a friend's ask told, answered and left waiting, a
// friend's game joined.
//
// ge:summary Tests Discord's status: words of a match, join words, asks answered, joins, off
// ge:keywords test discord presence rich-presence ask-to-join join-secret cl_discord sim-discord
// ge:skill services shooter testing
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

#include "check.hpp"
#include "console/console.hpp"
#include "net/address.hpp"
#include "services/sim_discord.hpp"
#include "shooters_edge/client/demos/demo.hpp"
#include "shooters_edge/client/window/discord_presence.hpp"

namespace {

namespace cl = shooters_edge::client;
namespace gn = ge::net;
namespace sv = ge::services;
using Doing = cl::Playing::Doing;

constexpr std::string_view kApp = "123456789012345678";
constexpr int64_t kSecond = 1'000'000;

cl::Playing match_on(const char* address) {
  cl::Playing p{.doing = Doing::match,
                .scored = true,
                .game = "Quake III Arena",
                .id = "q3",
                .map = "q3dm17",
                .mode = "ffa",
                .score = 12,
                .place = 2,
                .players = 3,
                .most = 8};
  if (*address != '\0') CHECK(gn::parse_address(address, p.server));
  return p;
}

// The window's side beside the app: a second's frames at a time.
struct Desk {
  sv::SimDiscord app;
  ge::console::Console con;
  cl::DiscordPresence discord{[this] { return app.link(); }};
  cl::Playing playing = match_on("203.0.113.7:27960");
  int64_t now = 0;
  std::string said;
  std::optional<cl::GameJoin> join;

  Desk() {
    discord.add_settings(con);
    con.set_sink([this](std::string_view line) { said += std::string(line) + "\n"; });
  }
  void run(int seconds) {
    for (int i = 0; i < seconds * 10; i++, now += kSecond / 10) {
      if (discord.due(now)) discord.set_playing(playing, now, 1'700'000'000'000 + now / 1000);
      cl::DiscordPresence::Told t = discord.frame(now);
      for (const std::string& line : t.said) said += line + "\n";
      if (t.join) join = t.join;
    }
  }
  bool heard(std::string_view words) const { return said.find(words) != std::string::npos; }
  bool shows(std::string_view words) const { return app.shown().find(words) != std::string::npos; }
};

}  // namespace

TEST(each_kind_of_game_has_its_words) {
  cl::Playing p = match_on("");
  sv::Activity a = cl::activity_of(p, 5000, "se-own", true);
  CHECK(a.details == "Quake III Arena: q3dm17");
  CHECK(a.state == "Free for all, 12 frags, 2nd of 3");
  CHECK(a.party_size == 3 && a.party_max == 8 && a.start_ms == 5000 && a.join_secret.empty());
  p.score = 1, p.place = 11, p.players = 12, p.most = 16;
  CHECK(cl::activity_of(p, 0, "x", true).state == "Free for all, 1 frag, 11th of 12");
  p.mode = "ctf";
  p.teams = {{"red", 3}, {"^1blue\n", 1}};
  CHECK(cl::activity_of(p, 0, "x", true).state == "Capture the flag, red 3, blue 1");
  p.watching = true;
  CHECK(cl::activity_of(p, 0, "x", true).state == "Watching: Capture the flag");

  cl::Playing level{.doing = Doing::single,
                    .game = "Quake",
                    .id = "q1",
                    .map = "e1m1",
                    .title = "the Slipgate Complex"};
  a = cl::activity_of(level, 0, "x", true);
  CHECK(a.details == "Quake: the Slipgate Complex (e1m1)" && a.state == "Single player");
  CHECK(a.party_id.empty());
  level.doing = Doing::demo;
  CHECK(cl::activity_of(level, 0, "x", true).state == "Watching a demo on e1m1");
  CHECK(cl::activity_of({}, 0, "x", true).details == "In the menu");
}

TEST(every_activity_is_one_discord_takes) {
  cl::Playing p = match_on("203.0.113.7:27960");
  p.map = p.title = p.mode = std::string(400, 'x') + "\x01\xff";
  p.teams = {{std::string(300, 'r'), 1}, {"", 2}, {"b", 3}, {"c", 4}, {"d", 5}};
  for (const Doing d :
       {Doing::menu, Doing::single, Doing::coop, Doing::match, Doing::demo, Doing::broadcast})
    for (const int players : {0, 5, 40}) {
      p.doing = d;
      p.players = players;
      CHECK(sv::check_activity(cl::activity_of(p, 1, "se1", true)).empty());
    }
}

TEST(a_status_and_a_stream_tell_the_same_match) {
  gn::Status st;
  st.map = "dm6", st.mode = "2on2", st.max_players = 4;
  st.players = {{.name = "niko", .team = "a", .score = 9},
                {.name = "ann", .team = "b", .score = 14},
                {.name = "eye", .team = "", .flags = gn::kPlayerSpectator}};
  st.teams = {{.name = "a", .score = 9}, {.name = "b", .score = 14}};
  cl::Playing p{.doing = Doing::match};
  cl::playing_told(p, st, "niko");
  CHECK(p.scored && !p.watching && p.score == 9 && p.place == 2 && p.players == 2);
  CHECK(p.teams.size() == 2 && p.teams[0].name == "b");
  cl::playing_told(p, st, "eye");
  CHECK(p.watching && !p.scored);

  cl::DemoState s;
  s.map = "dm6";
  s.names[0] = "niko", s.names[1] = "ann";
  s.frags[0] = 9, s.frags[1] = 14;
  s.player = 0;
  s.serverinfo = {{"maxclients", "8"}, {"deathmatch", "1"}, {"needpass", "2"}};
  cl::Playing q{.doing = Doing::match};
  cl::playing_told(q, s);
  CHECK(q.map == "dm6" && q.mode == "1on1" && q.score == 9 && q.place == 2 && q.most == 8);
  CHECK(!q.locked);  // only its watchers are asked for a password
  s.serverinfo.back().second = "1";
  cl::playing_told(q, s);
  CHECK(q.locked);
}

TEST(only_a_server_friends_can_reach_is_joined) {
  CHECK(cl::join_words(match_on("203.0.113.7:27960")) == "se1 q3 203.0.113.7:27960");
  CHECK(cl::join_words(match_on("[2a00::7]:27960")) == "se1 q3 [2a00::7]:27960");
  for (const char* away : {"", "192.168.1.4:27960", "127.0.0.1:27960", "100.64.1.1:27960"})
    CHECK(cl::join_words(match_on(away)).empty());
  cl::Playing p = match_on("203.0.113.7:27960");
  p.locked = true;
  CHECK(cl::join_words(p).empty());
  p.locked = false;
  p.doing = Doing::demo;
  CHECK(cl::join_words(p).empty());
}

TEST(a_joins_words_are_an_address_and_nothing_else) {
  const std::optional<cl::GameJoin> j = cl::read_join_words("se1 q3 203.0.113.7:27960");
  CHECK(j && j->game == "q3" && gn::to_string(j->server) == "203.0.113.7:27960");
  for (const char* bad :
       {"", "se1", "se1 q3", "se1 q3 ", "se2 q3 203.0.113.7:27960", "se1 q9 203.0.113.7:27960",
        "se1 q3 203.0.113.7:27960;quit", "se1 q3 203.0.113.7:27960 quit", "se1 q3 host.example:1",
        "se1 q3 192.168.1.1:27960", "se1 q3 203.0.113.7:0", "se1 q3 sim:3:5",
        "se1 q3\n203.0.113.7:27960"})
    CHECK(!cl::read_join_words(bad));
}

TEST(nothing_is_told_without_the_games_number) {
  Desk d;
  d.con.execute("cl_discord_app \"\"");
  d.run(5);
  CHECK(d.app.shown().empty() && d.app.updates() == 0 && d.said.empty());
  d.con.execute("discord");
  CHECK(d.heard("no Discord number"));
  d.con.execute("cl_discord_app 12ab");
  d.run(2);
  CHECK(d.heard("17 to 20 figures") && d.app.shown().empty());
  d.con.execute("cl_discord_app " + std::string(kApp));
  d.run(6);
  CHECK(d.shows("Quake III Arena: q3dm17") && d.shows("Free for all, 12 frags, 2nd of 3"));
  CHECK(d.app.refusals() == 0);
  d.con.execute("cl_discord 0");
  d.run(2);
  CHECK(d.app.shown().empty());
}

TEST(the_games_own_number_is_there_with_nothing_set) {
  Desk d;
  d.run(6);
  CHECK(d.shows("Quake III Arena: q3dm17") && d.app.refusals() == 0);
  CHECK(d.con.cvars().find("cl_discord_app")->is_default());
}

TEST(the_clock_runs_from_the_map_not_from_the_score) {
  Desk d;
  d.con.execute("cl_discord_app " + std::string(kApp));
  d.run(6);
  const std::string start = d.app.shown().substr(d.app.shown().find("\"start\":"), 21);
  d.playing.score = 13;
  d.run(6);
  CHECK(d.shows("13 frags") && d.shows(start));
  d.playing.map = "q3tourney2";
  d.run(6);
  CHECK(d.shows("q3tourney2") && !d.shows(start));
}

TEST(a_friends_ask_waits_for_the_players_answer) {
  Desk d;
  d.con.execute("cl_discord_app " + std::string(kApp));
  d.run(6);
  d.app.ask_to_join(7, "^1Mia");
  d.app.ask_to_join(8, "Bo Ek");
  d.run(1);
  CHECK(d.heard("Mia asks on Discord to join your game") && d.app.answers().empty());
  d.con.execute("discord accept bo ek");
  d.con.execute("discord refuse");
  d.run(1);
  const auto answers = d.app.answers();
  CHECK(answers.size() == 2);
  if (answers.size() != 2) return;
  CHECK(answers[0].first == 8 && answers[0].second);
  CHECK(answers[1].first == 7 && !answers[1].second);
  CHECK(d.heard("Bo Ek can join you now.") && d.heard("Mia was turned away."));
  d.con.execute("discord accept");
  CHECK(d.heard("Nobody is asking"));
  // Left alone a minute, the ask is answered no.
  d.app.ask_to_join(9, "Al");
  d.run(62);
  CHECK(d.app.answers().size() == 3 && !d.app.answers()[2].second && d.heard("Al waited"));
}

TEST(no_asks_where_they_are_not_wanted) {
  Desk d;
  d.con.execute("cl_discord_app " + std::string(kApp));
  d.con.execute("cl_discord 1");
  d.run(6);
  CHECK(d.shows("q3dm17") && !d.shows("203.0.113.7"));
  d.app.ask_to_join(7, "Mia");
  d.run(2);
  CHECK(!d.heard("Mia"));
}

TEST(a_friends_game_chosen_in_discord_is_joined) {
  Desk d;
  d.con.execute("cl_discord_app " + std::string(kApp));
  d.run(6);
  d.app.join("se1 q1 203.0.113.9:27500");
  d.run(1);
  CHECK(d.join && d.join->game == "q1" && gn::to_string(d.join->server) == "203.0.113.9:27500");
  d.join.reset();
  d.app.join("se1 q1 203.0.113.9:27500;exec x");
  d.run(1);
  CHECK(!d.join && d.heard("could not be joined"));
}
