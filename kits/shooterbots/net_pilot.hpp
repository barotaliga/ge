// THE NET AT A BOT'S HANDS: a net trained on people's recordings (net.hpp, net_view.hpp) moves a
// bot along the route its own pilot planned (pilot.hpp), as people move: the pilot still decides
// WHERE (the route, its goals, the fight's), the net HOW (the keys, the jumps, the turns).
//
// THE GOALS (`net_goals`): the route ahead as the pilot would walk it (`pilot_path`), the first
// points on it `kNetGoalNear` and `kNetGoalFar` units in a straight line from the bot: the same
// rule the training rows' goals were made by (demo_rows.hpp), so the net is asked what it learnt.
//
// THE HANDS (`net_pilot_step`): every `kNetDecide` commands (about `kNetTurnS`) the net is run on
// the bot's view and its picks DRAWN by their odds (`net_draw`, off the bot's own seed), then held
// between, as a person's keys are; the view turns at a rate EASED toward the drawn one (over about
// `kNetTurnEaseS`, so a new decision bends the turn rather than snapping it, as a hand on a mouse
// does; `NetPilot::turn_ease_s` 0 snaps). Jump is the
// net's; attack never is (what is fired at, and when, stays the fighter's).
//
// THE PILOT'S TURN (`net_pilot_wants`): the net drives only while the pilot walks, strafes or hops
// along the ground's links; a planned jump over a gap, a lift, water, a blast jump, an arrival, a
// fight's view (the aim) and a route with no points ahead are the pilot's, as before. And when the
// net STALLS (over `kNetStallS` the bot ends up less than `kNetStallUnits` from where it began,
// the route still running on), the pilot takes over for `kNetBackS`, counted as a hand-back.
//
// Deterministic: floats, core's libm, the bot's own random stream; allocation-free after the first
// command (the scratch and the view are kept).
//
// ge:summary The net at a bot's hands: the pilot's route as goals, the net's drawn keys and turns
// ge:keywords net-pilot net_pilot_step net_goals hand-back stall bot-ml imitation route goals
// ge:keywords trained-bot behaviour-cloning drawn-picks sv_botnet
// ge:skill shooterbots bots
// ge:test tests/shooterbots_net_pilot_test.cpp
#pragma once

#include <array>
#include <cstdint>
#include <memory>
#include <span>

#include "core/prng.hpp"
#include "shooter/pmove.hpp"
#include "shooterbots/net.hpp"
#include "shooterbots/net_view.hpp"
#include "shooterbots/pilot.hpp"

#include "shooterbots/kit.hpp"

namespace ge::shooterbots {

inline constexpr int kNetDecide = 8;           // commands a decision is held (13 ms each)
inline constexpr double kNetStallS = 1.5;      // a stall is judged over this long, s
inline constexpr float kNetStallUnits = 64;    // moved less than this in it: a stall
inline constexpr double kNetBackS = 2.0;       // the pilot's after a stall, s
inline constexpr float kNetKey = 400;          // a key's axis, as a client's run key sends
inline constexpr double kNetTurnEaseS = 0.05;  // the turn rate's ease toward a new pick, s
inline constexpr float kNetPitchLow = -70, kNetPitchHigh = 80;  // the view's pitch kept in, degrees

struct NetPilotStats {
  int64_t commands = 0;     // asked
  int64_t driven = 0;       // of them, driven by the net
  int64_t decisions = 0;    // the net run
  int32_t hand_backs = 0;   // stalls the pilot took over from
  int64_t weapon_asks = 0;  // the weapon asked of it (`net_pilot_weapon`)
};

struct NetPilot {
  std::shared_ptr<const Net> net;  // null: off, the pilot alone
  NetScratch scratch;
  std::array<float, kNetInputs> view{};
  std::array<float, kNetOutputs> scores{};
  core::Rng rng{1};
  NetAction held;
  int held_left = 0;  // commands the held action still runs
  double turn_ease_s = kNetTurnEaseS;
  double yaw_rate = 0, pitch_rate = 0;  // the turn now, eased toward the held one, degrees/s
  bool driving = false;                 // the last command was the net's
  float yaw = 0, pitch = 0;
  double clock = 0;       // the commands' own time, s
  bool stalling = false;  // a stall's window is open
  double stall_from = 0;  // when it began
  Vec3f stall_at;         // and where the bot stood then
  double back_until = 0;  // the pilot's until then
  NetMatch match;         // the match round the bot, as its game tells it (unknown: not told)
  NetArms arms;
  NetTalk talk;    // what its mates last said (`net_hear`), on the clock of `now`
  double now = 0;  // what the bot carries, as its game tells it (unknown: not told)
  NetPilotStats stats;
};

// `p` set to drive with `net` (null: off), its draws off `seed`.
void net_pilot_init(NetPilot& p, std::shared_ptr<const Net> net, uint32_t seed);

// The two goals on `path` (the route ahead, from the bot at `at`); false when the path holds none
// past the bot. A path that ends nearer than a goal's reach gives its end.
bool net_goals(std::span<const Vec3f> path, Vec3f at, Vec3f& near, Vec3f& far);

// Whether the net may drive in the pilot's mode `m` (the ground's walks, strafes and hops).
bool net_pilot_mode(PilotMode m);

// The net's command over the pilot's `cmd` (`msec` long) for a bot at `origin` moving at
// `velocity` in `world`, along `path`, its view now `yaw` and `pitch`; `pilot_turn` false when the
// pilot must drive (its mode, an aim). True: `cmd`'s angles, axes and jump are the net's (other
// buttons and the impulse kept); false: `cmd` is the pilot's, untouched.
bool net_pilot_step(NetPilot& p, const MoveWorld& world, Vec3f origin, Vec3f velocity,
                    std::span<const Vec3f> path, float yaw, float pitch, bool pilot_turn, int msec,
                    MoveCmd& cmd);

// THE WEAPON (`net_pilot_weapon`): the weapon slot the net's fire head would fire with here,
// among those in `ready` (bit k for slot k, 1..8: carried and loaded), 0 when it names none. Run
// whether or not the net has the keys (a fight's aim is the fighter's, its weapon may be the
// net's); the held keys and the turn are untouched. The goals are the route's as for the keys
// (none: here).
int net_pilot_weapon(NetPilot& p, const MoveWorld& world, Vec3f origin, Vec3f velocity,
                     std::span<const Vec3f> path, float yaw, float pitch, uint32_t ready);

}  // namespace ge::shooterbots
