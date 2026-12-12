// A QUAKE III ARENA FIGURE IN MOTION: a player is three models, legs, torso and head, each
// hung on a tag of the one below (morph/tags.hpp), the legs and the torso each playing a clip of
// their own from the figure's animation table. This file is the part of that which is plain
// arithmetic, so a client, a demo player and a lab pose a figure alike:
//
//   classic::Q3AnimTable table;
//   classic::read_q3_anim_table(text, &table, &why);          // the figure's animation.cfg
//   classic::Q3FigureMemory memory;                           // one a figure, kept across frames
//   const classic::Q3FigurePose pose = classic::q3_pose_figure(table, input, memory);
//   const classic::Q3FigurePlaces at = classic::q3_place_figure(pose, legs, torso, origin);
//
// - **The table** (`Q3AnimTable`) is read from text: a few settings (`footsteps` and a kind,
//   `headoffset` and three numbers, `sex` and a letter, `fixedlegs`, `fixedtorso`; any other
//   word is passed over), then, from the first word that begins with a digit, four numbers a
//   clip in the order of `Q3Anim`: its first frame, how many frames (a negative count plays
//   backwards), how many of its last frames repeat (none: it holds its last), and frames a
//   second (none: one). The legs' clips are numbered in the file as if the torso's own frames
//   stood before them; the reader takes those out. The six team gestures may be missing (each is
//   then the plain gesture). Three clips are made up after the file's: walking back crouched and
//   walking back (the forward ones played backwards) and the three of a carried flag.
// - **A part's clock** (`Q3PartClock`, `q3_run_part`) holds two frames and how much of the
//   older one still shows. A clip that starts is blended in over one frame's time; a clip with
//   no repeat that reaches its end holds there and lets the next start at once; haste plays
//   every clip half as fast again.
// - **The turn** (`Q3Swing`, `q3_swing`): the head looks exactly where the view does; the torso
//   and the legs follow only once the view has left them behind (25 and 40 degrees), faster the
//   further behind, never further than 90. Legs turn toward the way the figure moves (one of
//   eight directions), the torso a quarter as far, and three quarters of the view's pitch shows
//   in the torso. A moving figure leans into its speed. A figure that is hurt rolls its torso
//   for a fifth of a second, to one side and then the other.
// - **The pose** gives the legs' axes in the world and the torso's and head's own turns, each
//   relative to the part below; `q3_place_figure` hangs them on the models' tags.
//
// Every number is a 32-bit float worked in the order written; times are whole milliseconds.
//
// ge:summary A Quake III Arena figure: the animation table read, parts' clocks, swing, the pose
// ge:keywords q3 q3-figure animation-table animation-config read_q3_anim_table clip legs torso head
// ge:keywords q3_run_part part-clock backlerp swing q3_swing lean pain-twitch q3_pose_figure
// ge:keywords q3_place_figure tag_torso tag_head player-model haste fixedlegs fixedtorso footsteps
// ge:skill classic morph
// ge:test tests/classic_q3_figure_test.cpp
#pragma once

#include "shooters_edge/q3/defs/q3_built.hpp"

#include <array>
#include <cstdint>
#include <string>
#include <string_view>

#include "morph/model.hpp"
#include "shooters_edge/q3/defs/q3_defs.hpp"

namespace ge::classic {

// One clip of a figure's table.
struct Q3Clip {
  int32_t first = 0;     // its first frame in the part's model
  int32_t count = 0;     // frames
  int32_t repeat = 0;    // how many of its last frames go round; 0: it holds its last
  int32_t frame_ms = 0;  // a frame's time
  int32_t lead_ms = 0;   // the time it is blended in over when it starts
  bool backwards = false;
};

enum class Q3Footsteps : uint8_t { normal, boot, flesh, mech, energy };
enum class Q3Voice : uint8_t { male, female, neuter };

struct Q3AnimTable {
  std::array<Q3Clip, kQ3AnimCount> clips{};
  Q3Footsteps footsteps = Q3Footsteps::normal;
  Q3Voice voice = Q3Voice::male;
  std::array<float, 3> head_offset{};  // where the head's picture is centred on the status bar
  bool fixed_legs = false;             // the legs never turn or lean apart from the torso
  bool fixed_torso = false;            // the torso never pitches
};

// Reads a figure's table. False with `why` when the text is too long (20000 characters or
// more), holds no clip, or ends inside the clips it must list.
bool read_q3_anim_table(std::string_view text, Q3AnimTable* out, std::string* why);

// The frame of `clip` that step `step` of it shows; `held` is set when a clip with no repeat
// has run out and holds its last frame.
int32_t q3_clip_frame(const Q3Clip& clip, int32_t step, bool* held);

// A part's place in the clip it plays.
struct Q3PartClock {
  int32_t playing = -1;   // the state's animation it plays, restart mark and all; -1: none yet
  int32_t frame = 0;      // the frame it is coming to
  int32_t before = 0;     // the frame it is coming from
  int32_t frame_at = 0;   // when `frame` shows whole, ms
  int32_t before_at = 0;  // when `before` did
  int32_t clip_from = 0;  // when the clip's first frame shows whole
  float back = 0;         // how much of `before` still shows: 1 down to 0
};

// Starts the part afresh on `anim` at `now_ms`, standing on the clip's first frame.
void q3_reset_part(const Q3AnimTable& table, Q3PartClock& part, int32_t anim, int32_t now_ms);
// Brings the part to `now_ms` playing `anim` (a state's `legs_anim` or `torso_anim`); `speed` is
// 1.5 under haste.
void q3_run_part(const Q3AnimTable& table, Q3PartClock& part, int32_t anim, int32_t now_ms,
                 float speed);

// An angle that follows another only when left behind.
struct Q3Swing {
  float angle = 0;
  bool turning = false;
};
// One frame of `swing` toward `to`: it starts once more than `slack` degrees behind, turns at
// `rate` degrees a millisecond (half that when nearly there, twice when far) for `frame_ms`, and
// is never left more than `limit` behind.
void q3_swing(float to, float slack, float limit, float rate, int32_t frame_ms, Q3Swing& swing);

inline constexpr int32_t kQ3PainTwitchMs = 200;
inline constexpr float kQ3SwingRate = 0.3f;  // degrees a millisecond, the yaw's

// How a part trails the view: the angle it may lag before it starts to turn, the angle past
// which it is dragged along, and how fast it turns (degrees a millisecond).
struct Q3Trail {
  float slack, limit, rate;
};
inline constexpr Q3Trail kQ3TorsoYawTrail{25, 90, kQ3SwingRate};
inline constexpr Q3Trail kQ3LegsYawTrail{40, 90, kQ3SwingRate};
inline constexpr Q3Trail kQ3TorsoPitchTrail{15, 30, 0.1f};
// The legs' turn from the view for each of the eight ways a figure moves (forward first, round
// by eighths), in degrees; the torso takes `kQ3TorsoShare` of it, and of the view's pitch
// `kQ3TorsoPitchShare`.
inline constexpr int kQ3LegsTurnByMove[8] = {0, 22, 45, -22, 0, 22, -45, -22};
inline constexpr double kQ3TorsoShare = 0.25;
inline constexpr float kQ3TorsoPitchShare = 0.75f;
inline constexpr float kQ3LeanASpeed = 0.05f;   // degrees of lean for each unit a second
inline constexpr float kQ3PainTwitchRoll = 20;  // degrees, fading over the twitch

// What a figure remembers from frame to frame.
struct Q3FigureMemory {
  Q3PartClock legs, torso;
  Q3Swing legs_yaw, torso_yaw, torso_pitch;
  int32_t pain_at = -kQ3PainTwitchMs;  // when it was last hurt
  bool pain_side = false;
};
// The figure is hurt at `now_ms`: its torso twitches, to the other side each time.
void q3_figure_hurt(Q3FigureMemory& memory, int32_t now_ms);

// What a frame knows of a figure.
struct Q3FigureInput {
  std::array<float, 3> view{};      // pitch (down positive), yaw, roll, degrees
  std::array<float, 3> velocity{};  // units a second
  int32_t legs_anim = kQ3LegsIdle;  // the state's, restart mark and all
  int32_t torso_anim = kQ3TorsoStand;
  int32_t move_dir = 0;  // which of eight ways it moves, relative to its view (0: ahead)
  bool dead = false;
  bool haste = false;
  int32_t now_ms = 0;
  int32_t frame_ms = 0;             // since the frame before
  float swing_rate = kQ3SwingRate;  // how fast the torso and the legs turn after the view
  bool still = false;               // every part held on its first frame (a cheat to look at it)
};

using Q3Axes = std::array<std::array<float, 3>, 3>;  // forward, left, up

struct Q3FigurePose {
  Q3Axes legs{};   // in the world
  Q3Axes torso{};  // its own turn on the legs' tag
  Q3Axes head{};   // its own turn on the torso's tag
  int32_t legs_frame = 0, legs_before = 0;
  int32_t torso_frame = 0, torso_before = 0;
  float legs_back = 0, torso_back = 0;
};
Q3FigurePose q3_pose_figure(const Q3AnimTable& table, const Q3FigureInput& in,
                            Q3FigureMemory& memory);

// The three parts in the world: the legs at `origin`, the torso on the legs' `tag_torso`, the
// head on the torso's `tag_head`.
struct Q3FigurePlaces {
  morph::TagPose legs, torso, head;
};
Q3FigurePlaces q3_place_figure(const Q3FigurePose& pose, const morph::Model& legs,
                               const morph::Model& torso, const std::array<float, 3>& origin);

}  // namespace ge::classic
