// A RETURN TO CASTLE WOLFENSTEIN CHARACTER POSED: a loaded figure (rtcw_figure_load.hpp) on the
// frames its clips reach at a moment, every part hung where the game hangs it, as plain meshes a
// picture or a lab draws (positions in the figure's own space: its origin, x ahead, z up).
//
//   classic::RtcwFigurePose pose;
//   pose.legs_clip = classic::rtcw_clip_index(figure.table, "stand_pistol");
//   pose.torso_clip = pose.legs_clip;
//   pose.legs_ms = pose.torso_ms = 400;
//   classic::RtcwPosedFigure posed;
//   classic::pose_rtcw_figure(figure, pose, &posed);
//
// - **A clip's frames at a moment** (`rtcw_clip_frames`): a clip begun at 0 reaches its first
//   frame after its lead-in (`initial_ms`), then a frame every `frame_ms`. Before the first frame
//   both frames are the first. Past its frames a clip that loops goes round its last
//   `loop_frames`; one that does not holds its last frame. The pair is the frame shown last and
//   the one coming, and how far the moment is between them. The kit's part clock
//   (gen3/figure.hpp) does the counting, stepped each millisecond; this hands it the clip's
//   numbers. As in the game, no frame is waited for longer than a fifth of a second. A body of two
//   models hangs its parts by the kit's tag chain (`place_figure`).
// - **The body**: a skeletal body is posed from the legs' pair and the torso's pair at once
//   (morph/bone_model.hpp), the torso not turned against the legs; a body of two models plays the
//   legs model on the legs' pair and hangs the torso model on its `tag_torso`, turned with it.
// - **The scale**: the skin's `playerscale` (0: none) scales the legs' three axes, so every part
//   hung on them is scaled with them; the figure is then lowered by 24 units times one less the
//   scale, so a scaled figure still stands on the ground.
// - **The head** hangs on the torso's `tag_head` (on a skeletal body, the body's), on the pair
//   `head_frames` names (rtcw_figure_head.hpp moves it as the figure talks; frame 0 by default).
// - **What hangs where**: the left belt slot on the legs' `tag_bright`, the right one on
//   `tag_bleft` (the slots are named for the lines that fill them, the tags the other way round);
//   the belt on the torso's `tag_ubelt`, the back on `tag_back`, the two weapons on `tag_weapon`
//   and `tag_weapon2`; the hat and the two mouth pieces on the head's `tag_mouth`, moving with the
//   face. Each on its first frame. A tag the parent lacks hangs the piece at the parent's own
//   place.
// - **The weapon in the hand** (`RtcwFigurePose::weapon`, rtcw_figure_load.hpp) hangs on the
//   torso's `tag_weapon` (a skeletal body's), on its first frame, with the figure's scale taken
//   back off each of its axes, so a scaled figure holds a weapon of the weapon's own size. A
//   turning barrel hangs on the gun's `tag_barrel`, rolled `barrel_roll` degrees about the gun's
//   forward axis; with `flash` the flash hangs on the gun's `tag_flash`, rolled `flash_roll`
//   degrees (the game rolls it by up to ten degrees either way, at random, each frame).
// - **Armour** (`RtcwFigurePose::armour`): each plate in the form `damage` picks, on its tag of
//   the torso (a skeletal body's), on its first frame, scaled with the figure.
// - **The loper's spinner** (`RtcwFigure::spinner`): on the legs' `tag_spinner` (a skeletal
//   body's), on its first frame, turned `spinner_yaw` degrees about its up axis. It turns as the
//   clock runs (`rtcw_spinner_yaw`: 0.3 degrees a millisecond, backwards) and a dead loper's stops
//   back at its rest, as in the game.
// - **Materials**: a surface takes the material its part's skin names (the first pair naming it),
//   else none (the default); a part with no skin takes its model's own. A skeletal body is
//   dressed by the legs' skin. The surface `h_blink` (eyelids over the eyes) is drawn only while
//   the figure blinks (`RtcwFigurePose::blink`).
// - **Detail**: every part at its full level.
//
// ge:summary A Return to Castle Wolfenstein character posed at a moment: clip frames, parts hung
// ge:keywords rtcw figure pose pose_rtcw_figure rtcw_clip_frames clip frame-pair loop tag_head
// ge:keywords tag_torso playerscale accessory belt hat blink h_blink skeletal mds mesh
// ge:keywords tag_weapon held-weapon tag_flash tag_barrel muzzle-flash barrel-roll unscale
// ge:keywords loper spinner tag_spinner rtcw_spinner_yaw
// ge:skill classic morph
// ge:test tests/rtcw_figure_pose_test.cpp
#pragma once

#include "shooters_edge/games/rtcw/defs/rtcw_built.hpp"

#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "gen3/figure.hpp"
#include "gen3/lod_model.hpp"
#include "morph/bone_model.hpp"
#include "morph/model.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_anim_table.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_figure_armour.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_figure_feet.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_figure_load.hpp"

namespace ge::classic {

// Clip `clip`'s frames `ms` after it began (above).
morph::FramePair rtcw_clip_frames(const RtcwClip& clip, int32_t ms);

struct RtcwFigurePose {
  int legs_clip = -1, torso_clip = -1;  // clips of the figure's table; -1: frame 0
  int32_t legs_ms = 0, torso_ms = 0;    // since each began
  // The parts' frames as the caller's own clocks have them (defs/rtcw_figure_motion.hpp), read in
  // place of the clips when `timed`.
  bool timed = false;
  morph::FramePair legs_frames, torso_frames;
  // Each part's own turn: the legs' in the figure's space, the torso's against the legs and the
  // head's against the torso (rows: forward, left, up).
  gen3::FigureAxes legs_axes{{{1, 0, 0}, {0, 1, 0}, {0, 0, 1}}};
  gen3::FigureAxes torso_axes{{{1, 0, 0}, {0, 1, 0}, {0, 0, 1}}};
  gen3::FigureAxes head_axes{{{1, 0, 0}, {0, 1, 0}, {0, 0, 1}}};
  bool blink = false;
  morph::FramePair head_frames;            // the face's frames (rtcw_figure_head.hpp)
  const RtcwHeldWeapon* weapon = nullptr;  // nothing in the hand
  bool flash = false;
  float flash_roll = 0, barrel_roll = 0;  // degrees
  const RtcwArmour* armour = nullptr;     // a heavy cast's plates (rtcw_figure_armour.hpp)
  int32_t damage = 0;                     // the cast's damage bits
  bool bare = false;                      // its hat is off
  float spinner_yaw = 0;                  // degrees (rtcw_spinner_yaw)
  const morph::Feet* feet = nullptr;      // find_rtcw_feet's; null: nobody asks where they are
};

// The loper's spinner's turn `ms` into the game's clock, in degrees; 0 for a dead loper.
float rtcw_spinner_yaw(int32_t ms, bool dead);

// `clip` in the terms of the kit's part clock.
gen3::FigureClip rtcw_kit_clip(const RtcwClip& clip);

// One surface as drawn: its vertices in the figure's space.
struct RtcwMesh {
  std::string part;     // "body", "legs", "torso", "head", the accessory's tag, "weapon", "barrel",
                        // "flash", "armour", "spinner"
  std::string surface;  // as the model names it
  std::string material;                   // empty: the default
  std::vector<float> positions, normals;  // xyz a vertex
  std::vector<float> st;                  // two a vertex
  std::vector<uint32_t> indices;          // three a triangle
};

struct RtcwPosedFigure {
  std::vector<RtcwMesh> meshes;
  bool has_muzzle = false;  // a gun is in the hand
  float muzzle[3] = {};     // where its flash hangs, in the figure's space
  RtcwFeetAt feet;          // where they are, when the pose asked
};

// One more model among the figure's meshes, between two of its frames and standing at `at`: `part`
// names them (the player's own weapon, client/rtcw_held.hpp); dressed by `skin` when given.
void add_rtcw_model(const gen3::LodModel& model, const morph::FramePair& frames,
                    const morph::TagPose& at, std::string_view part, RtcwPosedFigure* out,
                    const morph::SkinFile* skin = nullptr);
// The weapon `pose` holds with its hand at `at`: gun, barrel and flash, and `out`'s muzzle.
void add_rtcw_held(const RtcwFigurePose& pose, const morph::TagPose& at, RtcwPosedFigure* out);

void pose_rtcw_figure(const RtcwFigure& figure, const RtcwFigurePose& pose, RtcwPosedFigure* out);

// Where the joints named `tags` of a figure in that pose are, in the figure's space: one row a
// name, `has` false where the figure lacks it.
struct RtcwJointAt {
  bool has = false;
  float at[3] = {};
  gen3::FigureAxes axes{};
};
std::vector<RtcwJointAt> rtcw_figure_joints(const RtcwFigure& figure, const RtcwFigurePose& pose,
                                            std::span<const std::string_view> tags);

}  // namespace ge::classic
