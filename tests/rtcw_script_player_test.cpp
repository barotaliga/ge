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
#include <initializer_list>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "bsp/map.hpp"
#include "bsp/write.hpp"
#include "check.hpp"
#include "net/sim_network.hpp"
#include "server/server.hpp"
#include "shooters_edge/games/rtcw/labs/rtcw_play_game.hpp"
#include "shooters_edge/games/rtcw/net/rtcw_dedicated.hpp"
#include "shooters_edge/games/rtcw/net/rtcw_match_dedicated.hpp"
#include "temp_dir.hpp"

namespace {

namespace br = ge::bsp;
namespace fs = std::filesystem;
namespace gn = ge::net;
namespace cn = shooters_edge::net;
namespace gs = ge::server;
namespace lb = shooters_edge::labs;

// A bare floor, each side's places 200 units from its middle.
std::vector<uint8_t> floor_map() {
  br::BrushWorld world;
  const float lo[3] = {-512, -512, -16}, hi[3] = {512, 512, 0};
  world.models.push_back({br::box_brush(lo, hi)});
  const auto put = [&world](const char* what, const char* where) {
    world.entities.push_back({{{"classname", what}, {"origin", where}}});
  };
  put("team_CTF_redplayer", "-200 0 24");
  put("team_CTF_redspawn", "-200 0 24");
  put("team_CTF_blueplayer", "200 0 24");
  put("team_CTF_bluespawn", "200 0 24");
  world.entities.push_back({{{"classname", "script_multiplayer"}, {"scriptname", "game_manager"}}});
  std::vector<uint8_t> bytes;
  std::string why;
  CHECK_MSG(br::write_brush_world(world, &bytes, &why, br::Family::v46), why);
  return bytes;
}

// A match on that floor whose waves come every second, and the script's players on it.
class Evening {
 public:
  explicit Evening(std::string_view line = {}) : map_(floor_map()) {
    ge::test::clear_dir(root_);
    fs::create_directories(root_ / "main" / "maps");
    std::ofstream file(root_ / "main" / "maps" / "mp_hall.bsp", std::ios::binary);
    file.write(reinterpret_cast<const char*>(map_.data()), std::streamsize(map_.size()));
    file.close();

    gs::ServerConfig c;
    c.root = root_.string();
    c.map = "mp_hall";
    c.maxclients = 4;
    c.rules = {{"sv_protocol", "classic"},
               {"g_warmup", "0"},
               {"g_redlimbotime", "1000"},
               {"g_bluelimbotime", "1000"}};
    gn::open_sim_transport(port_, wire_, kServed);
    std::string why;
    CHECK_MSG(gs::server_open(server_, cn::rtcw_match_game(), c, &port_, nullptr, why), why);

    asked_.server = kServed;
    asked_.worse = !line.empty();
    CHECK_MSG(lb::bad_line_words(line, asked_.line, why), why);
    asked_.open = [this](int player, gn::Transport& own) {
      return gn::open_sim_transport(own, wire_, gn::sim_address(uint32_t(player), kPort));
    };
  }
  Evening(const Evening&) = delete;
  Evening& operator=(const Evening&) = delete;
  ~Evening() { ge::test::clear_dir(root_); }

  void goes(std::string_view script, double until_s) {
    std::string why;
    std::vector<lb::PlayLine> lines;
    CHECK_MSG(lb::read_play_script(script, lines, why), why);
    run_.maps.files = [this](std::string_view path, std::string& bytes) {
      if (path != "maps/mp_hall.bsp") return false;
      bytes.assign(map_.begin(), map_.end());
      return true;
    };
    lb::play_begin(run_, std::move(asked_), std::move(lines));
    while (double(server_.now_us) * 1e-6 < until_s) {
      const double at = double(server_.now_us) * 1e-6;
      gs::server_frame(server_);
      gn::sim_advance(wire_, server_.now_us);
      lb::play_step(run_, at);
    }
    lb::play_end(run_);
  }

  // All that `player` was told and did, a line each.
  std::string story(int player) const {
    std::string all;
    for (const lb::PlayFact& f : run_.facts)
      if (f.player == player) all += f.text + "\n";
    return all;
  }
  const lb::PlayTotals& totals(size_t player) const { return run_.players[player - 1].totals; }

 private:
  static constexpr uint16_t kPort = cn::kPortRtcw;
  const gn::Address kServed = gn::sim_address(0, kPort);
  const fs::path root_ = fs::temp_directory_path() / "ge_rtcw_script_player";
  std::vector<uint8_t> map_;
  gn::SimNetwork wire_ = gn::make_sim_network(1, {});
  gn::Transport port_;
  gs::Server server_;
  lb::PlayOptions asked_;
  lb::ScriptRun<lb::RtcwPlayGame> run_;
};

void tells(const std::string& story, std::initializer_list<std::string_view> all) {
  for (const std::string_view one : all)
    CHECK_MSG(story.find(one) != std::string::npos, std::string(one) + " is not in\n" + story);
}

}  // namespace

TEST(a_soldier_and_a_medic_meet_on_our_server) {
  Evening match;
  match.goes(R"(
0    1 join
0.5  2 setup name Second
0.5  2 join
2    1 server team r 0 3 0 0   # the Axis, a soldier, the MP40
2    2 server team b 1 8 0 0   # the Allies, a medic, the Thompson
5    1 face 2
5.1  1 sight
5.1  2 server say hello there
5.5  1 fire 0.5
7    1 look 0 90
7    1 go 1 0
7.5  1 go 0 0
8    1 to -200 0
9.5  1 server kill
10.5 2 vanish
12   1 leave
)",
             13);
  tells(match.story(1),
        {"plays mp_hall as client 0", "is watching", "told: Second joined the Allied team.",
         "is alive, health 100, weapon 3 with 32, Axis soldier, score 0", "Second: hello there",
         "sees client 1 at ", "is there", "waiting for the next wave, Axis soldier, score -"});
  tells(match.story(2), {"Allied medic", "vanishes"});
  const lb::PlayTotals& t = match.totals(1);
  CHECK_MSG(t.walked > 60 && t.thrown == 0, match.story(1));
  CHECK_MSG(t.answers > 100 && t.misses <= 3, match.story(1));
}

TEST(a_bad_line_loses_nothing_of_what_a_player_is_told) {
  Evening match("loss=0.1,late=40,jitter=10,swap=0.05,twice=0.05");
  match.goes(R"(
0 1 join
2 1 server team r 0 3 0 0
5 1 go 0.5 0
5 1 turn 360
6 1 server say one
7 1 server say two
)",
             10);
  tells(match.story(1), {": one\n", ": two\n", "the line lost "});
  CHECK_MSG(match.totals(1).walked > 60, match.story(1));
}
