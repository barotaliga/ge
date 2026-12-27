// The script player (labs/gen3_script_player.hpp) with Return to Castle Wolfenstein's words on our
// own server of a match, over the simulated network: two players join, take opposite sides, walk,
// talk, see each other, shoot and vanish as a script says; each is told what he should be, and the
// steps he foresees are the server's own, on a good line and on one made worse.
//
// ge:summary Tests of the script player on a Return to Castle Wolfenstein match: sides, walks,
// ge:summary told lines, foreseen steps, a bad line
// ge:keywords rtcw script-player play-script transcript foreseen bad-line vanish test
// ge:skill net labs
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

#include "brush/map.hpp"
#include "brush/write.hpp"
#include "check.hpp"
#include "net/sim_network.hpp"
#include "server/server.hpp"
#include "shooters_edge/rtcw/labs/rtcw_play_game.hpp"
#include "shooters_edge/rtcw/net/rtcw_dedicated.hpp"
#include "shooters_edge/rtcw/net/rtcw_match_dedicated.hpp"
#include "temp_dir.hpp"

using namespace shooters_edge::labs;  // NOLINT(google-build-using-namespace)

namespace {

namespace br = ge::brush;
namespace fs = std::filesystem;
namespace gn = ge::net;
namespace net = shooters_edge::net;

using Run = ScriptRun<RtcwPlayGame>;

std::string file_text(const fs::path& path) {
  std::ifstream in(path, std::ios::binary);
  return {std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
}

// The game's folder with one map: a floor and the two sides' places, 400 units apart.
fs::path folder() {
  const fs::path root = fs::temp_directory_path() / "ge_rtcw_script_player";
  ge::test::clear_dir(root);
  br::BrushWorld world;
  world.models.resize(1);
  const float lo[3] = {-512, -512, -16}, hi[3] = {512, 512, 0};
  world.models[0].push_back(br::box_brush(lo, hi));
  for (const char* side : {"team_CTF_redplayer", "team_CTF_redspawn"})
    world.entities.push_back({{{"classname", side}, {"origin", "-200 0 24"}}});
  for (const char* side : {"team_CTF_blueplayer", "team_CTF_bluespawn"})
    world.entities.push_back({{{"classname", side}, {"origin", "200 0 24"}}});
  world.entities.push_back({{{"classname", "script_multiplayer"}, {"scriptname", "game_manager"}}});
  std::vector<uint8_t> bytes;
  std::string why;
  CHECK_MSG(br::write_brush_world(world, &bytes, &why, br::Family::v46), why);
  fs::create_directories(root / "main" / "maps");
  std::ofstream(root / "main" / "maps" / "mp_hall.bsp", std::ios::binary)
      .write(reinterpret_cast<const char*>(bytes.data()), std::streamsize(bytes.size()));
  return root;
}

// `script` played for `seconds` on our dedicated server; the run as it ended.
void play(Run& run, const fs::path& root, std::string_view script, double seconds,
          std::string_view line = "") {
  gn::SimNetwork net = gn::make_sim_network(1, {});
  gn::Transport port;
  const gn::Address at = gn::sim_address(0, net::kPortRtcw);
  gn::open_sim_transport(port, net, at);
  ge::server::ServerConfig c;
  c.root = root.string();
  c.map = "mp_hall";
  c.maxclients = 4;
  c.rules["sv_protocol"] = "classic";
  c.rules["g_warmup"] = "0";
  c.rules["g_redlimbotime"] = c.rules["g_bluelimbotime"] = "1000";
  ge::server::Server server;
  std::string error;
  CHECK_MSG(ge::server::server_open(server, net::rtcw_match_game(), c, &port, nullptr, error),
            error);
  PlayOptions options;
  options.server = at;
  options.open = [&net](int n, gn::Transport& t) {
    return gn::open_sim_transport(t, net, gn::sim_address(uint32_t(n), net::kPortRtcw));
  };
  CHECK_MSG(bad_line_words(line, options.line, error), error);
  options.worse = !line.empty();
  std::vector<PlayLine> lines;
  CHECK_MSG(read_play_script(script, lines, error), error);
  run.maps.files = [&root](std::string_view path, std::string& bytes) {
    bytes = file_text(root / "main" / path);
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

bool told(const Run& run, int player, std::string_view text) {
  for (const PlayFact& f : run.facts)
    if (f.player == player && f.text.find(text) != std::string::npos) return true;
  return false;
}

}  // namespace

TEST(a_script_plays_both_sides_of_a_match_and_keeps_what_each_was_told) {
  const fs::path root = folder();
  Run run;
  play(run, root,
       "0 1 join\n"
       "0.5 2 setup name Second\n"
       "0.5 2 join\n"
       "2 1 server team r 0 3 0 0\n"  // the Axis, a soldier, the MP40
       "2 2 server team b 1 8 0 0\n"  // the Allies, a medic, the Thompson
       "5 1 face 2\n"
       "5.1 1 sight\n"
       "5.1 2 server say hello there\n"
       "5.5 1 fire 0.5\n"
       "7 1 look 0 90\n"
       "7 1 go 1 0\n"
       "7.5 1 go 0 0\n"
       "8 1 to -200 0\n"
       "9 1 server kill\n"
       "10 2 vanish\n"
       "11 1 leave\n",
       12);
  const std::string all = transcript(run.facts);
  CHECK_MSG(told(run, 1, "plays mp_hall as client 0"), all);
  CHECK_MSG(told(run, 1, "is watching"), all);
  CHECK_MSG(told(run, 1, "Axis soldier"), all);
  CHECK_MSG(told(run, 2, "Allied medic"), all);
  CHECK_MSG(told(run, 1, "hello there"), all);
  CHECK_MSG(told(run, 1, "sees client 1 at "), all);
  CHECK_MSG(told(run, 1, "is there"), all);
  CHECK_MSG(told(run, 1, "waiting for the next wave, Axis soldier, score -"), all);
  CHECK_MSG(told(run, 1, "told: Second joined the Allied team."), all);
  CHECK_MSG(told(run, 2, "vanishes"), all);
  const PlayTotals& first = run.players[0].totals;
  CHECK_MSG(first.walked > 60, all);
  CHECK_MSG(first.answers > 100 && first.misses <= 3, all);
  CHECK(first.thrown == 0);
  ge::test::clear_dir(root);
}

TEST(a_match_is_played_on_over_a_bad_line) {
  const fs::path root = folder();
  Run run;
  play(run, root,
       "0 1 join\n"
       "2 1 server team r 0 3 0 0\n"
       "5 1 go 0.5 0\n"
       "5 1 turn 360\n"
       "6 1 server say one\n"
       "7 1 server say two\n",
       10, "loss=0.1,late=40,jitter=10,swap=0.05,twice=0.05");
  const std::string all = transcript(run.facts);
  CHECK_MSG(told(run, 1, ": one") && told(run, 1, ": two"), all);
  const PlayTotals& t = run.players[0].totals;
  CHECK_MSG(t.line_lost > 0 && t.line_twice > 0 && t.walked > 60, all);
  ge::test::clear_dir(root);
}
