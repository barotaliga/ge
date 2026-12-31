// LAB `se-q3-fill`: QUAKE III ARENA'S `bot_minplayers` FILLING THE WINDOW'S ROOM. The rules are
// set to want `--most` players for the first part of the run, then `--fewer`; every ten seconds
// they ask the room for a bot more or a bot fewer, picked from the roster (the pack's bots.txt with
// `--pack`, else a roster of the lab's own), at `g_spSkill`. The chart is the bots seated over time
// against the setting; the table every bot that joined or left and when.
//
// ge:summary Lab: Quake III Arena's bot_minplayers filling the window's room over time
// ge:keywords lab q3 bots bot_minplayers fill-server min-players room se-q3-fill
// ge:skill bots shooter labs
// ge:test tests/shooters_edge_q3_bots_test.cpp
#include <string>
#include <string_view>
#include <vector>

#include "bot/runs/pilot_run.hpp"
#include "core/num_text.hpp"
#include "lab/chart.hpp"
#include "lab/lab.hpp"
#include "shooters_edge/bots/bot_seats.hpp"
#include "shooters_edge/client/listen/lobby_room.hpp"
#include "shooters_edge/games/q3/labs/q3_lab_bots.hpp"
#include "shooters_edge/games/q3/labs/q3_lab_maps.hpp"
#include "shooters_edge/games/q3/server/q3_server.hpp"

namespace {

namespace gl = ge::lab;
namespace sh = ge::shooter;
namespace sv = shooters_edge::server;
namespace bt = shooters_edge::bots;
namespace cl = shooters_edge::client;
namespace lb = shooters_edge::labs;

// The lab's own roster, for a run with no pack.
constexpr std::string_view kRoster = R"(
{ name Rook  funname "Rook"  aifile bots/rook_c.c }
{ name Gull  aifile bots/gull_c.c }
{ name Wren  aifile bots/wren_c.c }
{ name Kite  aifile bots/kite_c.c }
{ name Tern  aifile bots/tern_c.c }
)";

std::string fixed(double v, int places) { return ge::core::num::to_fixed(v, places); }

void run(gl::Lab& lab) {
  sv::MapSpec spec;
  if (!lb::match_map(lab, spec)) return;
  sv::Q3ServerOptions opt;
  opt.clients_take_view = true;
  if (!lab.arg("pack").empty()) {
    opt.read = lb::pack_reader(lab.arg("pack"));
  } else {
    opt.read = [](std::string_view path, std::string& bytes) {
      if (path != "scripts/bots.txt") return false;
      bytes = kRoster;
      return true;
    };
  }
  sv::RulesRunner r = sv::q3_runner(sv::make_q3_server(opt));
  std::string error;
  if (!r.start(spec, error)) {
    lab.fail("Quake III Arena's rules did not start " + spec.name + ": " + error,
             "Read the reason above. Skill: shooter.");
    return;
  }
  const int most = static_cast<int>(lab.arg_num("most"));
  const int fewer = static_cast<int>(lab.arg_num("fewer"));
  const double seconds = lab.arg_num("seconds");
  const double turn_at = seconds * 0.55;
  r.console("bot_minplayers " + std::to_string(most));
  cl::Room room;
  lb::lab_stand_in(room.seats);  // the hall has no bot files
  room.lobby.phase = sv::LobbyPhase::match;
  room.map = &spec;

  gl::LineChart ch;
  ch.frame = {"Bots seated against bot_minplayers on " + spec.name,
              "bot_minplayers " + std::to_string(most) + ", then " + std::to_string(fewer) +
                  " at " + fixed(turn_at, 0) + " s",
              "t (s)", "players"};
  ch.spikes = false;
  gl::Trace seated{"bots seated", {}, {}}, wanted{"bot_minplayers", {}, {}};
  gl::LabTable table{"Bots joining and leaving on " + spec.name, {"t (s)", "bot", "what"}, {}};
  std::string seat_names[sh::kMaxClients];
  bool turned = false;
  int peak = 0, joins = 0, leaves = 0;
  const int frames = static_cast<int>(seconds * 1000 / bt::kPilotMsec);
  for (int f = 0; f <= frames; f++) {
    const double t = f * bt::kPilotMsec / 1000.0;
    if (!turned && t >= turn_at) {
      turned = true;
      r.console("bot_minplayers " + std::to_string(fewer));
      ch.marks.push_back({t, "set to " + std::to_string(fewer)});
    }
    std::vector<sh::Packet> packets;
    cl::room_packets(room, r, bt::kPilotMsec, packets);
    r.frame(packets.data(), static_cast<int>(packets.size()));
    for (int i = 1; i < sh::kMaxClients; i++) {
      const auto& b = room.seats.bots[static_cast<size_t>(i)];
      const std::string now = b ? b->name : std::string();
      if (now == seat_names[i]) continue;
      if (!seat_names[i].empty())
        table.rows.push_back({fixed(t, 1), seat_names[i], "left"}), leaves++;
      if (!now.empty()) table.rows.push_back({fixed(t, 1), now, "joined"}), joins++;
      seat_names[i] = now;
    }
    if (f % (500 / bt::kPilotMsec) == 0) {
      const int n = bt::bot_seats_count(room.seats);
      peak = std::max(peak, n);
      seated.x.push_back(t);
      seated.y.push_back(n);
      wanted.x.push_back(t);
      wanted.y.push_back(turned ? fewer : most);
    }
  }
  const int last = bt::bot_seats_count(room.seats);
  ch.traces = {wanted, seated};
  lab.table(table);
  lab.metric("bots.peak", peak, "bots");
  lab.metric("bots.last", last, "bots");
  lab.metric("bots.joined", joins, "bots");
  lab.metric("bots.left", leaves, "bots");
  for (const std::string& line : room.lobby.said)
    if (line.find("could not join") != std::string::npos)
      lab.fail(line,
               "Read q3_bot_wish (games/q3/server/q3_bot_fill.cpp) and the roster. Skill: bots.");
  lab.shot({"fill",
            "BOTS SEATED AGAINST BOT_MINPLAYERS",
            "The bots seated every half second against the setting: a bot joins every ten seconds "
            "until the count is reached, and leaves one a count at a time once it is set lower.",
            "the seated line stepping up to the setting ten seconds a step, then down to the new "
            "one",
            {{"peak", std::to_string(peak)}, {"last", std::to_string(last)}}},
           gl::to_picture(gl::line_chart(ch).plot));
  if (peak != most)
    lab.fail("the bots peaked at " + std::to_string(peak) + ", not " + std::to_string(most),
             "Read q3_bot_wish (games/q3/server/q3_bot_fill.cpp) and take_wish "
             "(client/listen/lobby_room.cpp). Skill: bots.");
  if (last != fewer)
    lab.fail("the run ended with " + std::to_string(last) + " bots, not " + std::to_string(fewer),
             "Give the run time to let the bots go: ten seconds a bot. Skill: bots.");
}

const gl::LabSpec kSpec{
    "se-q3-fill",
    gl::LabKind::drive,
    "game:shooters_edge",
    "Quake III Arena's bot_minplayers filling the window's room",
    "bots",
    "Do bots join every ten seconds until bot_minplayers is reached, and leave when it is set "
    "lower?",
    {{"seconds", "90", "seconds of the run"},
     {"most", "4", "bot_minplayers for the first 55% of the run"},
     {"fewer", "2", "bot_minplayers after"},
     {"pack", "", "a pack of the game's (pak0.pk3): its map --map and its roster (none: the hall)"},
     {"map", "q3dm17", "the map played with --pack"}},
    "--seconds=80",
    run,
};
GE_LAB(kSpec);

}  // namespace
