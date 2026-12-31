// QuakeWorld's record of the watched player in a multiview demo
// (games/q1/client/qw_demo_status.hpp): lives, kills and deaths counted, the block's lines, and the
// client row offering it.
//
// ge:summary Tests QuakeWorld's watched-player record in a multiview demo and its client row
// ge:keywords demo_status qw_demo_record demo_record_for lives kills deaths lines
// ge:skill testing shooter
#include <memory>
#include <string>
#include <vector>

#include "check.hpp"
#include "console/console.hpp"
#include "shooters_edge/client/chat/team_chat.hpp"
#include "shooters_edge/client/demos/demo_record.hpp"
#include "shooters_edge/games/q1/client/q1_demo_write.hpp"
#include "shooters_edge/games/q1/client/qw_demo_status.hpp"

namespace cl = shooters_edge::client;

TEST(demo_status_counts_the_watched_player_s_lives_kills_and_deaths) {
  ge::console::Console con{false};
  cl::TeamChat chat;
  cl::add_team_chat(con, chat);  // the weapon words
  cl::Demo d;
  std::string error;
  CHECK(cl::open_demo(cl::write_multiview_match(cl::highlight_match()), d, error));
  cl::DemoStatus m;
  while (cl::next_frame(d, error) == cl::DemoRead::frame) cl::demo_status_frame(m, d);
  // Slot 0 (watched): kills 2 at 5 s, then one at 10, 15, 20 and 22 s, dies to a rocket at 25 s
  // holding the launcher, telefrags at 28 s. The fixture's guns never flash: every kill is SPAWN.
  const cl::MvdPlayerRecord& p = m.players[0];
  CHECK(p.deaths == 1 && p.lives.size() == 2 && p.lives[0].frags == 5 && p.lives[1].frags == 1);
  CHECK(p.kills[cl::kStatusWeapons] == 7 && p.lost[0] == 1);
  CHECK(m.players[1].deaths == 3 && m.players[3].deaths == 2);
  const std::vector<cl::DemoStatusLine> lines = cl::demo_status_lines(m, d, con);
  CHECK(lines.size() == 23 && lines[0].text == d.state.names[0] && lines[1].title &&
        lines[1].text == "Took");
  CHECK(lines[4].text == "Deaths: 1" && lines[10].text == "  1    25.000     5   0");
  CHECK(lines[17].text == "SPAWN: 7" && lines[14].text == "RL: 1 LG: 0 GL: 0 QUAD: 0");
  // A flash with the launcher in hand: the next frags are the launcher's.
  cl::Demo shot = d;
  cl::DemoStatus n;
  shot.state.time = 1;
  cl::demo_status_frame(n, shot);
  shot.state.time = 1.1;
  shot.player_stats[0][cl::kStatActiveWeapon] = 32;
  shot.state.flashed[0] = 1.1;
  cl::demo_status_frame(n, shot);
  shot.state.time = 1.2;
  shot.state.frags[0] += 1;
  cl::demo_status_frame(n, shot);
  CHECK(n.players[0].last_fired == 0 && n.players[0].kills[0] == 1);
  shot.state.time = 0.5;  // back: started over
  cl::demo_status_frame(n, shot);
  CHECK(n.players[0].kills[0] == 0);
}

TEST(quakeworld_keeps_the_record_of_its_multiview_demos_and_no_other) {
  cl::Demo d;
  std::string error;
  CHECK(cl::open_demo(cl::write_multiview_match(cl::highlight_match()), d, error));
  CHECK(cl::demo_record_for(d) != nullptr);
  cl::Demo other;
  other.state.format = cl::DemoFormat::single;
  CHECK(cl::demo_record_for(other) == nullptr);
}
