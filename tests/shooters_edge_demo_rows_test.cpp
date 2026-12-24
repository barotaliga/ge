// A client recording read into the bots' net's training rows (client/demo_rows.hpp): the commands
// a client recording keeps are exposed frame by frame, a scripted walk gives a sample a command
// with the hands the script wrote, its rows hold the net's view and picks, the rows file's header
// and size, and another format is refused.
//
// ge:summary Tests: a client recording's commands, its samples and rows, the rows file, refusal
// ge:keywords test demo rows training-rows demo_row_tracks rows_of_track gerows commands
// ge:skill shooterbots replay testing
#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

#include "brush/read.hpp"
#include "brush/write.hpp"
#include "check.hpp"
#include "shooter/bsp_world.hpp"
#include "shooterbots/nav.hpp"
#include "shooters_edge/classic/locs.hpp"
#include "shooters_edge/client/demo.hpp"
#include "shooters_edge/client/demo_rows.hpp"
#include "shooters_edge/q1/client/q1_demo_write.hpp"

namespace cl = shooters_edge::client;
namespace sb = ge::shooterbots;
namespace sh = ge::shooter;

namespace {

cl::Demo walk() {
  cl::Demo d;
  std::string error;
  const bool ok = cl::open_demo(
      cl::write_client_demo(cl::loop_script("halls", {256, 192, 24}, 120, 600)), d, error);
  CHECK_MSG(ok, error.c_str());
  return d;
}

}  // namespace

TEST(a_client_recordings_commands_are_exposed_frame_by_frame) {
  cl::Demo d = walk();
  std::string error;
  int64_t commands = 0, frames = 0;
  bool angles_match = true;
  while (cl::next_frame(d, error) == cl::DemoRead::frame) {
    ++frames;
    commands += static_cast<int64_t>(d.state.commands.size());
    for (const cl::DemoCmd& c : d.state.commands)
      angles_match = angles_match && c.angles.y == d.state.angles.y;
  }
  CHECK(frames >= 600);
  CHECK(commands >= 600);
  CHECK(angles_match);
}

TEST(a_mates_place_is_found_by_a_word_of_the_maps_loc_names) {
  // A mate sees an enemy "at bridge stairs"; the map's .loc file names the place
  // "bridge-low": one word of the phrase is a part of the name, found only with the file.
  cl::DemoScript script = cl::loop_script("halls", {256, 192, 24}, 120, 200);
  script.printed.push_back({100, "(mate): enemy at bridge stairs\n"});
  cl::Demo d;
  std::string error;
  CHECK_MSG(cl::open_demo(cl::write_client_demo(script), d, error), error.c_str());
  cl::RowRead without;
  CHECK_MSG(cl::demo_row_tracks(d, without, error), error.c_str());
  CHECK(without.lines == 1 && without.lines_placed == 1 && without.lines_found == 0);
  int asked = 0;
  const cl::RowLocs locs = [&](const std::string& map, ge::shooter::Locs& out) {
    ++asked;
    CHECK(map == "halls");
    ge::classic::parse_locs("4096 1536 192 bridge$loc_name_separatorlow\n", out);
  };
  cl::RowRead with;
  CHECK_MSG(cl::demo_row_tracks(d, with, error, locs), error.c_str());
  CHECK(asked == 1);
  CHECK(with.lines == 1 && with.lines_found == 1);
}

TEST(a_scripted_walk_reads_into_samples_and_rows) {
  const cl::Demo d = walk();
  cl::RowRead r;
  std::string error;
  CHECK_MSG(cl::demo_row_tracks(d, r, error), error.c_str());
  CHECK(r.tracks.size() == 1 && r.tracks[0].map == "halls");
  const cl::RowTrack& t = r.tracks[0];
  CHECK(t.samples.size() > 500);
  CHECK(t.segments == 1);
  // The loop turns one way all the way round.
  int turning = 0;
  for (const cl::RowSample& s : t.samples) turning += s.action.yaw_rate != 0 ? 1 : 0;
  CHECK(turning > 400);

  std::vector<uint8_t> bytes;
  ge::brush::Map map;
  sh::BspWorld bsp;
  sh::MoveWorld world;
  CHECK(ge::brush::write_bsp(ge::brush::sample_fixture(), ge::brush::Family::v29, &bytes, &error));
  CHECK(ge::brush::read_bsp(bytes, &map, &error));
  CHECK(sh::bsp_world(map, &bsp, &error));
  sb::map_world(bsp.models[0], world);
  cl::RowSet set;
  cl::rows_of_track(world, t, set);
  CHECK(set.rows() == static_cast<int64_t>(t.samples.size()));
  CHECK(set.views.size() == static_cast<size_t>(set.rows()) * sb::kNetInputs);
  // Inside the halls a wall is always within reach of some ray.
  float least = 1;
  for (int k = 0; k < sb::kNetRays; ++k)
    least = std::min(least, set.views[size_t{6} + static_cast<size_t>(k)]);
  CHECK(least < 1);

  std::vector<uint8_t> file = cl::rows_header();
  CHECK(file.size() == 8 + 12 + 4 * static_cast<size_t>(sb::kNetHeads));
  cl::append_rows(set, file);
  // Packed well under the halves alone, and read back: the picks exact, the views as halves.
  const size_t rows = static_cast<size_t>(set.rows());
  CHECK(file.size() < rows * (2 * sb::kNetInputs + sb::kNetHeads));
  cl::RowSet back;
  CHECK_MSG(cl::read_rows(file, back, error), error.c_str());
  CHECK(back.picks == set.picks && back.views.size() == set.views.size());
  float worst = 0;
  for (size_t i = 0; i < set.views.size(); ++i)
    worst = std::max(
        worst, std::fabs(back.views[i] - set.views[i]) / std::max(1.0f, std::fabs(set.views[i])));
  CHECK(worst <= 1.0f / 1024);
  // Two files' blocks appended read as one.
  std::vector<uint8_t> two = file;
  cl::append_rows(set, two);
  CHECK(cl::read_rows(two, back, error) && back.rows() == 2 * set.rows());
  file[6] = '1';
  CHECK(!cl::read_rows(file, back, error) && error.find("GEROWS2") != std::string::npos);
}

TEST(knocked_rows_answer_with_the_way_back) {
  cl::Demo d = walk();
  cl::RowRead r;
  std::string error;
  CHECK_MSG(cl::demo_row_tracks(d, r, error), error.c_str());
  ge::brush::Map map;
  sh::BspWorld bsp;
  sh::MoveWorld world;
  std::vector<uint8_t> bytes;
  CHECK(ge::brush::write_bsp(ge::brush::sample_fixture(), ge::brush::Family::v29, &bytes, &error));
  CHECK(ge::brush::read_bsp(bytes, &map, &error));
  CHECK(sh::bsp_world(map, &bsp, &error));
  sb::map_world(bsp.models[0], world);
  cl::RowSet plain, all, again, other;
  cl::rows_of_track(world, r.tracks[0], plain);
  cl::rows_of_track(world, r.tracks[0], all, 0, {1, 7});
  cl::rows_of_track(world, r.tracks[0], again, 0, {1, 7});
  cl::rows_of_track(world, r.tracks[0], other, 0, {1, 8});
  CHECK(all.rows() > plain.rows() * 3 / 2 && all.rows() <= 2 * plain.rows());
  CHECK(all.views == again.views && all.picks == again.picks);
  CHECK(all.views != other.views);
  // The person's own rows stand among them untouched, in their order; every other row is a knocked
  // one: its fire is not told, a key is down, and the near goal lies the way the keys go.
  const auto row = [](const cl::RowSet& s, size_t k) {
    return s.views.data() + k * sb::kNetInputs;
  };
  size_t own = 0, knocked = 0, toward = 0;
  for (size_t k = 0; k < static_cast<size_t>(all.rows()); ++k) {
    const uint8_t* pick = all.picks.data() + k * sb::kNetHeads;
    if (own < static_cast<size_t>(plain.rows()) &&
        std::equal(row(all, k), row(all, k) + sb::kNetInputs, row(plain, own))) {
      ++own;
      continue;
    }
    ++knocked;
    CHECK(pick[2] == sb::kNetPickUnknown);
    const int forward = pick[0] / 3 - 1, side = pick[0] % 3 - 1;
    CHECK(forward != 0 || side != 0);
    // View 46 and 47: the near goal along his yaw and to its left; `side` is to the right.
    const float ahead = row(all, k)[46], left = row(all, k)[47];
    toward += static_cast<float>(forward) * ahead - static_cast<float>(side) * left > 0 ? 1 : 0;
  }
  CHECK(own == static_cast<size_t>(plain.rows()));
  CHECK(knocked > 200 && toward * 10 > knocked * 7);
}

TEST(a_half_rounds_to_nearest_even_and_keeps_the_edges) {
  CHECK(cl::half_of(1.0f) == 0x3c00 && cl::half_of(-2.0f) == 0xc000 && cl::half_of(0.0f) == 0);
  CHECK(cl::half_of(65504.0f) == 0x7bff && cl::half_of(1e6f) == 0x7c00);
  CHECK(cl::half_of(1.0f + 1.0f / 2048) == 0x3c00);  // a tie: to the even half
  CHECK(cl::half_of(1.0f + 3.0f / 2048) == 0x3c02);  // a tie: to the even half, upwards
  CHECK(cl::float_of_half(cl::half_of(5.96046448e-8f)) == 5.96046448e-8f);  // the least subnormal
  for (const float v : {0.5f, -0.25f, 3.0f, 0.333251953125f, -1.5f, 2048.0f})
    CHECK(cl::float_of_half(cl::half_of(v)) == v);
}

TEST(another_format_is_refused) {
  cl::Demo d;
  std::string error;
  CHECK(cl::open_demo(cl::write_multiview_demo(cl::loop_script("halls", {256, 192, 24}, 120, 60)),
                      d, error));
  cl::RowRead r;
  CHECK(!cl::demo_row_tracks(d, r, error));
  CHECK(error.find("client recording") != std::string::npos);
}

TEST(the_match_round_a_player_from_the_scores_and_the_servers_clock) {
  cl::DemoState s;
  s.serverinfo = {{"teamplay", "2"}, {"timelimit", "20"}, {"status", "Countdown"}};
  const char* names[] = {"a", "b", "c", "d"};
  const char* teams[] = {"red", "red", "blue", "blue"};
  const int frags[] = {10, 4, 6, 3};
  for (size_t i = 0; i < 4; ++i) {
    s.names[i] = names[i];
    s.teams[i] = teams[i];
    s.frags[i] = frags[i];
  }
  s.names[5] = "watcher";
  s.spectator[5] = true;
  cl::MatchClock clock;
  s.time = 3;
  sb::NetMatch m = cl::match_of(s, 2, clock);
  // Two a side: a 2on2; blue's 9 against red's 14; no time before the match begins.
  CHECK(m.mode == sb::NetMode::two && m.scored && m.lead == -5 && m.left_s < 0);
  // He has 6: second of four players (only a's 10 above him), 4 behind the best other.
  CHECK(m.rank == 1 && m.players == 4 && m.own_lead == -4);
  // It begins: 20 minutes left at 10 s; at 70 s, 19 minutes.
  s.serverinfo[2].second = "20 min left";
  s.time = 10;
  m = cl::match_of(s, 2, clock);
  CHECK(std::abs(m.left_s - 1200) < 1e-9);
  s.serverinfo[2].second = "19 min left";
  s.time = 70;
  m = cl::match_of(s, 0, clock);
  CHECK(std::abs(m.left_s - 1140) < 1e-9 && m.lead == 5);
  // No teams, two players: a duel, his frags against the other's; no status key: the level's start.
  cl::DemoState d;
  d.serverinfo = {{"timelimit", "10"}};
  d.names[0] = "x";
  d.names[1] = "y";
  d.frags[0] = 2;
  d.frags[1] = 7;
  cl::MatchClock c2;
  d.time = 1;
  cl::match_of(d, 0, c2);
  d.time = 61;
  m = cl::match_of(d, 0, c2);
  CHECK(m.mode == sb::NetMode::duel && m.lead == -5 && std::abs(m.left_s - 540) < 1e-9);
  // Three or more players with no teams: a free-for-all.
  d.names[2] = "z";
  CHECK(cl::match_of(d, 0, c2).mode == sb::NetMode::ffa);
}
