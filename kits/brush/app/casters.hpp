// THE MOVING CASTERS' CHOICES (bsp_draw.hpp's caster cubes and capsules, v2 lit in real time): the
// models a frame hands over (players, monsters, the first-person player who is not drawn) shadow
// the kCasterLights shadowed lights that light one of them most through a cube of their own each,
// and every other light through the kShadowCapsules of them nearest the eye as capsules. Which
// lights and which capsules, worked on the CPU each frame; bsp.wgsl and capsules.wgsl read them.
//
// ge:summary The moving casters' lights and capsules: the lights that light them most, the capsules
// ge:keywords bsp brush model-shadows caster-cubes caster_lights shadow_capsules capsule-shadow
// ge:keywords moving-casters set_shadow_casters caster_cones blocker-search box_in_face
// ge:skill brush render
// ge:test tests/brush_bsp_casters_test.cpp
#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

#include "brush/app/light_grid.hpp"

namespace ge::brush::app {

// The lights with a casters' cube a frame at most (the atlas's rows), and as many as a game that
// names none gets (bsp_draw.hpp's Options::caster_lights).
inline constexpr int kCasterLights = 16;
inline constexpr int kDefaultCasterLights = 8;
inline constexpr int kShadowCapsules = 4;
// A caster this far from the eye counts half as much when the lights are dealt their cubes, m.
inline constexpr double kCasterSeenM = 4;

// A moving caster's box, world m, and its triangles' vertices in the casters' list (count 0:
// not known, drawn into every face).
struct CasterBox {
  float lo[3], hi[3];
  uint32_t first = 0, count = 0;
  int32_t owner = -1;  // whose it is, in the caller's own numbers; -1 not said
  bool lamp = false;   // it carries a light of the moment (mark_lamps): it casts no shadow at all
};

// A thing this near a light of the moment carries it (a fireball, a rocket, a glowing shot), m.
inline constexpr float kLampMarginM = 0.25f;
// Marks the boxes that carry one of the moment's lights (`points`, xyz a light, m: within
// kLampMarginM of the box): a thrown lamp lights what is round it and throws no shadow of its
// own, from its own light or any other's.
void mark_lamps(std::span<CasterBox> boxes, std::span<const float> points);

// Whether any of box `b` could fall in face `face` (cube_uv's order: +x, -x, +y, -y, +z, -z) of
// the cube of the light at `pos` with reach `reach`: a test that never leaves out a box that
// reaches the face's quarter of the ways within the reach, so the faces drawn without the rest
// keep every texel.
bool box_in_face(const CasterBox& b, const float pos[3], float reach, int face);

// Whether the light at `pos` stands inside box `b`: a figure round its own light (the flash of the
// gun he fires) would shadow every way from it, so it throws no shadow of that light.
bool box_holds(const CasterBox& b, const float pos[3]);

// The shadowed lights (indices into `lights`, each with a world cube: info[0] >= 0, or one of the
// moment's lights over the lightmaps: info[2] 1, which needs none) that get a
// casters' cube, at most kCasterLights, the first the most: each light's most light on one caster
// (its strength over the distance squared to the box, inside its reach), a caster's counting the
// more the nearer it is to `eye` (the shadows seen, the player's own first). A light that reaches
// no caster gets none; a caster whose box holds the light (a flash at the gun of the one who
// fired it) does not count for it.
std::vector<size_t> caster_lights(std::span<const GpuLight> lights,
                                  std::span<const size_t> shadowed,
                                  std::span<const CasterBox> boxes, const double eye[3]);

// The order the casters' cubes go in: of `map_lights` and the moment's lights (`lights` from
// `moment_from` on), those that throw a figure's shadow (more[2]), the moment's first, each part
// by caster_lights: the moment's first, `moment_most` of them at most (half the frame's cubes),
// then the map's, then the rest of the moment's. A moving light (a fireball by a hanging body) is
// dimmer than a lamp, but its shadow is the one seen; the room's lamps keep the other half.
std::vector<size_t> caster_order(std::span<const GpuLight> lights,
                                 std::span<const size_t> map_lights, size_t moment_from,
                                 std::span<const CasterBox> boxes, const double eye[3],
                                 size_t moment_most);

// THE FIGURES' SHADOWS FADE IN AND OUT: a light that comes to throw them (or stops) does so over
// kCasterFadeS, never from one frame to the next. A light of the map is known from frame to frame
// by its place; one of the moment's (a flash, a shot going by) throws them whole while it lasts.
// A light fading out keeps its row of the casters' cube until it is gone, and a light that wants a
// row waits for one; a light no longer drawn (or no longer with a walls' cube) is gone at once.
inline constexpr double kCasterFadeS = 0.4;
struct CasterHold {
  float at[3];
  float weight = 0;  // its figures' shadows' share shown, 0..1
};
struct HeldCaster {
  size_t light = 0;  // index into the frame's lights
  float weight = 1;
};
// The lights given a casters' row this frame with their shares: `ranked` (caster_order's) wants
// its first `most`, `steady` says which of `lights` are the map's (1) and which the moment's (0),
// and every share moves by `step` (the frame's time over kCasterFadeS; 1 or more: at once).
// `held` is last frame's and becomes this frame's.
std::vector<HeldCaster> hold_casters(std::vector<CasterHold>& held,
                                     std::span<const GpuLight> lights,
                                     std::span<const uint8_t> steady,
                                     std::span<const size_t> ranked, int most, double step);

// A caster as a vertical capsule: the ends of its axis and its radius, world m.
struct Capsule {
  double a[3], b[3];
  double r = 0;
};
// The kShadowCapsules casters nearest `eye` (their boxes' middles), nearest first, each its box's
// vertical capsule: the radius a quarter of the box's mean width, the axis up the middle from a
// radius over its floor to a radius under its top.
std::vector<Capsule> shadow_capsules(std::span<const CasterBox> boxes, const double eye[3]);

// THE CASTERS SEEN FROM A LIGHT WITH THEIR CUBE: the ways from the light the casters within its
// reach could hide a point along, as at most kCasterCones cones, so the soft shadow's blocker
// search (bsp.wgsl's soft_shadow) is skipped for a point whose way lies outside all of them, and
// for one nearer the light than any caster. A cone is its axis and the cosine of its half-angle
// widened by `widen` radians (the search's reach round the point's way); w 2 marks no cone (no way
// inside), -2 every way (the light inside a caster's sphere). Each box counts as its bounding
// sphere; past kCasterCones of them, the two cones whose union is narrowest merge. The skip changes
// no pixel: outside the cones the search would find no blocker.
inline constexpr int kCasterCones = 4;
// One caster seen from a light: its bounding sphere's middle as a unit way and the half-angle the
// sphere fills, radians (pi: the light is in it, every way), and how near the light it comes, m.
struct CasterWay {
  std::array<double, 3> axis = {0, 0, 0};
  double half = 0, nearest = 0;
};
// The casters a light reaches (the lamps cast nothing), in the boxes' order, added to `out`.
void caster_ways(const GpuLight& light, std::span<const CasterBox> boxes,
                 std::vector<CasterWay>* out);
struct CasterCones {
  float cone[kCasterCones][4];
  float nearest = 0;  // the nearest any caster comes to the light, m (its reach: none in it)
};
CasterCones caster_cones(const GpuLight& light, std::span<const CasterBox> boxes, double widen);

}  // namespace ge::brush::app
