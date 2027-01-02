// The window's part of the reference manual: every flag `parse` takes is one the manual lists,
// and every game's own layer is described in its own pass (Quake's being QuakeWorld's too).
//
// ge:summary Tests for the window's manual: the flags table, each game's pass
// ge:keywords manual flags kflags known_flag describe_games pass test
// ge:skill console shooter testing
#include <string>
#include <string_view>
#include <vector>

#include "check.hpp"
#include "console/manual_page.hpp"
#include "shooters_edge/client/window/args.hpp"
#include "shooters_edge/client/window/manual.hpp"
#include "shooters_edge/net/net_module.hpp"
#include "shooters_edge/server/rules_manual.hpp"

namespace {

namespace cl = shooters_edge::client;
namespace con = ge::console;

bool parse_words(std::vector<std::string> words, cl::Args& a, std::string& why) {
  words.insert(words.begin(), "se");
  std::vector<char*> argv;
  argv.reserve(words.size());
  for (std::string& w : words) argv.push_back(w.data());
  return cl::parse(static_cast<int>(argv.size()), argv.data(), a, why);
}

}  // namespace

TEST(every_listed_flag_is_taken_as_a_flag_and_no_other) {
  for (const cl::Flag& f : cl::kFlags) {
    for (const std::string_view n : {f.name, f.also}) {
      if (n.empty()) continue;
      cl::Args a;
      std::string why;
      std::vector<std::string> words = {std::string(n)};
      if (n.back() == '=') {
        words[0] += n == "--size=" || n == "--resolution=" ? "720p"
                    : n == "--from=" || n == "--to="       ? "0:01"
                                                           : "1";
      } else {
        for (char ch : f.arg)
          if (ch == '<') words.emplace_back("x");
      }
      CHECK(parse_words(words, a, why));
      CHECK(a.plus.empty());  // its value taken, nothing left over as a console line
    }
  }
  cl::Args a;
  std::string why;
  CHECK(!parse_words({"-nosuchflag"}, a, why));
  CHECK(cl::known_flag("--game") && cl::known_flag("-hidden") && !cl::known_flag("-nope"));
  const std::vector<con::FlagDoc> docs = cl::flag_docs();
  CHECK(docs.size() == std::size(cl::kFlags) + 2);  // -config and -logfile first
  CHECK(docs.front().name == "-config");
  CHECK(cl::usage().find("[-manual <file>]") != std::string::npos);
}

#if SE_BUILT_Q1 && SE_BUILT_Q2  // Quake's and Quake II's passes
TEST(each_game_is_described_in_its_own_pass) {
  con::Console c(false);
  cl::GameCvarValues v;
  cl::GameStart start;
  const shooters_edge::profiles::GameProfile& q1 = shooters_edge::profiles::q1_game();
  cl::add_start_cvars(c, start, q1);
  cl::add_game_cvars(c, v, q1, {});
  const con::ManualSource s = cl::describe_games(c, v, {}, start, q1);
  CHECK(s.programs.size() == 1 && s.programs[0].id == "se");
  // Quake, QuakeWorld, Quake II, Quake III Arena, Return to Castle Wolfenstein and Doom, then the
  // mission packs, each taking in its game's rows.
  CHECK(s.games.size() == 11);
  bool arena = false, team_arena = false;
  for (const con::ManualName& g : s.games) {
    arena = arena || g.id == "q3";
    team_arena = team_arena || (g.id == "q3-missionpack" && g.name == "Team Arena" &&
                                g.takes_in == std::vector<std::string>{"q3"});
  }
  CHECK(arena && team_arena);
  bool armagon = false;
  for (const con::ManualName& g : s.games)
    armagon = armagon || (g.id == "q1-hipnotic" && g.name == "Scourge of Armagon" &&
                          g.takes_in == std::vector<std::string>{"q1"} &&
                          g.note.find("-game hipnotic") != std::string::npos);
  CHECK(armagon);
  bool q1_pass = false, q2_pass = false, q2_own = false;
  for (const con::ManualEntry& e : s.entries) {
    q1_pass = q1_pass || e.games == "q1,qw";
    q2_pass = q2_pass || e.games == "q2";
    q2_own = q2_own || (e.games == "q2" && e.layer == "game:q2");
  }
  CHECK(q1_pass && q2_pass && q2_own);
  // The loaded game's layer is back.
  CHECK(v.layer == "game:q1");
  const std::vector<con::ManualRow> rows = con::manual_rows(s);
  bool q2_only = false;
  for (const con::ManualRow& r : rows)
    q2_only = q2_only || (r.games == std::vector<std::string>{"q2"});
  CHECK(q2_only);
}
#endif

// The rules' own settings, made with no map, each game's in its own layer: Quake's (the settings
// every Quake program reads) for Quake's and QuakeWorld's pass, Quake II's for its own.
TEST(the_rules_own_settings_are_described_per_game) {
  const auto has = [](const std::vector<ge::console::ManualEntry>& v, const char* name,
                      const char* layer) {
    for (const ge::console::ManualEntry& e : v)
      if (e.name == name && e.layer == layer && !e.help.empty()) return true;
    return false;
  };
  // Each game's only in a build that has it.
#if SE_BUILT_Q1
  std::vector<ge::console::ManualEntry> quake;
  shooters_edge::server::rules_manual("q1,qw", quake);
  for (const char* name : {"deathmatch", "coop", "skill", "fraglimit"})
    CHECK_MSG(has(quake, name, "game:q1"), name);
  CHECK(!has(quake, "dmflags", "game:q1"));
#endif
#if SE_BUILT_Q2
  std::vector<ge::console::ManualEntry> q2;
  shooters_edge::server::rules_manual("q2", q2);
  for (const char* name : {"deathmatch", "coop", "skill", "fraglimit"})
    CHECK_MSG(has(q2, name, "game:q2"), name);
  CHECK(has(q2, "dmflags", "game:q2"));
#endif
#if SE_BUILT_Q3
  // Quake III Arena's are its own: the game by its number, no deathmatch switch.
  std::vector<ge::console::ManualEntry> q3;
  shooters_edge::server::rules_manual("q3", q3);
  for (const char* name : {"g_gametype", "fraglimit", "capturelimit", "sv_fps"})
    CHECK_MSG(has(q3, name, "game:q3"), name);
  CHECK(!has(q3, "deathmatch", "game:q3"));
#endif
}

#if SE_BUILT_Q3
// What Quake III Arena's dedicated server keeps beside its rules is in the reference manual too.
TEST(the_dedicated_server_s_own_settings_are_described) {
  const shooters_edge::net::NetModule* q3 = nullptr;
  for (const shooters_edge::net::NetModule* m : shooters_edge::net::net_modules())
    if (std::string_view(m->id) == "q3") q3 = m;
  CHECK(q3 != nullptr && q3->server_manual != nullptr);
  if (q3 == nullptr || q3->server_manual == nullptr) return;
  const std::vector<con::ManualEntry> own = q3->server_manual("game:q3");
  for (const char* name : {"sv_pure", "sv_maxrate", "sv_master1", "sv_master5", "sv_minping",
                           "sv_floodprotect", "sv_privateclients", "g_log", "cr_enabled"}) {
    bool told = false;
    for (const con::ManualEntry& e : own)
      told = told || (e.name == name && e.layer == "game:q3" && !e.help.empty());
    CHECK_MSG(told, name);
  }
}
#endif
