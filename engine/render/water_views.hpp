// WHICH WATER GETS THE GAME'S PICTURES (docs/water.md § A game's own views). A game draws its world
// again for a surface of water: a planar mirror and, for an eye under it, the view up through it
// (`WaterViews`). Each costs a pass over the world, so only the surfaces that fill the view have
// them. A map's water is seldom one box: a pool cut in rectangles round its pillars, a flooded
// tunnel that opens into a pool a step higher, two pools seen through one door. So the choice is by
// WHAT IS SEEN, never by which box the eye is in or near:
//
// - LEVELS, NOT BOXES. Bodies at one level are one surface: one plane mirrors them all, and the
// view
//   up is shared by those that lie together (`kWaterJoin`).
// - BY THE SHARE OF THE SCREEN their tops cover, as drawn on it, and only where the last frames
//   proved that they show: each body's surface is drawn under an occlusion query, answered a few
//   frames late (`ask_shows`). The roof of a flooded tunnel is a level like any other to its box
//   and never shows a pixel, nor does a pool behind a wall: neither takes a picture from the
//   surface that does, or costs one.
// - TWO AT ONCE (`kWaterViewSets`), the second only while it is worth its pass; a level keeps its
//   picture until another is clearly larger.
// - NEVER A JUMP. A surface that has been on the screen without its picture has it faded in over
//   `kWaterViewFade` s, and out again (`share`); one that comes on the screen with it has it whole.
//
// THE NET OF LIGHT under an eye in the water is one level's too (`net_body`): the nearest whose
// surface is open, dimmed to nothing before another's takes over (`net_share`).
//
// A game: `pick_water_views` once a frame with the frame's view, each pick's pictures drawn as for
// a lone pool, handed in by `set_water_views(device, water, set, views)` when they are of another
// body or made anew, and `set_water_up_view(water, matrix, set)`; then `prepare_water` with the
// same view and eye. A game that never picks keeps the one set it hands in, whole.
//
// ge:summary Which surfaces of water a game draws its mirror and view up for, by what is seen
// ge:keywords render water water-views planar-mirror view-up joined-pools stepped-water flooded
// ge:keywords tunnel occlusion-query fade share pick_water_views choose_water_views water_on_screen
// ge:keywords net_body one-surface many-bodies
// ge:skill render water
// ge:test tests/render_water_views_test.cpp
#pragma once

#include <array>
#include <cstdint>
#include <memory>
#include <span>
#include <vector>

#include "gpu/device.hpp"
#include "render/view.hpp"

namespace ge::render {

struct Water;

inline constexpr int kWaterViewSets = 2;         // the levels with pictures of their own at once
inline constexpr double kWaterViewFade = 0.3;    // s: a picture's fade
inline constexpr double kWaterJoin = 4;          // m between two boxes of a level that lie together
inline constexpr double kWaterSameLevel = 0.01;  // m between two levels that are one plane

// A game's own pictures of the world for one level of water (`set_water_views`): THE MIRROR, the
// world drawn again reflected in the body's level (the screen's own uv; colour in rgb, alpha 0
// where it shows the sky or nothing), with its depth (as the frame's view_proj mirrored writes it;
// the distance to a mirrored point is the distance along the reflected ray), seen from over the
// surface or, the eye under it, of the water below it; and THE VIEW UP (the eye under the body),
// the world over the level drawn from the surface straight over the eye looking straight up, by
// `up_view_proj` (relative to that point, world to clip), alpha 0 where it shows the sky, with its
// depth (`up_depth`, the near plane kWaterUpNear m).
struct WaterViews {
  int body = -1;       // the body they are of; -1: none
  bool below = false;  // the mirror is of the water under the level (the eye is under it)
  // m: the level the mirror lies in; every body at this level (within a centimetre: a pool a bridge
  // splits into two) reads it, since one plane mirrors them all.
  double level = 0;
  bool has_mirror = false, has_up = false;
  wgpu::TextureView mirror, mirror_depth, up;
  // The view up's depth, as its camera writes it (reversed, no far plane: `near / height` over
  // the level, 0 for the sky): the bent rays out of the window are marched against it.
  wgpu::TextureView up_depth;
  float up_view_proj[16] = {};
};

// What the game draws this frame for one set: `body`'s mirror and, where `wants_view_up`, its view
// up; -1: nothing.
struct WaterPick {
  int body = -1;
  bool below = false;  // the eye is under the surface
  double share = 0;    // how much of the picture the surface shows, the rest marched on the screen
};
using WaterPicks = std::array<WaterPick, kWaterViewSets>;

// One level that could have pictures, as `choose_water_views` weighs it.
struct WaterFace {
  double level = 0;
  double area = 0;    // the share of the screen its tops cover
  bool shows = true;  // a pixel of it was drawn in the last frames, or it is not known yet
  int body = -1;      // the body its pictures are drawn of
  bool below = false;
};

// The sets as they stand between frames, and how long each level has been seen without one.
struct WaterChoice {
  struct Set {
    WaterPick pick;
    double level = 0;
    bool leaving = false;
  };
  std::array<Set, kWaterViewSets> sets;
  struct Bare {
    double level = 0, seconds = 0;
  };
  std::vector<Bare> bare;
};
// The sets after `dt` s with these levels in view; `cut`: the first frame, or a clock that jumped,
// so nothing fades.
void choose_water_views(WaterChoice& choice, std::span<const WaterFace> faces, double dt, bool cut);

// The share of the screen (0..1) a level rectangle `box` (x0, z0, x1, z1, m) at `level` covers.
double water_on_screen(const CameraMatrices& cam, const double eye[3], const double box[4],
                       double level);

inline constexpr uint32_t kWaterAsked = 256;  // bodies asked about; one past them is taken to show

// The choice kept by a Water, and the answers on their way back.
struct WaterViewPicker {
  bool on = false;  // the game picks (`pick_water_views` has run)
  WaterChoice choice;
  double last_s = 0;
  enum class Shows : uint8_t { unknown, yes, no };
  struct Body {
    Shows shows = Shows::unknown;
    // The last answer, kept while it is out of view: `no` for a flooded passage's roof.
    Shows open = Shows::unknown;
    double seen_s = -1e300;  // when a pixel of it last showed
    double area = 0;         // this frame's: the share of the screen its top covers
  };
  std::vector<Body> bodies;
  int net_body = -1;     // the body whose surface lights what stands in the water
  double net_share = 1;  // how much of its net, 0..1
  wgpu::QuerySet queries;
  wgpu::Buffer passed;
  struct Answers {
    struct Slot {
      enum State : uint8_t { empty, copied, mapping, ready, failed };
      wgpu::Buffer buffer;
      std::vector<bool> asked;
      State state = empty;
    };
    Slot slots[4];
  };
  std::shared_ptr<Answers> answers;
};

// This frame's picks for the camera `view` (the frame's own) on the targets' screen, `eye_in` as
// `prepare_water` takes it.
WaterPicks pick_water_views(gpu::Device& device, Water& water, const FrameView& view, int eye_in);

// Whether a pick's view up is to be drawn: the eye is under its surface, and the water has a window
// (WaterQuality::window) to see it through.
bool wants_view_up(const Water& water, const WaterPick& pick);

// The set a body reads its mirror from, -1 none; with `up`, its view up.
int water_view_set(const Water& water, int body, bool up);

// In a pass whose occlusion queries are the picker's: begins body `index`'s (false: it is not asked
// about, and nothing is to be ended). `send_shows`, after the frame's water passes: the answers of
// the bodies `asked` about sent back.
bool ask_shows(const WaterViewPicker& picker, wgpu::RenderPassEncoder& pass, size_t index);
void send_shows(const WaterViewPicker& picker, wgpu::CommandEncoder& encoder,
                const std::vector<bool>& asked);

}  // namespace ge::render
