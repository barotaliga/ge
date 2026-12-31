// ANOTHER GAME'S FIGURE IN QUAKE III ARENA'S WINDOW (classic remix's `cr_player`, the picture's
// `all_figures`): every player drawn as Quake's or Quake II's one-piece figure, its frames picked
// from the clips the server plays on Quake III Arena's figure of three parts.
//
//   const std::vector<Q3WornFigure> worn = q3_read_worn_figures(read);
//   const Q3WornFigure* body = q3_worn_figure(worn, picture.all_figures);
//   const Q3WornPose pose = q3_worn_pose(body->runs, legs_anim, torso_anim, clock, now_ms);
//
// - **The runs** (`q3_figure_runs`): the figure's frames cut where their names' stems change, each
//   run of a kind by classic/figure_frames.hpp's rule (stand, run, attack, pain, death, jump; a
//   crouched one none).
// - **The run played** (`q3_worn_pose`): a death of the three plays the figure's death runs in
//   turn and holds the last frame once the body lies dead; an attack plays an attack run, a jump a
//   jump run (a run where the figure has none), the legs' walks, runs, swims and steps back a run,
//   anything else a stand. Crouched, a run named `crstnd` or `crwalk` stands in where the figure
//   has one. A player with the gauntlet out plays the runs named for the axe (`ax...`) where the
//   figure has them, any other weapon the others.
// - **The clock**: ten frames a second, as both games animate their figures; a stand or a run
//   loops, anything else holds its last frame. A run starts afresh when the run changes or the
//   clip that drives it starts again.
//
// ge:summary Another game's one-piece figure in Quake III Arena's window: runs, the frame picked
// ge:keywords q3 remix cr_player all_figures worn-figure q3_worn_pose q3_figure_runs player-model
// ge:keywords mdl md2 frame-kind q3_read_worn_figures
// ge:skill render shooter classic
// ge:test tests/shooters_edge_q3_things_test.cpp
#pragma once

#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "shooters_edge/classic/figure_frames.hpp"
#include "shooters_edge/client/world/world_things.hpp"
#include "shooters_edge/games/q3/client/q3_thing_read.hpp"

namespace shooters_edge::client {

// Frames `first` to `first + count - 1` of one stem (`stem`, lower case) and its kind.
struct Q3FigureRun {
  int first = 0, count = 0;
  std::string stem;
  models::FrameKind kind = models::FrameKind::none;
};

// The figure's frames cut into runs by their names, in the figure's order.
std::vector<Q3FigureRun> q3_figure_runs(std::span<const std::string> names);

// One player's clock on a worn figure, kept between frames.
struct Q3WornClock {
  int run = -1;          // the run played (an index into the runs), -1: none yet
  int32_t driver = -1;   // the clip, restart mark and all, that started it
  int32_t start_ms = 0;  // when it started
};

// The two frames a worn figure stands between, and how much of `before` shows.
struct Q3WornPose {
  int before = 0, frame = 0;
  float back = 0;
};

// The frame `runs`' figure stands on for a player whose state plays `legs_anim` and `torso_anim`
// (restart marks and all) at `now_ms`, by the rule above.
Q3WornPose q3_worn_pose(std::span<const Q3FigureRun> runs, int32_t legs_anim, int32_t torso_anim,
                        Q3WornClock& clock, int32_t now_ms);

// One worn figure as read: its body, the weapon a Quake II figure holds beside it (its frames run
// with the body's), and its runs.
struct Q3WornFigure {
  std::string folder;  // the picture's `all_figures` that names it
  Q3Thing body, weapon;
  bool has_weapon = false;
  std::vector<Q3FigureRun> runs;
};

// Every figure Quake III Arena's players may wear (profiles/remix_arsenal.hpp's `kRemixFigures`)
// that the read's files hold.
std::vector<Q3WornFigure> q3_read_worn_figures(const ThingsRead& r);

// The figure the picture's `all_figures` names, as read; null: each player their own.
const Q3WornFigure* q3_worn_figure(const std::vector<Q3WornFigure>& figures,
                                   std::string_view folder);

}  // namespace shooters_edge::client
