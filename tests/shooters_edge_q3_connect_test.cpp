// Tests: Quake III Arena's connecting screen (games/shooters_edge/games/q3/client/q3_connect.cpp)
// and what a join shows it (games/shooters_edge/games/q3/net/q3_remote.cpp `gen3_join_shown`): each
// step's line, a download's rows from the first bytes to a guessed time left, and the join's steps
// read off its end until the level's picture takes over.
//
// ge:summary Tests: Quake III Arena's connecting screen: steps and download rows
// ge:keywords test q3 connect connecting-screen download-progress gen3_join_shown
// ge:skill ui testing
// ge:test tests/shooters_edge_q3_connect_test.cpp
#include <memory>
#include <string>
#include <vector>

#include "check.hpp"
#include "shooters_edge/games/q3/client/q3_connect.hpp"
#include "shooters_edge/games/q3/net/q3_remote.hpp"

namespace {

namespace client = shooters_edge::client;
namespace net = shooters_edge::net;
using Place = client::Q3ConnectLine::Place;
using Step = client::JoinShown::Step;

// The line at `y` placed `place`, or "".
std::string at(const std::vector<client::Q3ConnectLine>& lines, Place place, float y) {
  for (const client::Q3ConnectLine& l : lines)
    if (l.place == place && l.y == y) return l.text;
  return {};
}

// A download's lines, a row each from the label's top down.
float row(int n) {
  constexpr float kTop = 128, kPitch = 32;
  return kTop + kPitch * static_cast<float>(n);
}

}  // namespace

TEST(each_step_says_what_is_awaited_and_how_often_it_was_asked) {
  client::JoinShown shown;
  shown.server = "arena.example:27960";
  shown.asked = 3;
  auto lines = client::q3_connect_lines(shown);
  CHECK(lines.size() == 2);
  CHECK(at(lines, Place::centre, 64) == "Connecting to arena.example:27960");
  CHECK(at(lines, Place::centre, 128) == "Awaiting challenge...3");
  shown.step = Step::connection;
  shown.asked = 1;
  CHECK(at(client::q3_connect_lines(shown), Place::centre, 128) == "Awaiting connection...1");
  shown.answer = "Server is full";
  CHECK(at(client::q3_connect_lines(shown), Place::centre, 192) == "Server is full");
  shown.answer = "This server wants a password that only the people who play here every week know";
  lines = client::q3_connect_lines(shown);
  CHECK(lines.size() == 4);
  CHECK(at(lines, Place::centre, 192) == "This server wants a password that only the");
  CHECK(at(lines, Place::centre, 216) == "people who play here every week know");
  shown.answer.clear();
  shown.step = Step::level;
  lines = client::q3_connect_lines(shown);
  CHECK(at(lines, Place::centre, 128) == "Awaiting gamestate...");
  // The level named: its line at the top, at full size.
  shown.map = "q3dm17";
  lines = client::q3_connect_lines(shown);
  CHECK(at(lines, Place::centre, 16) == "Loading q3dm17");
  CHECK(lines.front().size == 1.0f && lines.back().size == 0.75f);
}

TEST(a_download_shows_the_file_its_share_the_time_left_and_the_rate) {
  client::JoinShown shown;
  shown.server = "here";
  shown.step = Step::level;
  shown.file = "maps.pk3";
  shown.got = 2000;
  shown.size = -1;
  shown.for_s = 0.5;
  auto lines = client::q3_connect_lines(shown);
  CHECK(at(lines, Place::label, row(0)) == "Downloading:");
  CHECK(at(lines, Place::label, row(1)) == "Estimated time left:");
  CHECK(at(lines, Place::label, row(3)) == "Transfer rate:");
  CHECK(at(lines, Place::centre, row(0)).empty());  // no step line beside a download
  CHECK(at(lines, Place::value, row(0)) == "maps.pk3");
  CHECK(at(lines, Place::value, row(1)) == "estimating");
  CHECK(at(lines, Place::value, row(2)) == "(1 KB copied)");
  CHECK(at(lines, Place::value, row(3)).empty());
  // A told size, a whole second past and enough come: the share, the guess and the rate.
  shown.size = 1024000;
  shown.got = 256000;
  shown.for_s = 4.7;
  lines = client::q3_connect_lines(shown);
  CHECK(at(lines, Place::value, row(0)) == "maps.pk3 (25%)");
  CHECK(at(lines, Place::value, row(2)) == "(250 KB of 1000 KB copied)");
  CHECK(at(lines, Place::value, row(3)) == "62 KB/Sec");
  // 1024000 / 64000 = 16 s for all, 250 of 1000 KB come: 12 s left.
  CHECK(at(lines, Place::value, row(1)) == "12 sec");
}

TEST(a_join_shows_its_steps_until_the_level_is_named) {
  net::Q3Remote q;
  client::JoinShown shown;
  CHECK(!net::gen3_join_shown(q, q.join.get(), "far", 0, shown));  // nothing joined
  q.join = std::make_unique<net::Q3Join>();
  net::Q3ClientEnd& end = q.join->end;
  end.stage = net::Q3ClientStage::asking;
  end.tries = 2;
  CHECK(net::gen3_join_shown(q, q.join.get(), "far", 0, shown));
  CHECK(shown.server == "far" && shown.step == Step::challenge && shown.asked == 2);
  end.stage = net::Q3ClientStage::connecting;
  CHECK(net::gen3_join_shown(q, q.join.get(), "far", 0, shown) && shown.step == Step::connection);
  end.stage = net::Q3ClientStage::connected;
  CHECK(net::gen3_join_shown(q, q.join.get(), "far", 0, shown) && shown.step == Step::level);
  // A pack coming, timed from when it was first seen.
  q.loading = "q3dm6";
  end.fetch.name = "extra.pk3";
  end.fetch.size = 4000;
  end.fetch.bytes.assign(1000, 0);
  CHECK(net::gen3_join_shown(q, q.join.get(), "far", 2'000'000, shown));
  CHECK(net::gen3_join_shown(q, q.join.get(), "far", 5'000'000, shown));
  CHECK(shown.file == "extra.pk3" && shown.got == 1000 && shown.size == 4000);
  CHECK(shown.for_s == 3.0 && shown.map == "q3dm6");
  // Nothing coming and the level named: the loading picture's turn.
  end.fetch = {};
  CHECK(!net::gen3_join_shown(q, q.join.get(), "far", 6'000'000, shown));
  end.stage = net::Q3ClientStage::active;
  CHECK(!net::gen3_join_shown(q, q.join.get(), "far", 6'000'000, shown));
}
