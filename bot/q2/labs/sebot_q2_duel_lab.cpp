// LAB `sebot-q2-duel`: TWO SEBOTS IN A QUAKE II DUEL. Our Quake II server is opened on a simulated
// network on `--root`'s game folder and `--map`, and two squads of sebots join it as network
// clients (`--size` each, every player for himself), each over its own link of `--ping` ms there
// and back, with its own features (`--features-a`, `--features-b`) over its skill's. The clock is
// stepped as fast as the machine allows, so a ten-minute match takes far less. The chart is each
// side's frags over the match; the metrics each side's frags, so a behaviour's switch can be swept
// over seeds and maps head to head (one side with it, the other without).
//
// ge:summary Lab: two sebots in a Quake II duel on our server, headless and faster than real
// ge:summary time, each side with its own features
// ge:keywords lab sebot q2 duel versus head-to-head features frags ping sebot-q2-duel
// ge:skill bots labs
// ge:test tests/bot_q2_squad_test.cpp
#include <filesystem>
#include <string>
#include <vector>

#include "bot/q2/squad_q2.hpp"
#include "bot/squad/last_steps.hpp"
#include "bot/squad/team.hpp"
#include "bot/squad/tick_meter.hpp"
#include "core/num_text.hpp"
#include "lab/chart.hpp"
#include "lab/lab.hpp"
#include "net/sim_network.hpp"
#include "server/server.hpp"
#include "shooters_edge/q2/net/q2_game.hpp"
#include "shooters_edge/q2/net/q2_net.hpp"

namespace {

namespace gl = ge::lab;
namespace gn = ge::net;
namespace gs = ge::server;
using namespace shooters_edge::net;

// A squad's frags: what each of its bots' clients was sent of its own score.
int frags_of(const BotTeam& t) {
  int n = 0;
  for (const auto& seat : t.seats)
    if (seat->c && seat->c->slot() >= 0) n += seat->c->frags(seat->c->slot());
  return n;
}

void run(gl::Lab& lab) {
  gs::ServerConfig c;
  c.root = lab.arg("root");
  c.map = lab.arg("map");
  c.maxclients = static_cast<int>(lab.arg_num("slots"));
  c.seed = static_cast<uint32_t>(lab.arg_num("seed"));
  c.created["fraglimit"] = "0";
  c.created["timelimit"] = "0";
  const double ping_ms = lab.arg_num("ping");
  gn::SimNetwork net = gn::make_sim_network(1, {});
  gn::Transport port;
  gn::open_sim_transport(port, net, gn::sim_address(0, kPortQ2));
  TickMeter meter;  // before the server, which says goodbye through its port as it closes
  gs::Server server;
  std::string error;
  if (!gs::server_open(server, q2_game(), c, &port, nullptr, error) || server.state == nullptr) {
    lab.fail("our Quake II server did not open " + c.map + ": " + error,
             "Read the reason above, and --root (a folder holding baseq2 with its packs). "
             "Skill: net.");
    return;
  }

  const int size = static_cast<int>(lab.arg_num("size"));
  BotTeam sides[2];
  const char* names[2] = {"a", "b"};
  for (int k = 0; k < 2; k++) {
    BotTeamConfig bc;
    bc.game = &squad_q2();
    bc.bots = size;
    bc.team = std::string("bots") + names[k];  // names no look: every player for himself
    bc.skills = {lab.arg("skill")};
    if (const std::string f = lab.arg(std::string("features-") + names[k]); !f.empty())
      bc.features = {f};
    bc.basedir = c.root;
    bc.seed = static_cast<uint32_t>(lab.arg_num("seed")) * 2u + static_cast<uint32_t>(k);
    bc.address = gn::sim_address(0, kPortQ2);
    bc.open = [&net, ping_ms, k, size](gn::Transport& t, int i, std::string&) {
      const uint32_t node = static_cast<uint32_t>(1 + k * size + i);
      gn::open_sim_transport(t, net, gn::sim_address(node, 27911));
      gn::LinkConditions half;
      half.latency_ms = ping_ms * 0.5;
      gn::sim_set_link(net, node, 0, half);
      gn::sim_set_link(net, 0, node, half);
      return true;
    };
    if (!bot_team_start(sides[k], bc, error)) {
      lab.fail("side " + std::string(names[k]) + "'s sebots did not start: " + error,
               "Read bot/squad/team.cpp. Skill: bots.");
      return;
    }
  }

  const double seconds = lab.arg_num("minutes") * 60;
  gl::LineChart ch;
  ch.frame = {"Frags on " + c.map,
              "two sides of " + std::to_string(size) + " sebot(s), ping " +
                  ge::core::num::to_fixed(ping_ms, 0) + " ms",
              "t (s)", "frags"};
  ch.spikes = false;
  gl::Trace a{"side a", {}, {}}, b{"side b", {}, {}};
  const bool deaths = lab.arg_num("deaths") != 0;
  std::vector<LastSteps> steps(static_cast<size_t>(2 * size));
  std::string told, places;
  if (lab.arg_num("wire") != 0) watch_wire(meter, port);
  const int64_t start_us = server.now_us;
  for (int step = 0;; step++) {
    const double t = double(server.now_us - start_us) * 1e-6;
    if (t > seconds) break;
    gn::sim_advance(net, server.now_us);
    for (BotTeam& s : sides) bot_team_tick(s, server.now_us);
    tick(meter, server);
    if (deaths && step % 5 == 0)
      for (size_t k = 0; k < 2; k++)
        for (size_t i = 0; i < sides[k].seats.size(); i++)
        {
          LastSteps& l = steps[k * static_cast<size_t>(size) + i];
          told += last_steps(l, *sides[k].seats[i], t);
          if (step % 100 == 0 && !l.rows.empty())
            places += (k == 0 ? "a " : "b ") + l.rows.back() + "\n";
        }
    if (step % 200 == 0) {
      a.x.push_back(t), a.y.push_back(frags_of(sides[0]));
      b.x.push_back(t), b.y.push_back(frags_of(sides[1]));
    }
  }
  const int fa = frags_of(sides[0]), fb = frags_of(sides[1]);
  lab.metric("a.frags", fa, "frags");
  lab.metric("b.frags", fb, "frags");
  lab.metric("a-b", fa - fb, "frags");
  for (BotTeam& s : sides) lab.note(bot_team_report(s));
  if (lab.arg_num("deaths") > 1)
    lab.attach("places.txt", std::vector<uint8_t>(places.begin(), places.end()),
               gl::Det::measured);
  if (deaths)
    lab.attach("deaths.txt", std::vector<uint8_t>(told.begin(), told.end()), gl::Det::measured);
  tick_report(meter, lab);
  ch.traces = {a, b};
  lab.shot({"frags",
            "TWO SEBOTS IN A QUAKE II DUEL",
            "Each side's frags over the match on our Quake II server, every sebot joined as a "
            "network client over a link of the ping set, each side with its own features.",
            "two lines rising; the higher one is the better side",
            {{"a", std::to_string(fa)}, {"b", std::to_string(fb)}}},
           gl::to_picture(gl::line_chart(ch).plot));
  for (BotTeam& s : sides)
    if (!bot_team_stop(s, error)) lab.note("the sebots' stop: " + error);
}

const gl::LabSpec kSpec{
    "sebot-q2-duel",
    gl::LabKind::drive,
    "game:shooters_edge",
    "two sebots in a Quake II duel on our server, each side with its own features",
    "bots",
    "How does a sebot behaviour change a Quake II duel, head to head over seeds and maps?",
    {{"minutes", "10", "minutes of the match (game time; the run is faster)"},
     {"size", "1", "sebots a side (more than one: every player for himself)"},
     {"skill", "expert", "the sebots' skill: novice, average, expert, perfect"},
     {"features-a", "", "side a's features over its skill's (\"-duelhunt,+hotcamp\")"},
     {"features-b", "", "side b's features over its skill's"},
     {"deaths", "0", "1: write deaths.txt, every bot's last seconds before each of its deaths; 2: and "
      "places.txt, where each bot is and what it does twice a second or so"},
     {"ping", "40", "each sebot's round trip to the server, ms"},
     {"wire", "0", "1: the report holds a hash of every datagram the server sent and heard"},
     {"slots", "8", "the server's player slots"},
     {"seed", "1", "the server's and the sebots' hands' seed"},
     {"root", "", "a folder holding the game's baseq2 with its packs"},
     {"map", "q2dm1", "the map played"}},
    "off",  // a test holds that sebots join and fight on Quake II (tests/bot_q2_squad_test.cpp)
    run,
};
GE_LAB(kSpec);

}  // namespace
