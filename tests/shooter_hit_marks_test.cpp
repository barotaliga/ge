// Hit marks: off as the games shipped, a blow seen once, nothing after a jump, the fade.
//
// ge:summary Tests: hit marks' settings, the watch over the blows told, the fade
// ge:keywords hit-marker hit-mark cl_hit_markers scr_hit_marker_time hit_watch
// ge:skill shooter testing
#include "shooter/hit_marks.hpp"

#include "check.hpp"
#include "console/console.hpp"

namespace sh = ge::shooter;

TEST(a_blow_is_seen_once_and_never_across_a_jump) {
  sh::HitWatch w;
  CHECK(!w.step(1, 7));  // joined halfway: the blows before are no news
  CHECK(w.step(1, 8));
  CHECK(!w.step(1, 8));
  CHECK(w.step(1, 11));   // several since the last look: one mark
  CHECK(!w.step(1, 2));   // a seek back
  CHECK(!w.step(2, 40));  // another level, a jump ahead or another player watched
  CHECK(w.step(2, 41));
}

TEST(the_mark_is_off_until_asked_for_and_fades_by_the_square_of_its_age) {
  ge::console::Console con;
  sh::HitMarkSettings s;
  s.show = 2;
  sh::add_hit_mark_cvars(con.cvars(), s);
  CHECK(s.show == 0);
  CHECK(sh::hit_mark_alpha(s, 0) == 0.0f);
  con.execute("cl_hit_markers 1");
  CHECK(s.show == 1);
  CHECK(sh::hit_mark_alpha(s, 0) == 1.0f);
  CHECK(sh::hit_mark_alpha(s, 0.25) == 0.75f);
  CHECK(sh::hit_mark_alpha(s, 0.5) == 0.0f);
  CHECK(sh::hit_mark_alpha(s, -1e9) == 0.0f);
  con.execute("scr_hit_marker_time 0");
  CHECK(sh::hit_mark_alpha(s, 0) == 0.0f);
}
