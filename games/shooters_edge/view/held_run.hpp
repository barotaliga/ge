// A HELD WEAPON'S MOVEMENTS AT THE MOMENTS THAT MATTER: a clip of a built weapon kept as the few
// poses that draw it best, each held for its own time. Every pose holds every vertex of the
// weapon, and a game's whole set shares one GPU buffer of 128 MiB, so poses are what the set's
// size is made of: eleven weapons at a fixed 20 a second do not fit, and a shot's first tenth of a
// second still wants more of them than its slow end.
//
// - THE POSES (`key_frames`): from a clip's first and last on, the frame furthest from where the
//   blend between its neighbours would put it is kept next, until `most` are kept or none is out
//   by more than kKeyM. Where a part is, is its joint's box carried by the pose.
// - THE RUN (`held_with_runs`): the clip as PIECES in the model's clip list, one between each pose
//   and the next: the first under the clip's own name, those after it under kRunPiece. A piece is
//   an ordinary two-frame clip whose rate says how long it lasts.
// - PLAYING IT (`run_frames`, `run_s`, `run_end`): by the clip's index and the time since its
//   start, as `viewmodel::held_clip_frames` does; a clip of one piece (a game's own models) plays
//   as it always did.
// - A SET THAT STILL DOES NOT FIT (`fit_poses`): the mission packs add three or four guns to a
//   game's own, so the poses least missed, over the whole set, are left out until it does.
//
// ge:summary A held weapon's clip kept as its telling poses, uneven in time, and played back
// ge:keywords held-weapon clip keyframes key_frames held_with_runs run_frames run_s run_end pieces
// ge:keywords vertex-budget storage-buffer frames reload fire simplify fit_poses kSetBytes
// ge:skill held-weapons
// ge:test tests/shooters_edge_held_run_test.cpp
#pragma once

#include <cstdint>
#include <span>
#include <string_view>
#include <vector>

#include "assets/model.hpp"
#include "viewmodel/held.hpp"

namespace shooters_edge::view {

inline constexpr std::string_view kRunPiece = "+";  // the clip name of a run's later pieces
inline constexpr double kKeyM = 0.004;              // how far off a blended pose may be left, m
// What a game's whole set may weigh on the GPU: a vertex is kPoseVertexBytes a pose (the frames'
// buffer, engine/render/viewmodel.hpp kHeldVertexBytes), and the smallest limit we draw on is 128
// MiB.
inline constexpr size_t kSetBytes = size_t{127} << 20;
inline constexpr size_t kPoseVertexBytes = 16;

// The frames of `clip` to keep, in order, its first and last among them; at most `most` (>= 2).
std::vector<uint32_t> key_frames(const ge::assets::Model& model, const ge::assets::Clip& clip,
                                 int most);

// `model` as `viewmodel::held_with_clips` reads it, each clip kept as at most `most(name)` poses;
// `model`'s own clips are left with those frames alone.
ge::viewmodel::HeldModel held_with_runs(ge::assets::Model& model,
                                        int (*most)(std::string_view clip));

// Leaves poses out of the runs of `set` until it weighs at most `bytes`, each time the one that the
// blend between its neighbours comes nearest to; a run keeps its first and last, and a clip of one
// piece all of its frames. How many were left out.
int fit_poses(std::span<ge::viewmodel::HeldModel> set, size_t bytes = kSetBytes);

// The frames to draw `t_s` into the run that starts at clip `clip`, held at its end; false once
// it is past its end.
bool run_frames(const ge::viewmodel::HeldModel& m, int clip, double t_s, int& a, int& b, double& t);
double run_s(const ge::viewmodel::HeldModel& m, int clip);  // how long it lasts
int run_end(const ge::viewmodel::HeldModel& m, int clip);   // its last frame

}  // namespace shooters_edge::view
