// A RECORDED GAME DRAWN BETWEEN ITS FRAMES, so a played demo is smooth whatever the rate it was
// recorded at and the rate it is drawn at (a 60 Hz display, a 30 fps video). Without it each
// picture shows the newest frame read: a recording's 77 frames a second fall unevenly on 60 or 30
// pictures, and a player whose packets reached the server unevenly jumps from frame to frame.
//
// ONE FRAME BEHIND: the playback reads a frame once its clock has passed the frame before it
// (timedemo.hpp's `playdemo_step`, demo_video.hpp's frame clock), so it always holds two: `from`
// (the frame before the last read, time t0) and `to` (the last, t1), the clock between them. A
// picture shows the demo at `f = (clock - t0) / (t1 - t0)`, held to 0..1.
//
// THE RULES (`lerp_player`, `lerp_entity`):
//
// | What | Drawn between | Drawn at `to` when |
// | --- | --- | --- |
// | a player (client, multiview) | origin straight, angles the shortest way round | missing from
// either frame; moved more than `kPlayerSnapUnits`; a corpse come alive (a respawn); gibbed in `to`
// and not a corpse in `from`; his view set by the server in `to` (the angles alone) | | an entity
// (every format) | origin straight, angles the shortest way round | missing from either frame;
// another model; moved more than `kEntitySnapUnits` | | the view | the eye rides the tracked
// entity's in-between origin; the angles turn the shortest way | the level's intermission; another
// player tracked; the view set by the server in `to` (angles); Quake II's teleport toggle flipped
// (the eye, angles and field of view; the others still between) | | the clock | | the two frames
// more than `kMostLerpGap` apart (a stall: `to` as read), a level's start, a seek |
//
// THE CURVE (`DemoLerp::curve`, `demo_lerp 2`): a straight line between two frames changes speed
// at every frame, which shows as a tick in a turn or a run at a recording of ten or twenty frames
// a second. So a move runs on a cubic through the two frames' places whose pace at each is the
// mean of the spans either side of it (`lerp_knot`, `lerp_curve`): the speed runs on across the
// frames. That takes the frame before `from` (`before`) and the frame after `to` (`next`, which
// the playback reads ahead from a copy of the reader, timedemo.hpp's `demo_peek`; where there is
// none, a live broadcast's newest frame, the move arrives at its own pace). It never passes a
// frame's place nor runs back: a move that stops or turns round is as sharp as it was played.
// Two frames less than `kLeastCurveSpan` apart are drawn straight. `demo_lerp 1` keeps the
// straight line throughout, as the classic clients draw a demo.
//
// A STEADY CLOCK (`SteadyClock`, under the curve): a client's recording stamps each frame with the
// time its packet came, kept in 32 bits: hours into a server's day that is a grid of 4 ms, on top
// of the network's own unevenness, so frames 13 ms apart read as 12 and 16 by turns and everything
// drawn between them changes speed at each. The playback (timedemo.hpp) runs such a recording on a
// clock that follows the stamps slowly (`steady_step`): each frame's time is the last one's plus
// the pace, both pulled a little towards the stamp, and a stamp more than `kSteadyMost` off (a
// stall, a seek) is taken as read.
//
// A PLAYER'S OWN CLOCK (`DemoPose::own`, under the curve): the server moves a player when his own
// commands come and sends where he stood after the last one, so between two frames he has moved
// for one command, two or none, whatever the time between the frames. Where the recording carries
// his velocity (a client's), how long he moved is read back from it: the way he went along his
// velocity, over its speed. Each frame's place then has its own time, the frame's plus `own` (the
// moved time over the frame's, summed, eased back to none and held under `kOwnMost`), and a
// picture draws him between the two of the four frames held whose own times it lies between. A
// player slower than `kOwnLeastSpeed` or not moved at all eases back to the frames' clock.
//
// A STRIDE: a thing that is not a player and stood still through the frame before (a walking
// monster, which the program moves a stride at a time, ten a second, while a recording holds 72
// frames a second) is drawn over the time since its last move instead of between two frames 14 ms
// apart (`DemoLerp::strides`, r_lerpmove): from where it was drawn, the same pace rule as a model's
// frame (model_lerp.hpp's `frame_pace`). Every rule that snaps an entity ends its stride too.
//
// A format's module draws its own view of the frame between too (`ClientModule::view_between`:
// Quake III Arena's scene of figures, items and shots).
//
// What is not drawn between: a model's animation frame (one frame drawn), the statics, the stats
// and the HUD, the sounds and effects (they belong to the frame that carried them).
//
// The state drawn (`DemoLerp::drawn`) is the last frame read with its moving parts replaced: the
// reader's own state is never written, since the next frame's deltas are read against it.
//
// ge:summary A demo drawn between its last two frames: players, entities and the view interpolated
// ge:keywords demo interpolation lerp smooth smoothing jerky stutter multiview mvd playdemo
// ge:keywords demovideo between-frames one-frame-behind teleport snap respawn gib setangle
// ge:keywords lerp_frame lerp_at lerp_angle lerp_player lerp_entity demo_lerp shortest-angle
// ge:keywords steady-clock steady_step own-clock player-velocity packet-jitter time-stamp judder
// ge:skill shooter replay
// ge:test tests/shooters_edge_demo_lerp_test.cpp
#pragma once

#include <array>
#include <memory>
#include <vector>

#include "shooters_edge/client/demo.hpp"
#include "shooters_edge/client/model_lerp.hpp"

namespace shooters_edge::client {

inline constexpr float kPlayerSnapUnits = 150;  // a player moving farther in a frame: not between
inline constexpr float kEntitySnapUnits = 200;  // an entity moving farther in a frame: not between
inline constexpr double kMostLerpGap = 0.25;    // frames further apart are not drawn between, s
// Frames closer than this are drawn straight: at fifty a second and more the line's change of
// speed is too small to see, and a curve would follow the jitter of when each packet came.
inline constexpr double kLeastCurveSpan = 0.02;
inline constexpr double kSteadyMost = 0.05;  // a stamp further off the steady clock resets it, s
inline constexpr double kSteadyPull = 0.1;   // how much of a stamp's error the clock takes up
inline constexpr double kSteadyPace = 0.02;  // and how much of it the pace does
inline constexpr float kOwnMost = 0.016f;    // a player's own clock stays this near the frames', s
inline constexpr float kOwnEase = 0.85f;     // what a frame keeps of the own clock's lead
inline constexpr float kOwnLeastSpeed = 50;  // slower players are on the frames' clock, units/s

// The clock a client's recording is played on (A STEADY CLOCK).
struct SteadyClock {
  double time = -1;  // the last frame's time on it, s (-1: none yet)
  double read = -1;  // that frame's stamp
  double pace = 0;   // the time from frame to frame, s (0: not known yet)
};
// The time on `c` of the frame stamped `read`, `c` moved on to it.
double steady_step(SteadyClock& c, double read);
// The same, `c` left where it stands (the frame read ahead).
inline double steady_peek(SteadyClock c, double read) { return steady_step(c, read); }

// What one frame left that moves: the time, the view, the players and entities.
struct DemoPose {
  double time = 0;  // the demo's own clock, s (the playback's steady one where it keeps one)
  int levels = 0, player = -1;
  bool intermission = false;
  uint32_t set_angles = 0;
  sh::Vec3f eye, angles;
  sh::Vec3f velocity;  // the player's, when `velocity_read` (drawn between, as the eye is)
  bool velocity_read = false;
  float fov = 0;              // Quake II's field of view sent (drawn between, as a zoom eases in)
  bool teleport_bit = false;  // Quake II's view toggle (DemoState::teleport_bit)
  std::vector<DemoEntity> entities, players;
  // The players' velocities read (DemoState's), and each one's own clock at this frame: what his
  // place's time is ahead of `time`, s (A PLAYER'S OWN CLOCK; 0 without).
  std::array<sh::Vec3f, 32> player_velocity{};
  uint32_t player_velocity_read = 0;
  std::array<float, 32> own{};
  std::shared_ptr<const DemoModuleView> view;  // the format's module's own of the frame
};

// An entity's stride (the rule above), by its number.
struct DemoStride {
  double moved = -1;      // the frame time it last moved in, s
  bool stepping = false;  // drawn over its stride's time from `origin`, `angles`
  sh::Vec3f origin, angles;
  double at = 0, span = kFrameSpan;  // the stride's start and length on the demo's clock, s
};

struct DemoLerp {
  bool strides = true;  // draw a still thing's moves over their time (r_lerpmove)
  bool curve = true;    // the curve through the frames either side (`demo_lerp 2`; false: straight)
  std::vector<DemoStride> stride;
  DemoPose before;       // the frame before `from`
  DemoPose next;         // the frame after `to`, read ahead (`lerp_ahead`)
  bool ahead = false;    // `next` may be drawn towards (false: none read, another level, a gap)
  DemoPose from, to;     // the frame before the last read, and the last
  bool between = false;  // `from` may be drawn from (false: a level's first frame, a seek)
  bool before_between = false;  // `before` may be drawn from: `between` as the last frame had it
  DemoState drawn;              // the last `lerp_at`'s
  double f = 1;                 // the last `lerp_at`'s fraction (1: `to` as read)
  int snapped = 0;              // the last `lerp_at`'s players and entities drawn at `to` by a rule
  // The module's own view drawn between (client_module.hpp's `view_between`), used again.
  std::shared_ptr<DemoModuleView> view_drawn;
};

// The frame just read into `s` kept as `to` (the last `to` becomes `from`). `cut` (a seek) or a
// new level starts over: the next picture shows `to` as read. `time` is the frame's time on the
// playback's clock (under 0: the state's own).
void lerp_frame(DemoLerp& l, const DemoState& s, bool cut = false, double time = -1);
// `s` (the last frame read, which `lerp_frame` kept) as it stands at `time` on the demo's clock:
// `l.drawn`, its players, entities, eye and angles between `from` and `to`.
const DemoState& lerp_at(DemoLerp& l, const DemoState& s, double time);

// The fraction a picture at `time` stands between `from` and `to` (1 when they are not to be drawn
// between: a cut, a gap over `kMostLerpGap`, time not moving forward).
double lerp_fraction(const DemoLerp& l, double time);
// `a` to `b` by `f`, degrees, the shortest way round (180 apart: the other way round from `a`).
float lerp_angle(float a, float b, float f);
// The frame after the last one kept, read ahead into `s` (a copy of the reader's state): `next`.
// The next `lerp_frame` forgets it. `time` as `lerp_frame`'s.
void lerp_ahead(DemoLerp& l, const DemoState& s, double time = -1);
// The pace at a frame, as a move over the span after it: `came` is the move over the span before,
// `goes` the move over the span after, `k` the after span's length over the before's. The spans'
// mean, held under three times the smaller so the curve never runs back; 0 when the two disagree
// in direction or either stands.
float lerp_knot(float came, float goes, float k);
// How far from `a` a picture at `f` stands on the cubic that leaves at pace `leave`, moves `move`
// over the span and arrives at pace `arrive` (all as moves over this span).
float lerp_curve(float f, float leave, float move, float arrive);
// One player between two frames by the rules above; `angles` false keeps `b`'s angles (his view
// was set). True when drawn between, false when drawn at `b`. With `before` (the frame before
// `a`'s) and `next` (the one after `b`'s) he is on the curve through those he glides out of and
// into; `k` holds the spans' ratios.
bool lerp_player(const DemoEntity& a, const DemoEntity& b, float f, bool angles, DemoEntity& out,
                 const DemoEntity* before = nullptr, const DemoEntity* next = nullptr,
                 const LerpSpans& k = {});
// One entity between two frames by the rules above. True when drawn between.
bool lerp_entity(const DemoEntity& a, const DemoEntity& b, float f, DemoEntity& out,
                 const DemoEntity* before = nullptr, const DemoEntity* next = nullptr,
                 const LerpSpans& k = {});

}  // namespace shooters_edge::client
