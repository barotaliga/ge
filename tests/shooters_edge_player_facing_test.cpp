// games/shooters_edge/client/demos/demo_players.hpp: which way a recording's players face. The one
// who recorded it is sent no command of his own, so seen from outside he faced one fixed way; he
// faces where he looked, and lies the way he fell. Every figure leans by a third of where its
// player looks up or down, toward it, in each game's own sense of a model's pitch.
//
// ge:summary Test: a recording's own player faces where he looks, and figures lean toward it
// ge:keywords test player_look player_turn facing recorder direction body-lean pitch yaw
// ge:skill shooter replay testing
#include <cmath>
#include <string>
#include <vector>

#include "check.hpp"
#include "shooters_edge/client/demos/demo.hpp"
#include "shooters_edge/client/demos/demo_players.hpp"
#include "shooters_edge/client/demos/demo_video.hpp"
#include "shooters_edge/games/q1/client/q1_demo_write.hpp"

namespace cl = shooters_edge::client;
namespace sh = ge::shooter;

namespace {

bool near(const sh::Vec3f& a, const sh::Vec3f& b) {
  return std::fabs(a.x - b.x) < 0.02f && std::fabs(a.y - b.y) < 0.02f &&
         std::fabs(a.z - b.z) < 0.02f;
}

// A recorder who turns and looks down 30 degrees, read to its last frame.
cl::DemoState recorded(int health) {
  cl::DemoScript script;
  script.health = health;
  for (int i = 0; i < 20; i++) {
    script.origins.push_back({static_cast<float>(i), 0, 24});
    script.angles.push_back({30, 90 + static_cast<float>(i), 0});
  }
  cl::Demo d;
  std::string error;
  const bool ok = cl::open_demo(cl::write_client_demo(script), d, error);
  CHECK_MSG(ok, error);
  while (ok && cl::next_frame(d, error) == cl::DemoRead::frame) {
  }
  return d.state;
}

}  // namespace

TEST(who_recorded_a_client_recording_faces_where_he_looked) {
  const cl::DemoState s = recorded(100);
  const cl::DemoEntity& me = s.players[static_cast<size_t>(s.player)];
  CHECK(me.present && s.angles.x == 30);
  CHECK(near(me.angles, s.angles));
  CHECK(near(cl::player_look(s, s.player, me), s.angles));
  std::vector<cl::Placed> out;
  cl::demo_placed(s, out, true);
  bool seen = false;
  for (const cl::Placed& p : out)
    if (p.entity == s.player + 1) seen = true, CHECK(near(p.angles, {-10, s.angles.y, 0}));
  CHECK(seen);
}

TEST(fallen_he_does_not_turn_with_the_look_about) {
  const cl::DemoState s = recorded(0);
  const cl::DemoEntity& me = s.players[static_cast<size_t>(s.player)];
  CHECK(me.angles.x == 0 && me.angles.y != s.angles.y);
  CHECK(near(cl::player_turn(s, s.player, me), {0, me.angles.y, 0}));
}

TEST(a_figure_leans_toward_where_its_player_looks_in_every_game) {
  cl::DemoState s;
  s.stats[cl::kStatHealth] = 100;
  s.player = 0, s.view_entity = 1;
  s.angles = {30, 45, 0};
  cl::DemoEntity other;
  other.angles = {330, 90, 0};  // 30 up, as a byte or a short of an angle may say it
  s.format = cl::DemoFormat::multiview;
  CHECK(near(cl::player_turn(s, 1, other), {10, 90, 0}));
  // Quake and Quake II send the body's lean: a third, Quake's the other way about.
  other.angles = {-10, 90, 0};
  s.format = cl::DemoFormat::single;
  CHECK(near(cl::player_turn(s, 1, other), {-10, 90, 0}));
  CHECK(near(cl::player_look(s, 1, other), {30, 90, 0}));
  CHECK(near(cl::player_turn(s, 0, other), {-10, 45, 0}));
  other.angles = {10, 90, 4};
  s.format = cl::DemoFormat::q2;
  CHECK(near(cl::player_turn(s, 1, other), {10, 90, 4}));
  CHECK(near(cl::player_look(s, 1, other), {30, 90, 4}));
  CHECK(near(cl::player_turn(s, 0, other), {10, 45, 4}));
  CHECK(near(cl::player_look(s, 0, other), {30, 45, 0}));
}

// A film turns a player of a recording: the figure and, when it is his, the view.
TEST(a_player_turned_by_a_film_looks_so_in_every_game) {
  for (const cl::DemoFormat format : {cl::DemoFormat::single, cl::DemoFormat::client,
                                      cl::DemoFormat::multiview, cl::DemoFormat::q2}) {
    cl::DemoState s;
    s.format = format;
    s.stats[cl::kStatHealth] = 100;
    s.player = 0, s.view_entity = 1;
    const size_t first = format == cl::DemoFormat::single ? 1 : 0;
    std::vector<cl::DemoEntity>& all = first == 1 ? s.entities : s.players;
    all.assign(3 + first, {});
    all[first + 1].angles.z = 5;  // he strafes: his body's roll stays
    all[first + 2].dead = true;
    CHECK(cl::face_player(s, 0, {-20, 45, 0}) && cl::face_player(s, 1, {30, 120, 0}));
    CHECK(near(s.angles, {-20, 45, 0}));
    CHECK(near(cl::player_look(s, 0, all[first]), {-20, 45, 0}));
    CHECK(near(cl::player_look(s, 1, all[first + 1]), {30, 120, 5}));
    CHECK(!cl::face_player(s, 2, {30, 120, 0}) && !cl::face_player(s, 9, {30, 120, 0}));
    CHECK(all[first + 2].angles.y == 0);
  }
}
