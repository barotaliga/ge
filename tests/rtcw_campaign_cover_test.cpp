// A character out of its enemy's sight (rtcw_campaign_cover.hpp), in five rooms in a row with a
// wall no shot or look passes: hurt, it hides in the room behind the wall and comes out again; an
// enemy lost behind it is hunted, then waited for in ambush, and fought when it is back.
//
// ge:summary Test: a campaign character takes cover, hunts a lost enemy and lies in ambush
// ge:keywords test rtcw cast take-cover hide hunt ambush attack-spot campaign-frame
// ge:skill shooter testing
#include <string>

#include "check.hpp"
#include "rtcw_campaign_rooms.hpp"

namespace gc = ge::classic;
namespace sh = ge::shooter;
namespace sv = shooters_edge::server;
using rtcw_rooms::A;
using rtcw_rooms::F;
using rtcw_rooms::middle;
using rtcw_rooms::Rooms;

TEST(hurt_it_hides_and_comes_out_again) {
  Rooms w;
  w.attribute(A::kAggression) = 0.3F;
  w.attribute(A::kTactical) = 0.9F;
  CHECK_MSG(w.until(F::kBattle, 2000), w.now());
  w.game.clients[1].stats[gc::kRtcwStatHealth] = 10;
  CHECK_MSG(w.until(F::kTakeCover, 6000), w.now());
  CHECK(w.c.covers[1].has_place && w.c.covers[1].place.x == middle(2));
  w.run(50);
  const gc::RtcwCommand& cmd = w.c.cast_commands[1];
  CHECK(cmd.forward_move != 0 || cmd.right_move != 0);
  CHECK(w.c.moods[1].enemy == 0);
  // there it stays, out of sight, a few seconds
  w.place(1, {middle(2), 0, 0});
  w.run(1000);
  CHECK_MSG(w.func() == F::kTakeCover, w.now());
  CHECK(w.c.cast_commands[1].forward_move == 0 && w.c.cast_commands[1].right_move == 0);
  w.game.clients[1].stats[gc::kRtcwStatHealth] = 100;
  bool out = false;
  for (int i = 0; i < 100 && !out; ++i) {
    w.run(50);
    out = w.func() != F::kTakeCover;
  }
  CHECK_MSG(out, w.now());
}

TEST(a_lost_enemy_is_hunted_then_waited_for) {
  Rooms w;
  w.attribute(A::kAggression) = 1;
  w.attribute(A::kTactical) = 0;
  w.run(6000);  // one hunted at all in the level's first 5 seconds counts as just hunted
  CHECK_MSG(w.func() == F::kBattle, w.now());
  w.place(0, {middle(1), 0, 0});  // behind the wall
  CHECK_MSG(w.until(F::kBattleChase, 1000), w.now());
  w.place(1, w.c.minds[1].seen[0].seen_pos);  // where it was last seen
  CHECK_MSG(w.until(F::kHunt, 7000), w.now());
  CHECK(w.c.covers[0].hunted_at > 0);
  w.run(2500);
  CHECK(w.func() == F::kHunt && w.c.minds[1].seen[0].trail_count > 0);
  // at the trail's end, the player slipped past it, it looks round, then waits
  w.run(3000);
  const sv::RtcwSeen& seen = w.c.minds[1].seen[0];
  w.c.covers[1].mark = seen.trail_count - 1;
  w.place(1, seen.trail[static_cast<size_t>(seen.trail_count - 1)] + sh::Vec3f{0, 20, 0});
  w.place(0, {middle(5), 0, 0});
  CHECK_MSG(w.until(F::kAmbush, 6000), w.now());
  // hidden from there is the far side of the wall, and in it the player: it fights again
  CHECK(w.c.covers[1].place.x == middle(3));
  w.run(200);
  CHECK_MSG(w.func() == F::kAmbush, w.now());
  w.place(1, w.c.covers[1].place);
  w.c.drives[1].view = w.c.drives[1].ideal = {};
  CHECK_MSG(w.until(F::kBattle, 3000), w.now());
}

TEST(held_in_its_place_it_has_nowhere_to_hide) {
  Rooms w;
  w.attribute(A::kAggression) = 0.3F;
  w.attribute(A::kTactical) = 0.9F;
  CHECK(w.until(F::kBattle, 2000));
  w.c.holds[1].still_until = w.game.level_time + 60000;
  w.game.clients[1].stats[gc::kRtcwStatHealth] = 10;
  CHECK(!w.until(F::kTakeCover, 4000));
}
