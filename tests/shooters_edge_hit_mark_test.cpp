// Tests: the hit mark every game shares: nothing while it is off, four strokes round the crosshair
// where that stands, the tick only when asked for and not while the game beeps itself.
//
// ge:summary Tests: the shared hit mark: off, drawn round the crosshair, its tick and when not
// ge:keywords test hit-marker hit-mark hit_mark cl_hit_markers hit-sound
// ge:skill shooter ui testing
#include "shooters_edge/client/hud/hit_mark.hpp"

#include "audio/synth.hpp"
#include "check.hpp"
#include "shooters_edge/client/module/client_module.hpp"
#include "shooters_edge/client/remix/remix.hpp"

namespace cl = shooters_edge::client;

TEST(a_hit_told_marks_the_crosshair_and_ticks_only_as_asked) {
  ge::audio::Synth synth;
  cl::HitMark mark;
  ge::shooter::HitMarkSettings s;
  shooters_edge::hud::Hud hud;
  ge::ui::DrawList dl;
  const auto drawn = [&](double now, bool shown = true) {
    dl.begin(1280, 720);
    mark.draw(dl, s, hud, shown, now, 1280, 720);
    return dl.cmds().size();
  };
  mark.frame(s, 1, 0, false, 10, synth);
  mark.frame(s, 1, 1, false, 10, synth);
  CHECK(drawn(10) == 0 && mark.ticks() == 0);  // off, as the games shipped
  s.show = 1;
  CHECK(drawn(10) == 0);  // turned on later: the hit before it shows nothing
  mark.frame(s, 1, 2, false, 11, synth);
  CHECK(drawn(11) == 8 && mark.ticks() == 0);  // four strokes, each with its edge
  CHECK(drawn(11, false) == 0);                // scr_draw2d 0
  CHECK(drawn(11.6) == 0);
  s.show = 2;
  mark.frame(s, 1, 3, true, 12, synth);  // the game's own beep is heard: the mark alone
  CHECK(drawn(12) == 8 && mark.ticks() == 0);
  mark.frame(s, 1, 4, false, 13, synth);
  CHECK(mark.ticks() == 1);
  mark.frame(s, 2, 9, false, 20, synth);  // another level
  CHECK(drawn(20) == 0 && mark.ticks() == 1);
}

TEST(a_game_that_beeps_on_a_hit_keeps_the_tick_away) {
  cl::RemixFiles remix;
  CHECK(!cl::hit_heard(remix, nullptr));
  CHECK(!cl::hit_heard(remix, cl::client_module("q2")));
  CHECK(cl::hit_heard(remix, cl::client_module("q3")));
  remix.hitsound = "q3";
  CHECK(cl::hit_heard(remix, nullptr));
}
