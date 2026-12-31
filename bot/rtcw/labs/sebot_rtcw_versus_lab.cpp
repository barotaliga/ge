// LAB `sebot-rtcw-versus`: STANDALONE BOTS AGAINST THE GAME'S OWN, in a match for a map's
// objectives. Our dedicated server plays `--map` out of `--root` on a simulated network; the
// server seats its own bots on one side (`--own`, at `--ownskill`), and as many standalone bots as
// `--sebots` says join the other (`--side`) as network clients, each over a link of `--ping` ms
// there and back. The clock is stepped as fast as the machine allows.
//
// What it tells: each side's score over the time, every player's at the end, the objectives blown
// up and the rounds that ended, and what the standalone bots did for theirs (which jobs they took
// up, dynamite armed). A map's attackers are the side to watch: `--side=allies` on mp_beach.
//
// ge:summary Lab: standalone bots against Return to Castle Wolfenstein's own bots, on our server
// ge:keywords lab sebot rtcw versus match objectives dynamite addbot ping sebot-rtcw-versus
// ge:skill bots labs
// ge:test tests/rtcw_sebot_test.cpp
#include <algorithm>
#include <array>
#include <cstdint>
#include <set>
#include <string>
#include <vector>

#include "bot/rtcw/squad_rtcw.hpp"
#include "bot/squad/team.hpp"
#include "bot/squad/tick_meter.hpp"
#include "core/num_text.hpp"
#include "gen3/text.hpp"
#include "lab/chart.hpp"
#include "lab/lab.hpp"
#include "net/sim_network.hpp"
#include "server/server.hpp"
#include "shooters_edge/games/rtcw/net/rtcw_match_dedicated.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_game_rules.hpp"

namespace {

namespace cn = shooters_edge::net;
namespace gl = ge::lab;
namespace gn = ge::net;
namespace gs = ge::server;
namespace sv = shooters_edge::server;

constexpr uint16_t kPort = 27960;
constexpr const char* kPlayers[] = {"Fritz", "Hans", "Otto",  "Karl", "Emil", "Kurt",
                                    "Willi", "Paul", "Ernst", "Hugo", "Max",  "Jan"};

// What the match came to, read off the server's rules after each step.
struct Tally {
  std::array<int32_t, 3> score{};  // by side
  std::set<std::string> blown;
  int rounds = 0;
  bool ended = false;

  void read(const sv::RtcwGameRules& r) {
    score = {};
    for (size_t slot = 0; slot < r.seats.size(); ++slot)
      if (const int32_t side = r.seats[slot].team;
          r.seats[slot].state != sv::RtcwSeatState::kEmpty && side >= 1 && side <= 2)
        score[size_t(side)] += r.game.clients[slot].persistant[sv::kRtcwKeptScore];
    for (const sv::RtcwGround& g : r.match.grounds)
      if (g.gone) blown.insert(g.name);
    if (r.match.round.ended && !ended) ++rounds;
    ended = r.match.round.ended;
  }
};

void run(gl::Lab& lab) {
  if (lab.arg("root").empty()) {
    lab.fail("no --root: the match is played on the game's own maps",
             "Give the folder that holds the game's `main` with its packs.");
    return;
  }
  const bool allies = lab.arg("side") != "axis";
  gs::ServerConfig c;
  c.root = lab.arg("root");
  c.map = lab.arg("map");
  c.maxclients = int(lab.arg_num("slots"));
  c.rules["sv_protocol"] = "classic";
  c.rules["g_warmup"] = "0";
  gn::SimNetwork net = gn::make_sim_network(1, {});
  gn::Transport port;
  gn::open_sim_transport(port, net, gn::sim_address(0, kPort));
  cn::TickMeter meter;
  gs::Server server;
  std::string error;
  if (!gs::server_open(server, cn::rtcw_match_game(), c, &port, nullptr, error)) {
    lab.fail("the server did not open " + c.map + ": " + error, "Read the reason. Skill: net.");
    return;
  }
  if (const cn::RtcwMpServe& serve = cn::rtcw_match_serve(server.state); !serve.running) {
    lab.fail("the server plays nothing on " + c.map + ": " + serve.fault,
             "Read games/shooters_edge/games/rtcw/net/rtcw_match_dedicated.cpp's start_map. Skill: "
             "net.");
    return;
  }
  const auto rules = [&]() -> const sv::RtcwGameRules& {
    return cn::rtcw_match_serve(server.state).rules;
  };
  for (int k = 0; k < std::min(int(lab.arg_num("own")), int(std::size(kPlayers))); ++k)
    cn::rtcw_match_game().console(server.state, std::string("addbot ") + kPlayers[k] + " " +
                                                    lab.arg("ownskill") +
                                                    (allies ? " axis" : " allies"));

  cn::BotTeamConfig bc;
  bc.game = &cn::squad_rtcw();
  bc.bots = int(lab.arg_num("sebots"));
  bc.team = allies ? "allies" : "axis";
  bc.skills = {lab.arg("skill")};
  bc.basedir = c.root;
  bc.seed = uint32_t(lab.arg_num("seed"));
  bc.address = gn::sim_address(0, kPort);
  gn::LinkConditions way;
  way.latency_ms = lab.arg_num("ping") / 2;
  bc.open = [&net, way](gn::Transport& t, int k, std::string&) {
    const auto node = uint32_t(k + 1);
    gn::open_sim_transport(t, net, gn::sim_address(node, kPort + 1));
    gn::sim_set_link(net, node, 0, way);
    gn::sim_set_link(net, 0, node, way);
    return true;
  };
  cn::BotTeam team;
  if (!cn::bot_team_start(team, bc, error)) {
    lab.fail("the bots did not start: " + error, "Read bot/squad/team.cpp. Skill: bots.");
    return;
  }

  Tally tally;
  const size_t us = allies ? 2 : 1, them = 3 - us;
  gl::Trace ours{"standalone bots", {}, {}}, theirs{"the game's own bots", {}, {}};
  const double minutes = lab.arg_num("minutes"), told_every_s = lab.arg_num("told");
  const int64_t from_us = server.now_us;
  double told_s = 0;
  std::vector<std::string> doing(team.seats.size());
  for (int step = 0;; ++step) {
    const double t = double(server.now_us - from_us) * 1e-6;
    if (t > minutes * 60) break;
    gn::sim_advance(net, server.now_us);
    cn::bot_team_tick(team, server.now_us);
    cn::tick(meter, server);
    tally.read(rules());
    constexpr int kEach = 200;
    if (step % kEach == 0) {
      ours.x.push_back(t), ours.y.push_back(tally.score[us]);
      theirs.x.push_back(t), theirs.y.push_back(tally.score[them]);
    }
    if (told_every_s <= 0 || t < told_s) continue;
    told_s = t + told_every_s;
    for (size_t k = 0; k < team.seats.size(); ++k) {
      const cn::RtcwBotSeat* s = cn::rtcw_seat_of(*team.seats[k]->c);
      const int32_t* st = s->me.stats;
      std::string feet;
      if (const auto& f = team.seats[k]->fighter) {
        const ge::shooterbots::Pilot& p = f->bot.pilot.pilot;
        feet = std::string("  feet ") + ge::shooterbots::pilot_mode_name(p.mode) + ", " + p.because;
      }
      lab.note(ge::core::num::to_fixed(t, 1) + " s  " + std::to_string(k) + "  class " +
               std::to_string(st[ge::classic::kRtcwStatPlayerClass]) + "  health " +
               std::to_string(st[0]) + "  at " + std::to_string(int(s->me.origin[0])) + " " +
               std::to_string(int(s->me.origin[1])) + " " + std::to_string(int(s->me.origin[2])) +
               "  gun " + std::to_string(s->me.weapon) + "  " +
               cn::rtcw_job_name(s->work.job.kind) + " " + std::to_string(s->work.job.thing) +
               " at " + std::to_string(int(s->work.job.at.x)) + " " +
               std::to_string(int(s->work.job.at.y)) + " " + std::to_string(int(s->work.job.at.z)) +
               feet);
    }
  }

  gl::LabTable players{
      "Every player's score on " + c.map, {"player", "side", "whose", "score"}, {}};
  int joined = 0;
  const sv::RtcwGameRules& r = rules();
  const auto own = cn::rtcw_match_serve(server.state).host.end.bots;
  for (size_t slot = 0; slot < r.seats.size(); ++slot) {
    if (r.seats[slot].state == sv::RtcwSeatState::kEmpty) continue;
    const bool games = ((own >> slot) & 1u) != 0;
    if (!games && size_t(r.seats[slot].team) == us) ++joined;
    players.rows.push_back(
        {ge::gen3::clean_text(r.seats[slot].name),
         r.seats[slot].team == 1 ? "Axis" : (r.seats[slot].team == 2 ? "Allies" : "watching"),
         games ? "the game's" : "standalone",
         std::to_string(r.game.clients[slot].persistant[sv::kRtcwKeptScore])});
  }
  lab.table(players);

  gl::LabTable jobs{"What each standalone bot took up", {"bot"}, {}};
  for (int j = 1; j < cn::kRtcwJobKinds; ++j)
    jobs.columns.emplace_back(cn::rtcw_job_name(cn::RtcwJobKind(j)));
  int armed = 0;
  for (const auto& seat : team.seats) {
    const cn::RtcwWork& w = cn::rtcw_seat_of(*seat->c)->work;
    armed += w.armed;
    std::vector<std::string> row{seat->name};
    for (int j = 1; j < cn::kRtcwJobKinds; ++j)
      row.push_back(std::to_string(w.taken_up[size_t(j)]));
    jobs.rows.push_back(row);
  }
  lab.table(jobs);

  lab.metric("standalone.score", tally.score[us], "points");
  lab.metric("own.score", tally.score[them], "points");
  lab.metric("dynamite.armed", armed, "charges");
  lab.metric("objectives.blown", double(tally.blown.size()), "objectives");
  lab.metric("rounds.ended", tally.rounds, "rounds");
  for (const std::string& name : tally.blown) lab.note("blown up: " + name);
  if (told_every_s > 0)
    for (const std::string& line : team.log) lab.note(line);
  lab.note(cn::bot_team_report(team));
  cn::tick_report(meter, lab);
  gl::LineChart chart;
  chart.frame = {"Score on " + c.map,
                 std::to_string(bc.bots) + " standalone bots (" + bc.skills[0] + ", ping " +
                     lab.arg("ping") + " ms) against " + lab.arg("own") + " of the game's own",
                 "t (s)", "points"};
  chart.spikes = false;
  chart.traces = {ours, theirs};
  lab.shot({"score",
            "STANDALONE BOTS AGAINST WOLFENSTEIN'S OWN",
            "Each side's score over a match for the map's objectives on our server.",
            "two lines; the higher one has done more",
            {{"standalone", std::to_string(tally.score[us])},
             {"own", std::to_string(tally.score[them])}}},
           gl::to_picture(gl::line_chart(chart).plot));
  if (joined < bc.bots)
    lab.fail(std::to_string(joined) + " of " + std::to_string(bc.bots) +
                 " standalone bots were on their side at the end",
             "Read the team's report above and bot/rtcw/squad_rtcw.cpp's ask_side. Skill: bots.");
  if (!cn::bot_team_stop(team, error)) lab.note("the bots' stop: " + error);
}

const gl::LabSpec kSpec{
    "sebot-rtcw-versus",
    gl::LabKind::drive,
    "game:shooters_edge",
    "standalone bots against Return to Castle Wolfenstein's own bots on our server",
    "bots",
    "Do the standalone bots play a match for its objectives, and how do they do against the "
    "game's own bots?",
    {{"minutes", "10", "minutes of the match (game time; the run is faster)"},
     {"sebots", "4", "standalone bots joining"},
     {"side", "allies", "their side: axis or allies"},
     {"skill", "expert", "their skill: novice, average, expert, perfect"},
     {"own", "4", "the game's own bots, on the other side"},
     {"ownskill", "3", "their skill, 1 to 5"},
     {"ping", "40", "each standalone bot's round trip to the server, ms"},
     {"told", "0", "every so many seconds, a note of where each bot is, its job and its feet"},
     {"slots", "16", "the server's places"},
     {"seed", "1", "the standalone bots' seed"},
     {"root", "", "a folder that holds the game's main with its packs"},
     {"map", "mp_beach", "the map played"}},
    "off",  // it needs the game's own maps; tests/rtcw_sebot_test.cpp plays a small one
    run,
};
GE_LAB(kSpec);

}  // namespace
