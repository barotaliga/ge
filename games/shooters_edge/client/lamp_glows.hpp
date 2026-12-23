// THE LAMPS THAT GLOW TO THE EYE (r_lamp_glows): a torch, a globe or a lit panel in plain sight has
// a soft glow round it on the screen, as a bright lamp has in a dark room; it fades out as a
// pillar, a door or a player comes between, and back in as it clears. The glow itself (its size,
// its fades, how many lines a frame) is the engine's, render/glows.hpp; this file says WHICH of a
// map's lamps glow and what stands in their way.
//
// - **Which lamps**: the game's row (profiles::GlowLamps) names the kinds, and `eye_lamps` finds
//   them once a map. A light entity with nothing to be seen at it never glows: it brightens the
//   room, and a glow in the bare air would show it. The kinds:
//     fires   the light entities the game draws a flame at (and a 46 map's flames' faces)
//     globes  the light entities the game draws a glowing ball at
//     panels  the faces of a lamp's texture: marked so by the map (38), else by its glowing texels
//     fitted  of those panels, only the ones with a light entity in front of them
//     flares  the billboards a 46 map's compiler set at its lights, one glow a lamp
// - **What hides one**: the map's solids, its doors and lifts where they stand this frame, and the
//   players and monsters drawn (not the one watched: any body round the eye is left out). Glass
//   and water hide none.
//
//   LampGlows glows;                                    // one a view
//   begin_lamp_glows(glows, scene, game.lamp_glows);    // once a map
//   lamp_glow_sprites(glows, scene, look, frame, out);  // each frame, after the other sprites
//
// ge:summary Which lamps of a classic map glow to the eye, what hides them, and their sprites
// ge:keywords lamp-glow glow corona flare r_lamp_glows torch globe light-panel line-of-sight door
// ge:keywords eye_lamps begin_lamp_glows lamp_glow_sprites lamp_line_clear occlusion
// ge:skill shooter render
// ge:test tests/shooters_edge_lamp_glows_test.cpp
#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <vector>

#include "brush/app/bsp_draw.hpp"
#include "brush/app/draw_data.hpp"
#include "brush/lamp_flares.hpp"
#include "brush/trace.hpp"
#include "render/glows.hpp"
#include "render/sprites.hpp"
#include "render/view.hpp"
#include "shooters_edge/profiles/glow_lamps.hpp"

namespace shooters_edge::client {

struct EyeLamp {
  enum class Kind : uint8_t { fire, globe, panel, flare };
  Kind kind = Kind::globe;
  double at[3] = {0, 0, 0};     // world m
  float colour[3] = {1, 1, 1};  // linear, its brightest channel 1
  float size = 1;               // its glow's share of the usual one
  double way[3] = {0, 0, 0};    // a panel's or a one-sided flare's facing; zero: every way
  uint32_t light = 0;           // a fire's or a globe's Scene::lights entry
  ge::brush::LampFlare flare;   // a flare's own
};

// The lamps of `scene` the game's row lets glow, in a fixed order (their keys).
std::vector<EyeLamp> eye_lamps(const ge::brush::app::Scene& scene,
                               const profiles::GlowLamps& which);

struct LampGlows {
  std::vector<EyeLamp> lamps;
  ge::render::Glows glows;
  std::optional<ge::brush::BrushTracer> tracer;  // the 38 and 46 families' lines
  double eye[3] = {0, 0, 0};                     // the last frame's: a jump is a cut
  bool begun = false;
  // scratch
  std::vector<ge::render::Glow> now;
  std::vector<ge::render::GlowBody> bodies;
};

// `scene` outlives `glows` and stays where it is.
void begin_lamp_glows(LampGlows& glows, const ge::brush::app::Scene& scene,
                      const profiles::GlowLamps& which);

// The frame the glows are seen in.
struct LampLook {
  const ge::render::FrameView& view;
  double aspect = 1;                              // the picture's width over its height
  std::span<const ge::brush::app::Mover> movers;  // the doors and lifts where they stand
  std::span<const ge::render::GlowBody> bodies;   // the figures drawn
  bool bonfires = false;                          // the fires' look (bsp_flames.hpp's FireLook)
  double fire_pace = ge::brush::app::kFirePace;
};

// The frame's glows added to `out`, drawn with the atlas's `frame`, `texels` wide.
void lamp_glow_sprites(LampGlows& glows, const ge::brush::app::Scene& scene, const LampLook& look,
                       uint32_t frame, uint32_t texels, std::vector<ge::render::SpriteDraw>& out);

// Whether nothing of the map stands between two points (world m): its solids and `movers`.
// `tracer` is the map's own for a 38 or 46 map, null for the others.
bool lamp_line_clear(const ge::brush::Map& map, ge::brush::BrushTracer* tracer,
                     std::span<const ge::brush::app::Mover> movers, const double from[3],
                     const double to[3]);

// The posed box `lo`..`hi` (world m) of a figure as a body that hides a glow. False for what is too
// small to (an item, a shot) or too large for its box to stand for it (a ship): it hides none.
bool glow_body(const float lo[3], const float hi[3], ge::render::GlowBody& out);

}  // namespace shooters_edge::client
