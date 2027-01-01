// games/shooters_edge/client/hud/corners: what the poor connection's sign (`scr_netgraph 2`) is
// told of a joined game. A silent server is named, unless the game itself stands; another level or
// no server begins afresh. A QuakeWorld server that holds packets back for the rate is a full
// link and no loss; with the rate free and a good line nothing is said.
//
// ge:summary Test: the poor connection's sign over a joined game, and a full QuakeWorld link
// ge:keywords test connection-warning poor-connection net-sign scr_netgraph choke connection-watch
// ge:skill net ui testing

#include <cstdio>
#include <string>

#include "check.hpp"
#include "hud/net_graph.hpp"
#include "hud/net_sign.hpp"
#include "shooters_edge/client/hud/corners.hpp"
#include "shooters_edge/games/q1/net/qw_trial.hpp"

namespace {

namespace gh = ge::hud;
namespace cl = shooters_edge::client;

constexpr double kFrameS = 0.02;

// A good line for `seconds`: a packet and a drawn frame every 1/50 s.
void play(cl::ConnectionWatch& c, gh::NetHistory& h, int level, double seconds) {
  for (int i = 0; i < static_cast<int>(seconds / kFrameS); i++) {
    gh::net_arrived(h, 40);
    c.follow(&h, level, false, kFrameS);
  }
}

// Just over three seconds of nothing.
void silence(cl::ConnectionWatch& c, const gh::NetHistory& h, int level, bool standing) {
  for (int i = 0; i < 160; i++) c.follow(&h, level, standing, kFrameS);
}

TEST(a_silent_server_is_named_and_a_game_that_stands_is_not) {
  cl::ConnectionWatch c;
  gh::NetHistory h;
  play(c, h, 1, 6);
  CHECK(gh::net_sign_words(c.watch).empty());
  silence(c, h, 1, true);  // the menu over the game: its server stands
  CHECK(gh::net_sign_words(c.watch).empty());
  play(c, h, 1, 1);
  silence(c, h, 1, false);
  CHECK(c.watch.trouble == gh::NetTrouble::silent);
  CHECK_MSG(gh::net_sign_words(c.watch) == "NO ANSWER 3 S", gh::net_sign_words(c.watch));
  c.follow(&h, 2, false, 9);  // the next level, after its loading
  CHECK(c.watch.trouble == gh::NetTrouble::none);
  play(c, h, 2, 6);
  silence(c, h, 2, false);
  CHECK(c.watch.trouble == gh::NetTrouble::silent);
  c.follow(nullptr, 2, false, kFrameS);  // left
  CHECK(!c.watch.begun && c.watch.trouble == gh::NetTrouble::none);
}

int marks(const gh::NetHistory& h, gh::PacketMark what) {
  int n = 0;
  for (int i = 0; i < gh::kNetPackets; i++) n += gh::net_mark(h, i) == what ? 1 : 0;
  return n;
}

TEST(a_quakeworld_server_holding_packets_back_is_a_full_link_and_no_loss) {
  for (const bool native : {false, true}) {
    for (const int rate : {0, 1500}) {
      shooters_edge::net::TrialOptions o;
      o.clients = 2;
      o.seconds = 8;
      o.maxrate = rate;
      o.native = native;
      const auto r = shooters_edge::net::run_qw_trial(o);
      CHECK_MSG(r.ok, r.error);
      for (const auto& c : r.clients) {
        const int held = marks(c.net, gh::PacketMark::choked);
        const int lost = marks(c.net, gh::PacketMark::lost);
        const std::string said = c.name + " rate " + std::to_string(rate) +
                                 (native ? " native" : "") + ": held " + std::to_string(held) +
                                 ", lost " + std::to_string(lost);
        std::printf("%s\n", said.c_str());
        CHECK_MSG(rate == 0 ? held <= 3 : held >= 10, said);  // under, or past, the sign's 10%
        CHECK_MSG(lost == 0, said);
      }
    }
  }
}

// On a shaky line the moves bunch on their way up, and the server answers two with one packet: it
// says one was held back (up to a third of them), but the line is not full.
TEST(moves_that_bunch_on_a_shaky_line_are_no_full_link) {
  for (const char* line : {"wifi", "mobile", "bad"}) {
    shooters_edge::net::TrialOptions o;
    o.clients = 2;
    o.seconds = 12;
    o.preset = line;
    const auto r = shooters_edge::net::run_qw_trial(o);
    CHECK_MSG(r.ok, r.error);
    for (const auto& c : r.clients) {
      const int held = marks(c.net, gh::PacketMark::choked);
      CHECK_MSG(held <= 6, std::string(line) + ": held " + std::to_string(held));
    }
  }
}

}  // namespace
