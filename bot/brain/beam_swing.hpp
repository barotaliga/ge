// A BEAM THAT SWINGS (`swing_note`, `swings_hold`): a laser aimed at something that moves, round
// and round over a floor plate say (boss1's two, a thousand health a touch), is timed as a person
// times a trap that goes in and out:
//
// - HE WATCHES IT: where its end has been is kept for a few rounds, and once it comes by a place it
//   was at before, going the same way, he knows its beat and where it will be. Until then every
//   place it has been is no place for him.
// - HE GOES WHEN IT IS GONE BY: the way his keys take him is gone over ahead, step by step with the
//   beam, and taken when the two never meet; else he waits short of it, and where standing is no
//   good either he steps out of its way, the way he was going first.
//
// It shuts no way (`beam_links`): there is always a moment for it.
//
// ge:summary A laser that swings: watched for its beat, waited for, and stepped past behind it
// ge:keywords laser beam swing sweep circling timing swing_note swings_hold swing_meets boss1 plate
// ge:skill shooterbots bots
// ge:test tests/bot_beams_test.cpp
#pragma once

#include <vector>

#include "bot/brain/bot_view.hpp"
#include "shooter/usercmd.hpp"

namespace ge::shooterbots {

struct SeenBeams;

// Where the far end of one swinging beam has been, oldest first.
struct SwingBeam {
  struct Place {
    double t = 0;
    ge::shooter::Vec3f to;
  };
  int ent = -1;
  ge::shooter::Vec3f from;  // where it comes out: that end stays
  std::vector<Place> been;
  double at = 0;      // last seen, s
  double beat_s = 0;  // one round of it; 0: not known yet
};

// Notes that beam `ent`, from `from`, ends at `to` at time `t`; `moved`: its end was seen
// elsewhere before. Whether it is one that swings.
bool swing_note(std::vector<SwingBeam>& swings, int ent, ge::shooter::Vec3f from,
                ge::shooter::Vec3f to, double t, bool moved);
// Where the end of `b` will be at `t` (its beat known).
ge::shooter::Vec3f swing_end(const SwingBeam& b, double t);
// Whether player `me`, walking with the keys of `cmd` from time `t`, meets a swinging beam soon.
bool swing_meets(const SeenBeams& seen, const BotView& s, int me, double t,
                 const ge::shooter::MoveCmd& cmd);
// The keys that would walk player `me` into a swinging beam changed for ones that do not. Whether
// they were.
bool swings_hold(const SeenBeams& seen, const BotView& s, int me, double t,
                 ge::shooter::MoveCmd& cmd);

}  // namespace ge::shooterbots
