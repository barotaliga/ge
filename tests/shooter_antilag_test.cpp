// Tests: lag compensation's arithmetic (genres/shooter/antilag.hpp): the target
// time a shot is traced at (the acknowledged frame plus the lead, a frame's time on a short ping,
// never past now), a player's position interpolated between samples, held at the oldest, and
// extrapolated past the newest by at most the lead, the ring keeping its newest samples, the cap
// and the frame back, the box kept, a teleport starting afresh, a player's opt-out, a named moment
// (`antilag_past`), and a whole shot over bodies of the test's own (`antilag_shot`): met in the
// past, spared behind cover, everyone put back.
//
// ge:summary Tests: antilag target times, interpolation, extrapolation and the sample ring
// ge:keywords test antilag lag-compensation rewind interpolate extrapolate ring hitscan
// ge:keywords sv_antilag_max crouch teleport cl_antilag antilag_past antilag_shot cover
// ge:skill net shooter testing
#include <string>

#include "check.hpp"
#include "shooter/antilag.hpp"

namespace sh = ge::shooter;

TEST(the_target_time_leads_the_acknowledged_frame) {
  CHECK(sh::antilag_target(1.0, 0.1, 77, 2.0) == 1.0 + sh::kAntilagLead);
  CHECK(sh::antilag_target(1.0, 0.01, 100, 2.0) == 1.0 + 1.0 / 100);
  CHECK(sh::antilag_target(1.0, 0.01, 5, 2.0) == 1.0 + 1.0 / 77);  // a bad maxfps
  CHECK(sh::antilag_target(1.0, 0.1, 77, 2.0, true) == 1.0);       // sv_antilag_exact: no lead
  CHECK(sh::antilag_target(1.99, 0.1, 77, 2.0) == 2.0);            // never in the future
}

TEST(positions_interpolate_hold_and_extrapolate) {
  sh::AntilagHistory h;
  sh::antilag_record(h, 3, 1.0, {0, 0, 0});
  sh::antilag_record(h, 3, 1.1, {10, 0, 0});
  sh::antilag_record(h, 3, 1.2, {20, 0, 0});
  const sh::AntilagRing& r = sh::antilag_ring(h, 3);
  sh::Vec3f p;
  CHECK(sh::antilag_position(r, 1.05, {}, p) && p.x > 4.99f && p.x < 5.01f);
  CHECK(sh::antilag_position(r, 0.5, {}, p) && p.x == 0);
  CHECK(sh::antilag_position(r, 1.5, {100, 0, 0}, p));
  CHECK(p.x > 21.99f && p.x < 22.01f);  // 20 + 100 x the 0.02 s lead at most
  CHECK(!sh::antilag_position(sh::antilag_ring(h, 4), 1.0, {}, p));
  sh::antilag_clear(h, 3);
  CHECK(sh::antilag_ring(h, 3).count == 0);
}

TEST(the_ring_keeps_the_newest_samples) {
  sh::AntilagHistory h;
  for (int i = 0; i < sh::kAntilagSamples + 10; i++)
    sh::antilag_record(h, 0, i * 0.01, {static_cast<float>(i), 0, 0});
  const sh::AntilagRing& r = sh::antilag_ring(h, 0);
  CHECK(r.count == sh::kAntilagSamples);
  sh::Vec3f p;
  CHECK(sh::antilag_position(r, 0, {}, p) && p.x == 10);  // the oldest kept
}

TEST(the_target_time_is_held_to_the_cap_and_goes_back_a_frame) {
  // 300 ms of ping against a 250 ms cap: no further back than now less 0.25 s.
  CHECK(sh::antilag_target(1.0, 0.3, 77, 1.3, false, 0.25) == 1.3 - 0.25);
  CHECK(sh::antilag_target(1.0, 0.3, 77, 1.3, false, 0) == 1.0 + sh::kAntilagLead);  // no cap
  CHECK(sh::antilag_target(1.0, 0.1, 77, 2.0, false, 0, 0.1) == 1.0 + sh::kAntilagLead - 0.1);
}

TEST(a_rewound_player_keeps_the_box_he_had_and_a_teleport_starts_afresh) {
  sh::AntilagHistory h;
  sh::antilag_record(h, 1, 1.0, {0, 0, 0}, {-16, -16, -24}, {16, 16, 4});    // crouched
  sh::antilag_record(h, 1, 1.1, {10, 0, 0}, {-16, -16, -24}, {16, 16, 32});  // stood up
  sh::AntilagPlace p;
  CHECK(sh::antilag_place(sh::antilag_ring(h, 1), 1.05, {}, p) && p.maxs.z == 4);
  CHECK(sh::antilag_place(sh::antilag_ring(h, 1), 1.1, {}, p) && p.maxs.z == 32);
  // 2000 units in a tenth of a second is no run: the ring starts again from the new place.
  sh::antilag_record(h, 1, 1.2, {2000, 0, 0});
  CHECK(sh::antilag_ring(h, 1).count == 1);
  CHECK(sh::antilag_place(sh::antilag_ring(h, 1), 1.05, {}, p) && p.origin.x == 2000);
  // A fast run is kept: 150 units in 0.1 s.
  sh::antilag_record(h, 1, 1.3, {2150, 0, 0});
  CHECK(sh::antilag_ring(h, 1).count == 2);
}

TEST(a_named_moment_has_a_past_only_before_the_newest_sample) {
  sh::AntilagHistory h;
  sh::AntilagPlace p;
  CHECK(!sh::antilag_past(sh::antilag_ring(h, 0), 1.0, p));  // never recorded
  sh::antilag_record(h, 0, 1.0, {0, 0, 0});
  sh::antilag_record(h, 0, 1.1, {10, 0, 0});
  CHECK(sh::antilag_past(sh::antilag_ring(h, 0), 1.05, p) && p.origin.x > 4.9f &&
        p.origin.x < 5.1f);
  CHECK(sh::antilag_past(sh::antilag_ring(h, 0), 0.5, p) && p.origin.x == 0);  // the oldest kept
  CHECK(!sh::antilag_past(sh::antilag_ring(h, 0), 1.1, p));
  CHECK(!sh::antilag_past(sh::antilag_ring(h, 0), 1.2, p));
  sh::antilag_clear(h, 0);  // died, or came back
  CHECK(!sh::antilag_past(sh::antilag_ring(h, 0), 1.05, p));
}

namespace {

// Four slots on a line across the shot, which flies along x at y 0 and meets whoever is within 16.
struct Bodies {
  sh::AntilagPlace places[4];
  bool gone[4] = {};
  int puts = 0;
  int count() const { return 4; }
  bool meets(int i) const { return !gone[i]; }
  sh::AntilagPlace at(int i) const { return places[i]; }
  void put(int i, const sh::AntilagPlace& p) {
    places[i] = p;
    puts++;
  }
  int sweep() const {  // the first slot met, the shooter (0) aside
    for (int i = 1; i < 4; i++)
      if (!gone[i] && places[i].origin.y > -16 && places[i].origin.y < 16) return i;
    return -1;
  }
};

}  // namespace

TEST(a_shot_meets_a_body_where_it_was_and_spares_one_behind_cover) {
  Bodies b;
  for (int i = 0; i < 4; i++) b.places[i].origin = {float(i) * 100, 200, 0};
  // Slot 1 was in the line then; slot 2 is dead; slot 3 has no past and is out of the line.
  b.gone[2] = true;
  const auto then = [](int i, sh::AntilagPlace& p) {
    p.origin = {float(i) * 100, 0, 0};
    return i != 3;
  };
  int sweeps = 0, asked = -1;
  const auto shot = [&](bool clear) {
    sweeps = 0;
    asked = -1;
    return sh::antilag_shot(
        b, 0, then,
        [&] {
          sweeps++;
          return b.sweep();
        },
        [](int hit) { return hit; },
        [&](int slot) {
          asked = slot;
          CHECK(b.places[slot].origin.y == 200);  // asked with everyone back
          return clear;
        });
  };
  CHECK(shot(true) == 1 && sweeps == 1 && asked == 1);
  CHECK(b.puts == 2);  // slot 1 there and back, and nobody else
  CHECK(shot(false) == -1 && sweeps == 2);
  for (int i = 0; i < 4; i++) CHECK(b.places[i].origin.y == 200);
  // Behind cover, but someone else stands in the line now: the second sweep meets him.
  b.places[3].origin.y = 0;
  b.gone[2] = false;
  CHECK(shot(false) == 3 && sweeps == 2);
  // One met where he is (no past of his own) needs no clear line.
  b.gone[1] = b.gone[2] = true;
  CHECK(shot(false) == 3 && sweeps == 1 && asked == -1);
  // Nobody moved: one sweep.
  b.gone[1] = b.gone[2] = false;
  b.places[1].origin.y = 0;
  CHECK(sh::antilag_shot(
            b, 0, [](int, sh::AntilagPlace&) { return false; }, [&] { return b.sweep(); },
            [](int hit) { return hit; }, [](int) { return false; }) == 1);
}

TEST(a_player_s_cl_antilag_opts_his_shots_out) {
  CHECK(sh::antilag_wanted(""));
  CHECK(sh::antilag_wanted("1"));
  CHECK(!sh::antilag_wanted("0"));
  CHECK(!sh::antilag_wanted("-1"));
  CHECK(std::string(sh::antilag_told(false)).find("server") != std::string::npos);
}
