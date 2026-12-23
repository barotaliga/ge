// LAMP GLOWS (docs/rendering.md § Lamp glows): the soft light an eye makes of a lamp it looks at,
// laid whole over the picture for each lamp in view, which comes up and dies away as something
// comes between the lamp and the eye. It lights nothing: a lamp's light on the world is
// render/lights.hpp's.
//
// - WHAT A GAME HANDS IN each frame: the lamps near the eye (`Glow`: a key that is the same from
//   frame to frame, a place, a colour, a size), what stands in the way (`GlowSight`: the world's
//   own line test and the bodies' boxes) and its numbers (`GlowLaw`).
// - HOW BIG (`glow_share`): a share of the picture's width, one part the lamp's own at any
//   distance and one that shrinks as the lamp goes away. So a far lamp keeps a glow an eye can
//   see, and a scope that narrows the view does not swell it.
// - A LAMP THAT SHINES ONE WAY (`Glow::beam_rad`) glares at an eye in its beam and shrinks to
//   nothing at the beam's edge.
// - WHAT HIDES IT: one line from the eye to the lamp, against the world and then the boxes. Out of
//   reach, or outside the cone the eye takes lamps from, it is hidden with no line drawn.
// - HOW IT FADES: straight in time, up and down at their own rates, from whatever strength it has
//   when its sight changes; so a lamp seen through a crowd shimmers and never jumps. The first
//   frame of a set and a cut of the camera show every lamp as it is.
// - THE BUDGET (`GlowLaw::lines`): that many lines a frame at most. The lamps that have waited
//   longest are looked at first, the nearer before the further, and one that waits keeps the
//   answer it had: a hall of a thousand lamps costs what thirty do and none of them goes out.
//
// The picture is a sprite's (`glow_sprites`: added, `on_top`, clear of the haze), so a game that
// draws sprites draws glows with one frame more in its atlas (`flare_frame`, or its own).
// Nothing allocates after `reset_glows`.
//
// ge:summary Lamp glows: sized by distance, faded by what hides the lamp, a budget of lines a frame
// ge:keywords render glow glows lamp corona halo flare light-glow occlusion line-of-sight hidden
// ge:keywords fade fade-in fade-out body-box budget beam searchlight glare scope
// ge:keywords reset_glows update_glows glow_sprites glow_share glow_body_hides
// ge:skill render
// ge:test tests/render_glows_test.cpp
#pragma once

#include <cstdint>
#include <span>
#include <vector>

#include "render/sprites.hpp"
#include "render/view.hpp"

namespace ge::render {

inline constexpr uint32_t kMaxGlows = 1024;  // lamps remembered

struct Glow {
  uint64_t key = 0;                // this lamp, the same every frame
  double position[3] = {0, 0, 0};  // world, m
  float colour[3] = {1, 1, 1};     // linear
  float size = 1;                  // times the law's `steady`
  // A lamp that shines one way: its direction (unit), the angle off it where the glare is gone
  // (rad; 0: it shines all round), and how near an eye must be for the whole of it (m; past that
  // it shrinks as the distance grows; 0: whole at any distance).
  float beam[3] = {0, 0, 1};
  float beam_rad = 0;
  float beam_whole_m = 0;
  bool past_bodies = false;  // bodies do not hide it, only the world
  // The game's own word that it does not show this frame (a glow only for who looks at it, a line
  // the game drew itself): no line is drawn and it fades like any hidden one.
  bool hidden = false;
};

// A game's numbers.
struct GlowLaw {
  float steady = 0.1f;     // the glow's side at any distance, a share of the picture's width
  float shrink_m = 0.35f;  // and this over the lamp's depth (m) beside it, whatever its size
  float reach_m = 40;      // further from the eye a lamp is hidden
  float cone_rad = 0;      // how far off the eye's way a lamp is looked for; 0: the view's corner
  float up_s = 0.15f;      // from nothing to whole
  float down_s = 0.25f;    // from whole to nothing
  uint32_t lines = 32;     // the most lamps looked at a frame
  // True: the game's list is taken as it is, a lamp new to it whole at once when seen and one
  // taken off it gone at once. False: both fade (a lamp switched on or off, one a door brings in).
  bool sudden = false;
};

// A body in the way: an upright box in the world, m.
struct GlowBody {
  double middle[3] = {0, 0, 0};
  double half[3] = {0.4, 0.9, 0.4};  // from the middle to each face
};

// What stands between. `clear` (none: open air) says whether the world leaves the straight line
// from the eye to the lamp free.
struct GlowSight {
  const void* ctx = nullptr;
  bool (*clear)(const void* ctx, const double eye[3], const double lamp[3]) = nullptr;
  std::span<const GlowBody> bodies;
};

// Whether `body` touches the straight line between two points (one inside it does).
bool glow_body_hides(const GlowBody& body, const double eye[3], const double lamp[3]);

// The glow's side as a share of the picture's width, for a lamp `depth_m` along the eye's way.
float glow_share(const GlowLaw& law, float size, double depth_m);

// A lamp the set knows.
struct KnownGlow {
  Glow lamp;            // as last handed in
  float strength = 0;   // 0 nothing .. 1 whole
  float share = 0;      // this frame's side, a share of the picture's width (0: not drawn)
  bool looked = false;  // a line or the reach has answered for it at least once
  bool seen = false;    // the last answer
  bool held = false;    // handed in this frame
  uint64_t asked = 0;   // the frame of the last answer
  uint64_t listed = 0;  // the frame it was last handed in
};

struct Glows {
  std::vector<KnownGlow> known;  // by key, rising
  struct Turn {
    uint64_t asked;
    double away;     // m
    uint32_t index;  // in `known`
  };
  std::vector<Turn> queue;  // scratch: who waits for a line
  uint64_t frame = 0;
  double time_s = 0;
  uint32_t lines = 0;    // drawn this frame
  uint32_t waiting = 0;  // left for a later one
};

// The eye of one frame.
struct GlowEye {
  const FrameView& view;
  double aspect = 1;  // the picture's width over its height
  double time_s = 0;  // the game's clock: paused it holds every fade, gone back it starts anew
  bool cut = false;   // the camera is somewhere else at once: every lamp as it is, with no fade
};

// The picture a glow is drawn with.
struct GlowPicture {
  uint32_t frame = 0;    // in the sprites' atlas
  uint32_t texels = 64;  // its width
  float brightness = 1;  // times the scene's white, where the glow is whole
};

// Forget every lamp (before the first frame, and on a new level). The one call that allocates.
void reset_glows(Glows& glows);
// One frame: who shows, how strong and how large, left in `glows.known`.
void update_glows(Glows& glows, const GlowEye& eye, const GlowLaw& law, const GlowSight& sight,
                  std::span<const Glow> lamps);
// The sprites of the glows that show, added to `out`.
void glow_sprites(const Glows& glows, const GlowEye& eye, const GlowPicture& picture,
                  std::vector<SpriteDraw>& out);

}  // namespace ge::render
