// The script player (labs/gen3_script_player.hpp) with Quake III Arena's words on our own server of
// the game, over the simulated network: two players join, walk, talk, see each other, shoot,
// leave and vanish as a script says; each is told what he should be, and the steps he foresees
// are the server's own, on a good line and on one made worse.
//
// ge:summary Tests of the script player on Quake III Arena's server: joins, walks, told lines,
// ge:summary foreseen steps, a bad line, a recording kept
// ge:keywords q3 script-player play-script transcript foreseen bad-line vanish recording test
// ge:skill net labs
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

#include "check.hpp"
#include "net/sim_network.hpp"
#include "server/server.hpp"
#include "shooters_edge/games/q3/client/q3_demo_dm68.hpp"
#include "shooters_edge/games/q3/labs/q3_play_game.hpp"
#include "shooters_edge/games/q3/net/q3_dedicated.hpp"
#include "shooters_edge/games/q3/net/q3_host.hpp"
#include "shooters_edge/games/q3/server/q3_scenarios.hpp"
#include "temp_dir.hpp"

using namespace shooters_edge::labs;  // NOLINT(google-build-using-namespace)

namespace {

namespace fs = std::filesystem;
namespace gn = ge::net;
namespace net = shooters_edge::net;

std::string file_text(const fs::path& path) {
  std::ifstream in(path, std::ios::binary);
  return {std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
}

// The game's folder with the scenarios' hall as its one map.
fs::path folder() {
  const fs::path root = fs::temp_directory_path() / "ge_q3_script_player";
  ge::test::clear_dir(root);
  std::vector<uint8_t> bytes;
  std::string error;
  CHECK_MSG(shooters_edge::server::q3_scenario_hall_file(bytes, &error), error);
  fs::create_directories(root / "baseq3" / "maps");
  std::ofstream(root / "baseq3" / "maps" / "hall.bsp", std::ios::binary)
      .write(reinterpret_cast<const char*>(bytes.data()), std::streamsize(bytes.size()));
  return root;
}

// `script` played for `seconds` on our dedicated server; the run as it ended.
void play(ScriptRun<Q3PlayGame>& run, const fs::path& root, std::string_view script, double seconds,
          std::string_view line = "") {
  gn::SimNetwork net = gn::make_sim_network(1, {});
  gn::Transport port;
  gn::open_sim_transport(port, net, gn::sim_address(0, net::kPortQ3));
  ge::server::ServerConfig c;
  c.root = root.string();
  c.map = "hall";
  c.maxclients = 4;
  c.rules["sv_protocol"] = "classic";
  ge::server::Server server;
  std::string error;
  CHECK_MSG(ge::server::server_open(server, net::q3_dedicated_game(), c, &port, nullptr, error),
            error);
  PlayOptions options;
  options.server = gn::sim_address(0, net::kPortQ3);
  options.open = [&net](int n, gn::Transport& t) {
    return gn::open_sim_transport(t, net, gn::sim_address(uint32_t(n), net::kPortQ3));
  };
  CHECK_MSG(bad_line_words(line, options.line, error), error);
  options.worse = !line.empty();
  std::vector<PlayLine> lines;
  CHECK_MSG(read_play_script(script, lines, error), error);
  run.maps.files = [&root](std::string_view path, std::string& bytes) {
    bytes = file_text(root / "baseq3" / path);
    return !bytes.empty();
  };
  play_begin(run, std::move(options), std::move(lines));
  while (double(server.now_us) / 1e6 < seconds) {
    gn::sim_advance(net, server.now_us);
    play_step(run, double(server.now_us) / 1e6);
    ge::server::server_frame(server);
  }
  play_end(run);
}

bool told(const ScriptRun<Q3PlayGame>& run, int player, std::string_view text) {
  for (const PlayFact& f : run.facts)
    if (f.player == player && f.text.find(text) != std::string::npos) return true;
  return false;
}

}  // namespace

TEST(a_script_plays_two_players_on_our_server_and_keeps_what_each_was_told) {
  const fs::path root = folder();
  const fs::path kept = root / "kept.dm_68";
  ScriptRun<Q3PlayGame> run;
  play(run, root,
       "0 1 join\n"
       "0.5 2 setup name Second\n"
       "0.5 2 join\n"
       "2 1 record " +
           kept.string() +
           "\n"
           "2 1 face 2\n"
           "2.1 1 sight\n"
           "2.1 2 server say hello there\n"
           "2.5 1 fire 0.3\n"
           "3 1 look 0 90\n"
           "3 1 go 1 0\n"
           "3.4 1 go 0 0\n"
           "3.5 1 jump\n"
           "4.5 1 recorded\n"
           "5 2 vanish\n"
           "5.5 1 where\n"
           "6 1 leave\n"
           "6.5 1 where\n",
       7);
  const std::string all = transcript(run.facts);
  CHECK_MSG(told(run, 1, "plays hall as client 0"), all);
  CHECK_MSG(told(run, 2, "plays hall as client 1"), all);
  CHECK_MSG(told(run, 1, "told: Second: hello there"), all);
  CHECK_MSG(told(run, 1, "sees client 1 at "), all);
  CHECK_MSG(told(run, 1, "is alive, health "), all);
  CHECK_MSG(told(run, 1, "view 0 90"), all);
  CHECK_MSG(told(run, 2, "vanishes"), all);
  CHECK_MSG(told(run, 1, "is not on the server"), all);
  const PlayTotals& first = run.players[0].totals;
  CHECK_MSG(first.walked > 60, all);
  // The command that enters the level is not run by the server, so the first answer may differ.
  CHECK_MSG(first.answers > 50 && first.misses <= 1, all);
  CHECK(first.thrown == 0);

  shooters_edge::client::Q3DemoFacts facts;
  std::string why;
  const std::string bytes = file_text(kept);
  const std::vector<uint8_t> file(bytes.begin(), bytes.end());
  CHECK_MSG(shooters_edge::client::q3_demo_facts(file, facts, why), why);
  CHECK(facts.map == "hall" && facts.snapshots > 30);
  ge::test::clear_dir(root);
}

TEST(a_player_walks_to_a_place_and_gives_up_what_he_cannot_reach) {
  const fs::path root = folder();
  ScriptRun<Q3PlayGame> run;
  play(run, root,
       "0 1 join\n"
       "1.5 1 to 300 192\n"
       "6 1 to 9000 192\n",
       13);
  CHECK_MSG(told(run, 1, "is there"), transcript(run.facts));
  CHECK_MSG(told(run, 1, "gets no nearer"), transcript(run.facts));
  ge::test::clear_dir(root);
}

TEST(a_bad_line_is_ridden_out_and_told_at_the_end) {
  const fs::path root = folder();
  ScriptRun<Q3PlayGame> run;
  play(run, root,
       "0 1 join\n"
       "3 1 go 0.5 0\n"
       "3 1 turn 360\n"
       "4 1 server say one\n"
       "5 1 server say two\n",
       9, "loss=0.1,late=40,jitter=10,swap=0.05,twice=0.05");
  const std::string all = transcript(run.facts);
  CHECK_MSG(told(run, 1, "told: Player1: one") && told(run, 1, "told: Player1: two"), all);
  const PlayTotals& t = run.players[0].totals;
  CHECK_MSG(t.line_lost > 0 && t.line_twice > 0 && t.walked > 60, all);
  CHECK_MSG(told(run, 1, "the line lost "), all);
  ge::test::clear_dir(root);
}
