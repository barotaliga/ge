// LAG COMPENSATION for any shooter's server: a player's shot is traced against the other players
// where the shooter's screen showed them, not where they are now. The trace, the bodies and the
// moment a shot was made for are the game's; what is kept of the past, how a moment is read out of
// it and the order a rewound shot goes in are here.
//
// THE HISTORY: each player keeps a ring of kAntilagSamples (server time, origin, box) samples,
// recorded after each frame (a player never recorded costs nothing). A step between two samples
// longer than any run could make (kAntilagJump units plus kAntilagSpeed units a second: a teleport,
// a respawn) starts the ring afresh, so a rewind never blends a player across a teleporter. A death
// or a return is the game's to say (`antilag_clear`), and so is a step a run could make. THE TARGET
// TIME (`antilag_target`), on a protocol whose commands name no moment: the server time of the
// frame the shooter's last packet acknowledged, plus 0.02 s (or one of his command frames, 1 /
// maxfps, when his ping is under 20 ms; a maxfps outside 20..1000 counts as 77), less `back` (the
// Quake II server's sv_antilag_interp: one frame more for the client's interpolation), never later
// than now and, with `max_back` above 0 (sv_antilag_max), never earlier than now less that; with
// `exact` (sv_antilag_exact) the acknowledged frame's own time, no lead. A PLAYER AT THE TARGET
// TIME (`antilag_place`): later than his newest sample, extrapolated from it by his velocity times
// min(gap, 0.02 s); with one sample, that sample; earlier than his oldest, the oldest; otherwise
// interpolated between the samples on either side, his box the earlier sample's (a crouch is
// rewound with him). THE MOMENT A COMMAND NAMES (`antilag_past`), on a protocol whose commands
// carry the clock the shooter's screen was drawn at: the same places, but nothing at or past the
// newest sample, where he simply is where he is. THE LEVELS (sv_antilag): 0 off; 1 the traces the
// rules mark (kAntilagMarked added to a trace's kind, or a missile with kAntilagFlag in its flags);
// 2 every line a player's shot traces, and with sv_antilag_projectiles each player's missiles in
// flight too. A player whose userinfo has `cl_antilag 0` turns it off for his own shots
// (`antilag_wanted`). A REWOUND TRACE (`antilag_rewind`, `antilag_restore`): every other live,
// spawned player (bots too) moved to his place at the target time and put back after it, in slot
// order both ways. A bot's own shots are never rewound. COVER (`antilag_shot`, sv_antilag_cover):
// whoever a rewound shot meets is hit only when the line to where he is NOW is clear too, so nobody
// is hit behind the wall he has since reached; otherwise the shot is traced once more with everyone
// where he is. The line is clear when the middle of his box or a point just under its top is
// reached (`antilag_seen_at`), so a crate as high as his waist hides nobody.
//
// `engine/net/replicate.hpp` keeps a history of its own for the engine's replication: there a
// moment is a tick of the snapshot ring and a place a row of quantized fields, here a time and a
// body with a box; the two share the idea, not a record.
//
// ge:summary Lag compensation: the players' past places, the moment a shot saw, the rewound shot
// ge:keywords antilag lag-compensation rewind hitscan history target-time extrapolate
// ge:keywords interpolate antilag_record antilag_target antilag_position lagged-trace
// ge:keywords antilag_place antilag_wanted cl_antilag sv_antilag_max sv_antilag_projectiles
// ge:keywords sv_antilag_interp teleport-reset crouch-rewind antilag_past antilag_shot
// ge:keywords antilag_rewind antilag_restore sv_antilag_cover behind-cover past-places
// ge:skill shooter net
// ge:test tests/shooter_antilag_test.cpp
#pragma once

#include <string>
#include <vector>

#include "shooter/vec.hpp"

namespace ge::shooter {

constexpr int kAntilagSamples = 128;
constexpr double kAntilagLead = 0.02;  // s added to the acknowledged frame's time
constexpr int kAntilagPlayers = 64;    // the most slots kept
constexpr float kAntilagJump = 64;     // units: a longer step between samples starts afresh...
constexpr float kAntilagSpeed = 3000;  // ...past this many units a second (above any run's)
constexpr int kAntilagMarked = 64;     // added to a trace's kind: rewind it under sv_antilag 1
constexpr int kAntilagFlag = 65536;    // in a missile's flags: its flight is rewound

struct AntilagSample {
  double time = 0;  // the server's time, s
  Vec3f origin, mins, maxs;
};

struct AntilagPlace {
  Vec3f origin, mins, maxs;
};

struct AntilagRing {
  AntilagSample samples[kAntilagSamples];
  int count = 0;
  int head = 0;  // the next sample's index
};

struct AntilagHistory {
  std::vector<AntilagRing> players;  // by slot, up to the highest recorded
};
// A slot's ring; an empty one for a slot never recorded.
const AntilagRing& antilag_ring(const AntilagHistory& h, int slot);

void antilag_record(AntilagHistory& h, int slot, double time, Vec3f origin, Vec3f mins = {},
                    Vec3f maxs = {});
void antilag_clear(AntilagHistory& h, int slot);

// The time a shooter's shot is traced at (`exact`: the acknowledged frame's own, with no lead;
// `max_back` s, above 0: no further back than that; `back` s: further back by that).
double antilag_target(double acked_frame_time, double ping_s, int maxfps, double now,
                      bool exact = false, double max_back = 0, double back = 0);

// Where a player was at `t`, and his box; false when he has no sample.
bool antilag_place(const AntilagRing& ring, double t, Vec3f velocity, AntilagPlace& out);
bool antilag_position(const AntilagRing& ring, double t, Vec3f velocity, Vec3f& out);

// The same at the moment a command names; false at or past his newest sample, or with none.
bool antilag_past(const AntilagRing& ring, double t, AntilagPlace& out);

// The players a rewind moved, with where each one is.
struct AntilagMoved {
  bool moved[kAntilagPlayers] = {};
  AntilagPlace now[kAntilagPlayers];
};

// THE BODIES, `Bodies`, a game's own (all by slot):
//
//   int count();                             the slots there are
//   bool meets(int slot);                    a live player in the world, whom a shot may meet
//   AntilagPlace at(int slot);               where he is
//   void put(int slot, const AntilagPlace&); moves him there for the traces
//
// Moves every player but `shooter` whom `then(slot, place)` gives a place; whether anyone moved.
template <class Bodies, class Then>
bool antilag_rewind(Bodies& bodies, AntilagMoved& moved, int shooter, Then&& then) {
  bool any = false;
  const int count = bodies.count() < kAntilagPlayers ? bodies.count() : kAntilagPlayers;
  for (int i = 0; i < count; i++) {
    AntilagPlace p;
    if (i == shooter || !bodies.meets(i) || !then(i, p)) continue;
    moved.now[i] = bodies.at(i);
    moved.moved[i] = any = true;
    bodies.put(i, p);
  }
  return any;
}

// Puts back whomever a rewind moved.
template <class Bodies>
void antilag_restore(Bodies& bodies, AntilagMoved& moved) {
  for (int i = 0; i < kAntilagPlayers; i++)
    if (moved.moved[i]) {
      moved.moved[i] = false;
      bodies.put(i, moved.now[i]);
    }
}

// A SHOT with everyone where the shooter saw him. `sweep()` traces it and answers the game's own
// trace; `met(trace)` is the slot of the player it ended on (-1: none); `clear(slot)`, asked with
// everyone back in place, whether the line to where he is now is clear.
template <class Bodies, class Then, class Sweep, class Met, class Clear>
auto antilag_shot(Bodies& bodies, int shooter, Then&& then, Sweep&& sweep, Met&& met,
                  Clear&& clear) {
  AntilagMoved moved;
  if (!antilag_rewind(bodies, moved, shooter, then)) return sweep();
  const auto hit = sweep();
  const int on = met(hit);
  const bool rewound = on >= 0 && on < kAntilagPlayers && moved.moved[on];
  antilag_restore(bodies, moved);
  if (!rewound || clear(on)) return hit;
  return sweep();
}

// The points of a player's box a line is tried to: one reached and he is not behind cover.
constexpr int kAntilagSeenPoints = 2;
Vec3f antilag_seen_at(const AntilagPlace& p, int i);

// Whether a player's own shots are rewound by his userinfo's `cl_antilag`: unset or above 0 yes.
bool antilag_wanted(const std::string& cl_antilag);
// The line a player reads when his `cl_antilag` turns it on or off for his shots.
const char* antilag_told(bool wanted);

}  // namespace ge::shooter
