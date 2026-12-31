// ANOTHER GAME'S FIGURE WORN BY A PLAYER HERE (classic remix's `cr_player`, the picture's
// `all_figures`): Quake's or Quake II's man of one piece, or Quake III Arena's of three, posed
// off what this game tells of the player it stands for.
//
//   const RtcwWornDoing does = rtcw_worn_doing(told, motion, legs_clip, now_ms);
//   pose_rtcw_worn(figure, {.told = &told, .does = does, .pose = &pose, .now_ms = now_ms},
//                  clock, &posed);   // in place of the player's own `RtcwPosedFigure`
//
// - **What it does** (`rtcw_worn_doing`): dead before all else; fires while the trigger is held and
//   for half a second after a shot; flinches for four tenths after a hurt; and its feet jump, run
//   or stand as this game's own clip for the legs is meant.
// - **A man of one piece** has his frames cut into runs where their names' stems change
//   (`rtcw_worn_runs`), and plays the run that suits: by its kind, by what he holds (Quake's axe,
//   shot, nail, rocket and lightning runs), crouched ones (`cr...`) while he crouches if he has
//   any. Ten frames a second, each run eased into over one frame; standing, running and firing go
//   round, all else holds its last frame. He faces the way the player looks.
// - **A man of three pieces** plays his own table's clips on legs and torso, turned as this game
//   turns its player's, with the gun the player holds on his torso's tag.
// - **A body** falls one way of those its figure has, and lies at once when it is met dead.
// - **Size**: these men are 56 units tall and this game's 72, so they are drawn as much larger,
//   feet where they were: what is seen is what can be hit.
// - **Sides**: `side` 1 is dressed red (the Axis), 2 blue (the Allies), 0 as the figure comes. The
//   body this game tells of names a match's class, not its side: the look's model tells that.
//
// ge:summary Quake's, Quake II's or Quake III Arena's figure posed in place of a player's own
// ge:keywords rtcw classic-remix cr_player all_figures worn-figure rtcwwornfigure rtcw_worn_doing
// ge:keywords rtcw_worn_runs pose_rtcw_worn frame-run stance side red blue player-model
// ge:skill render classic
// ge:test tests/rtcw_worn_figure_test.cpp
#pragma once

#include "shooters_edge/games/rtcw/defs/rtcw_built.hpp"

#include <array>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "gen3/figure.hpp"
#include "gen3/lod_model.hpp"
#include "morph/skin_file.hpp"
#include "shooters_edge/classic/figure_frames.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_figure_motion.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_figure_pose.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_move.hpp"
#if SE_BUILT_Q3
#include "shooters_edge/games/q3/defs/q3_figure.hpp"
#endif

namespace shooters_edge::client {

// This game's body's height over that of the older games' (theirs -24 to 32).
inline constexpr float kRtcwWornScale = (ge::classic::kRtcwBoxHigh - ge::classic::kRtcwBoxLow) / 56;

struct RtcwWornRun {
  int32_t first = 0, count = 0;
  std::string stem;  // the frames' name without its number, lower case
  models::FrameKind kind = models::FrameKind::none;
  bool crouched = false;
};
std::vector<RtcwWornRun> rtcw_worn_runs(std::span<const std::string> names);

struct RtcwWornDoing {
  models::FrameKind feet = models::FrameKind::stand;  // stand, run or jump
  models::FrameKind acts = models::FrameKind::none;   // death, attack or pain
  bool crouched = false, walks = false, backwards = false, swims = false;
  int32_t variant = 0;  // which of several deaths
};
// `legs` is the clip this game plays on the player's own legs; null: only the speed tells.
RtcwWornDoing rtcw_worn_doing(const ge::classic::RtcwFigureTold& told,
                              const ge::classic::RtcwFigureMotion& motion,
                              const ge::classic::RtcwClip* legs, int32_t now_ms);

// How a weapon of that name (a worn weapon's, or a gun's model's) is held, as the stem of the
// attack runs that suit it: "ax", "nail", "rock", "light" or "shot".
std::string_view rtcw_worn_stance(std::string_view weapon);

inline constexpr size_t kRtcwWornSides = 3;  // none, red, blue
// The side a player's own look ("multi_axis/redmedic1/redmedic1") is of; 0 in the campaign.
int32_t rtcw_worn_side(std::string_view look);

struct RtcwWornFigure {
  std::string folder;               // the picture's `all_figures` that names it
  ge::gen3::LodModel body, weapon;  // of one piece, and what he always carries
  std::vector<RtcwWornRun> runs;    // the body's; none: it is of three pieces
  ge::morph::Feet feet;             // of the body, or of the legs
  std::array<ge::morph::SkinFile, kRtcwWornSides> dress;
#if SE_BUILT_Q3
  ge::gen3::LodModel legs, torso, head;
  ge::classic::Q3AnimTable table;
  struct Dress {
    ge::morph::SkinFile legs, torso, head;
  };
  std::array<Dress, kRtcwWornSides> dressed;
#endif
};

// One player's place in what his figure plays, kept from frame to frame.
struct RtcwWornClock {
  int32_t seen_ms = -1;
  int32_t run = -1, from_ms = 0;  // the run played and when it began
  int32_t left = 0, at = 0;       // the frame it was eased from, and the one shown last
  int32_t shot_ms = -1;           // the shot the torso last answered
  bool again = false;             // turned over at each: the clip starts anew
  int32_t fall = -1;              // which death it dies; -1: it lives
  bool lay = false;               // it was dead when first met
  ge::gen3::PartClock legs, torso;
};

struct RtcwWornAsk {
  const ge::classic::RtcwFigureTold* told = nullptr;
  RtcwWornDoing does = {};
  const ge::classic::RtcwFigurePose* pose = nullptr;  // this game's: turns, weapon, flash
  std::string_view stance = "shot";
  float gun_scale = 1;
  int32_t side = 0;
  int32_t shot_ms = -1;
  int32_t now_ms = 0;
};
void pose_rtcw_worn(const RtcwWornFigure& figure, const RtcwWornAsk& ask, RtcwWornClock& clock,
                    ge::classic::RtcwPosedFigure* out);

}  // namespace shooters_edge::client
