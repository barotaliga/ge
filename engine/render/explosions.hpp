// EXPLOSIONS DRAWN (docs/rendering.md § Explosions): each live blast's fireball and smoke as a
// small volume marched per pixel, its sparks and debris on the particle pool, its flash handed to
// the local lights by the game (render/explosion.hpp says what each is at each moment).
//
// - THE VOLUME is a ball of radius 1.3 times the fireball's, drawn as ONE QUAD round its outline
//   on the screen (the cone from the eye that just holds it; the whole screen when the eye is
//   inside it). A pixel's ray is cut by the ball and by the scene's depth (so a wall in front of
//   it, or the floor through it, clips it exactly, not by a soft fade), and marched in
//   `ExplosionSettings::steps` steps from a jittered start (the TAA resolve averages the jitter
//   away). Each step reads the cloud's tileable noise twice (render/clouds.hpp, frame.wgsl's 8:
//   the value noise and the billows), turned and drifted by the blast's seed and its age, and
//   carves the ball's edge with it into rolling billows. The gas there is hot where it is deep
//   in the ball and still burning: it EMITS the blackbody light of its temperature
//   (render/blackbody.hpp's table, a perfect radiator's luminance, so the fireball sits in the
//   sun's units and is white-hot, then orange, then a dull red); and it SCATTERS as smoke of
//   its look's albedo and tint (soot, dust, steam), lit by the sun (its sunward side brighter)
//   and the sky as far as they reach it (`BlastLight::sky`), the room's own light (`lit`: a
//   room's smoke is as bright as the room, not sunlit) and the fire inside it; the look's
//   billows, fray and billow size shape its edge.
//   Emission and absorption are integrated front to back; the march stops once the ray is
//   nearly opaque.
// - THE COST is a pixel's steps where a fireball covers the screen, and nothing elsewhere: two
//   fetches a step (five where the smoke is lit), one draw for every blast. The march
//   runs into targets of its own, one ray a block of the render (`ExplosionSettings::coarse_from`:
//   a pixel on a small one, then 2 x 2, 3 x 3, 4 x 4 on the biggest), and explosions_up.wgsl lays
//   it over the picture by depth, each pixel the mean of the 3 x 3 rays round it. Neighbouring
//   rays start at different depths, so few steps draw no slices; their mean draws no dots either.
//   At most kMaxExplosions are drawn a frame (the nearest kept), back to front, premultiplied
//   over the picture; each writes the motion target's reactive channel so TAA does not smear it.
// - MUZZLE FIRE (render/muzzle.hpp) is drawn by the same march: a shot's flame is a ball
//   STRETCHED along the barrel (the ray's offset squeezed along the axis by the flame's length
//   over its width, the noise read in the squeezed frame so its billows streak down the
//   barrel's line), carved into PRONGS round the axis where its look asks for them, and hotter
//   at its base. It is too THIN to hide anything: its light is added to the picture, a share of
//   the picture's white whatever the room's light, so it never darkens a pixel. Each frame a game
//   hands the live shots with the muzzle's pose of that frame (`MuzzleFire`), so the flame rides
//   the gun; its puff is a blast like any other.
// - IMPACTS (render/impact.hpp): a round's hit on a surface is a puff of the surface's dust (a
//   blast like any other, `dust_of`) and its sparks, chips, grit and drops (`throw_impact`).
// - THE SPARKS: `throw_blast` turns a blast's births into particles (glowing sparks that cool,
//   dark debris) and hands them to the pool, once, the frame the blast goes off.
//
// ge:summary Explosions drawn: the fireball volume marched per pixel, sorted, and its sparks
// ge:keywords render explosions fireball volume raymarch billboard impostor smoke emission
// ge:keywords blackbody sparks debris create_explosions prepare_explosions encode_explosions
// ge:keywords throw_blast spark_particle explosion-cost muzzle-fire flame stretched prongs
// ge:keywords throw_shot throw_impact impact coarse-march upsample dither crosshatch explosions-up
// ge:skill render
// ge:test tests/render_explosion_test.cpp
#pragma once

#include <cstdint>
#include <span>
#include <vector>

#include "gpu/device.hpp"
#include "gpu/pipeline.hpp"
#include "render/explosion.hpp"
#include "render/frame.hpp"
#include "render/impact.hpp"
#include "render/lights.hpp"
#include "render/muzzle.hpp"
#include "render/particles.hpp"
#include "render/view.hpp"

namespace ge::render {

inline constexpr uint32_t kMaxExplosions = 32;  // drawn a frame (the nearest kept)
inline constexpr double kBlastBound = 1.3;      // the volume's radius over the fireball's

struct ExplosionSettings {
  uint32_t steps = 10;  // the march's steps through a ball
  // COARSE: from a render this wide (pixels) up, one ray a 2 x 2 block, a 3 x 3, a 4 x 4 (below:
  // one a pixel), laid over the picture by explosions_up.wgsl (each pixel by its own
  // surface's depth, so a wall keeps its edge). Smoke has nothing finer to show, and a bigger
  // screen then costs the march no more than a small one. 0: never.
  uint32_t coarse_from[3] = {640, 2400, 3600};
};
// The render's pixels to one of the march's, each way, at a render `width` wide: 1 to 4.
uint32_t march_block(const ExplosionSettings& settings, uint32_t width);

// explosions.wgsl's `Blast`: one drawn this frame.
struct GpuBlast {
  float centre[4];  // camera-relative, m; the fireball's radius
  float state[4];   // the core's temperature, K; the fire share; the smoke; the age, s
  float look[4];    // the noise's offset (its tile's units); a flame's bound's radius, m
  float more[4];    // 1 when the eye is inside the bound; the prongs' depth; the glow; 0
  float shape[4];   // the look's billows; fray; the noise's tiles per radius; 0
  float soot[4];    // the smoke's albedo times its tint; 1: a thin flame, no smoke
  float axis[4];    // the stretch's axis (unit); the stretch, its length over its width (1: none)
  float side[4];    // where the first prong points (unit, square to the axis); the prongs (0: none)
  float light[4];   // the local light on it, whites (BlastLight::lit); the sun's and sky's share
  // A blast's ball (a flame has none): the rows that take a step from its centre, m, into the unit
  // ball its gas is made in, pressed among its walls and turned; each with a part of the way its
  // fire burns hottest.
  float ball[3][4];
  float body[4];  // the way to a body in it (unit, in the ball); how far, radii
  float edge[4];  // the body's size, radii; how much it holds the gas off; the quad's half sizes
                  // on the screen's two ways at the centre, m
};
static_assert(sizeof(GpuBlast) == 224, "match explosions.wgsl's Blast");

// A shot's flame this frame: the shot and the muzzle's pose of this frame.
struct MuzzleFire {
  Shot shot;
  MuzzlePose pose;
  BlastLight light{};  // not read: a flame has no smoke of its own to light
};

// A rectangle of the render, pixels, y down: from (x0, y0) up to but not including (x1, y1).
struct ScreenRect {
  uint32_t x0 = 0, y0 = 0, x1 = 0, y1 = 0;
};
// `r` added to the `count` rectangles in `rects`, none overlapping another: those it meets are
// taken into it, until it meets none. The new count; `rects` holds room for one more.
uint32_t add_rect(ScreenRect* rects, uint32_t count, ScreenRect r);

struct Explosions {
  ExplosionSettings settings;
  wgpu::Buffer params, blasts;
  wgpu::BindGroupLayout layout;
  wgpu::BindGroup group;
  // Set by bind_explosion_targets: the march's targets (ExplosionSettings::coarse_from's size)
  // and the pass that lays it over the picture, drawn over `rects`: what the staged balls cover,
  // no two overlapping, so blasts far apart do not have the picture between them read.
  uint32_t coarse = 1;  // march_block's
  uint32_t p_march = 0, p_up = 0;
  wgpu::Texture fire, stop;  // the light and its alpha; the depth each ray stopped at
  wgpu::TextureView fire_view, stop_view;
  wgpu::Sampler point;  // never filters: what the stops are gathered by
  wgpu::BindGroupLayout up_layout;
  wgpu::BindGroup up_group;
  ScreenRect rects[kMaxExplosions];
  uint32_t rect_count = 0;
  float table[64][4];            // render/blackbody.hpp's rows, made once
  float hot_cd = 0;              // a perfect radiator's luminance at the table's last row, cd/m^2
  std::vector<GpuBlast> staged;  // kMaxExplosions
  std::vector<std::pair<float, uint32_t>> order;  // scratch: the live ones by distance
  uint32_t drawn = 0;                             // this frame's
  uint32_t culled = 0;  // alive but off the screen, or past kMaxExplosions
};

// The pass's buffers and pipeline (into `pipelines`, before the load ends). `frame` is group 0's
// layout.
void create_explosions(gpu::Device& device, gpu::PipelineSet& pipelines, Explosions& ex,
                       const wgpu::BindGroupLayout& frame, const ExplosionSettings& settings = {});
// The group over a frame's depth (again after a resize), and the march's targets.
void bind_explosion_targets(gpu::Device& device, Explosions& ex, const FrameTargets& targets);

// This frame's blasts and muzzle flames: each one alive at `view.time_s` and on the screen of a
// `width` x `height` render, at most kMaxExplosions of the nearest, staged far to near.
// Allocates nothing.
void stage_explosions(Explosions& ex, std::span<const Blast> blasts, const FrameView& view,
                      uint32_t width, uint32_t height, std::span<const MuzzleFire> fires = {});
// Stage (above) and upload.
void prepare_explosions(gpu::Device& device, Explosions& ex, std::span<const Blast> blasts,
                        const FrameView& view, uint32_t width, uint32_t height,
                        std::span<const MuzzleFire> fires = {});

// The flash of every blast alive at `now_s` (render/explosion.hpp's `flash_at`) as a local light
// appended to `out`: a point at the fireball's centre, its candela and colour reset from the curve
// each frame (white-hot, then an orange glow, then out), reaching out to where its light has
// fallen to a lux (the look's range at least, four times it at most); a blast whose fire is out
// gives none. The count appended.
size_t flash_lights(std::span<const Blast> blasts, double now_s, std::vector<LocalLight>& out);

// The pass "explosions" (after the particles, before the resolve): one quad a staged blast,
// marched into targets of its own, then "explosions.up" over the picture.
void encode_explosions(const Explosions& ex, const gpu::PipelineSet& pipelines, FrameRecorder& rec,
                       wgpu::CommandEncoder& encoder, const FrameTargets& targets,
                       const wgpu::BindGroup& frame);
// Its two halves, for a pass shared with the other see-through kinds (render/frame.hpp's OverPass):
// the march, any time after the depth and before the shared pass, then the fire laid over the
// picture inside it.
void encode_explosion_march(const Explosions& ex, const gpu::PipelineSet& pipelines,
                            FrameRecorder& rec, wgpu::CommandEncoder& encoder,
                            const wgpu::BindGroup& frame);
void draw_explosions(const Explosions& ex, const gpu::PipelineSet& pipelines, OverPass& over,
                     const wgpu::BindGroup& frame);

// One thrown thing as the particle pool flies it.
Particle spark_particle(const Spark& s);
// Every birth of `blast` into the pool's births (call once, the frame it goes off). The count.
size_t throw_blast(Particles& particles, const Blast& blast);
// A shot's sparks, from the pose it was fired on, into the pool (once, the frame it is fired).
size_t throw_shot(Particles& particles, const Shot& shot, const MuzzlePose& pose_at_shot);
// A round's hit (render/impact.hpp): its sparks, chips, grit and drops into the pool (once, the
// frame it hits). Its dust is `dust_of`, a blast like any other.
size_t throw_impact(Particles& particles, const Impact& hit);

}  // namespace ge::render
