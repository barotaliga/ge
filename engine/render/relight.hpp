// THE LIVING LIGHT ON THE GPU: a world's light field (relight/field.hpp) uploaded once, the lamps'
// levels set each frame, and three things worked out live from it:
//
// - THE GUESTS: lamps that move or last a moment (a rocket, a blast, a muzzle's flash). A compute
//   pass gives each tile near one its view of it, by rays through the world's tree
//   (render/trace.hpp), so a rocket's light has the same shadow edges a still lamp's has. A tile
//   keeps that view until the guest has gone far enough for its shadows to show it.
// - THE BOUNCE: what the guests and the still lamps' changes send round the room, over the field's
//   links, a round in two frames. It runs only while something changed.
// - THE FIGURES' SHADES: a figure and a lamp near it make a pair, and each pair a tile of one depth
//   atlas: the figure alone, seen from that lamp, filling the tile. A shadow is as sharp as the
//   pair is near, it takes away its own lamp's light and nothing else, and it falls on the figure
//   itself too.
//
// A frame: set_relight_lamps, prepare_relight (the guests, the figures), encode_relight before the
// world's pass, the pairs drawn into the atlas by whoever owns the figures (`RelightPair::view`),
// then the world's draws with `group` bound at 3 and wgsl/relight.wgsl's `relight_surface`.
//
// THE STILL VIEW: `still_group` in `group`'s place (`still_figure_group` in `figure_group`'s) shows
// the same world by its own lamps alone: no guest's light, straight or bounced, on a wall or a
// figure, and none of the live bounce at all, so a flickering lamp's bounce stands as built. It is
// for a view that must not tell of what moves (a mirror in a competition). Kept up only while
// `RelightSettings::still_view` is set. What figures' shadows a still lamp throws are in both: a
// caller who wants none in a view hands no figures over, or draws none into their tiles.
//
// ge:summary Living light on the GPU: the field uploaded, guests traced by tile, bounce, figure
// ge:summary shades
// ge:keywords relight living-light create_relight prepare_relight encode_relight guest-lamp bounce
// ge:keywords still_view still_group world-only-view fair-mirror
// ge:keywords figure-shadow shade-atlas relight-pair moving-light rocket-light flicker
// ge:skill render
// ge:test tests/render_relight_test.cpp
#pragma once

#include <array>
#include <cstdint>
#include <optional>
#include <span>
#include <vector>

#include "gpu/device.hpp"
#include "gpu/pipeline.hpp"
#include "relight/body.hpp"
#include "relight/field.hpp"
#include "render/frame.hpp"
#include "render/relight_door_ways.hpp"
#include "render/relight_holds.hpp"
#include "render/trace.hpp"

namespace ge::render {

inline constexpr uint32_t kRelightGroup = 3;  // the bind group wgsl/relight.wgsl reads
inline constexpr uint32_t kRelightGuests =
    15;  // moving lamps a frame (a fourth bit's worth, less none)
inline constexpr uint32_t kRelightBlock = 32;        // tiles a guest is asked about at once
inline constexpr uint32_t kRelightPairs = 64;        // figure-and-lamp pairs a frame
inline constexpr uint32_t kRelightBodies = 64;       // figures lit a frame
inline constexpr uint32_t kRelightShadeSide = 2048;  // the shade atlas, texels a side
inline constexpr uint32_t kRelightShadeTile = 256;   // a pair's tile

struct RelightSettings {
  uint32_t max_guest_tiles = 16384;  // tiles the guests may light a frame; those out of sight
                                     // go without first
  double faint = 0.01;               // irradiance under which a guest leaves a tile alone
  double stale = 0.02;  // a tile asks a guest again when it has gone this share of its distance
  bool bounce = true;   // the live bounce
  uint32_t pairs_a_figure = 3;  // the lamps that shade a figure most, those fading out beside
  // (with three or more, the guests have `kRelightMoving` places of their own besides)
  float bright = 1;  // the field's light times this is shown, over the frame's white
  float dark = 0;    // light worth nothing is shown up to 1 + this stronger, light near white not
  bool still_view = false;  // `Relight::still_group` is kept up, a small write a frame
};

// A figure: the round about it that casts, m, and the light on it (relight/body.hpp; none: it casts
// from every lamp near it, and is lit by nothing here). Its place among the figures handed over is
// its number in the shader (`relight_body`), up to kRelightBodies.
struct RelightFigure {
  float centre[3] = {0, 0, 0};
  float radius = 0;
  const relight::BodyLight* light = nullptr;
  // False: no figure's shadow falls on it, its own neither; a door still stops the light. For what
  // stands inside another's round: the gun in the hands of the player whose eye this is.
  bool shaded = true;
};

// What moves and lets no light by, and is no figure: a door, a lift, a train, the box it fills this
// frame, m. The field is built without them, so a closed door stops its lamps' light here, at the
// pixel; what goes round by the walls through a doorway the scene names (bake::Scene::doors) stops
// as far as these fill it, so hand over every door there is, in sight or not.
struct RelightDoor {
  float low[3] = {0, 0, 0}, high[3] = {0, 0, 0};
};

// A pair to be drawn: figure `figure` (as prepare_relight was given them) from its lamp, into the
// square of the atlas at x, y. `view` takes a world point to the tile's clip space, column-major;
// draw depth alone, Less, over a clear of 1.
struct RelightPair {
  uint32_t figure = 0;
  uint32_t x = 0, y = 0, side = 0;
  float eye[3];  // the lamp
  float view[16];
};

struct RelightStats {
  uint32_t guests = 0, pairs = 0;
  uint32_t guest_tiles = 0;  // tiles lit by a guest
  uint32_t jobs = 0;         // those of them that asked again, and those no guest lights any more
  bool bounce = false;
};

// A guest as the GPU holds it, in the same place for as long as it lasts.
struct RelightGuest {
  bool here = false;
  float pos[3] = {0, 0, 0}, radius = 0;
  bool lit = false;  // it came this frame
  float reach = 0;   // m: past it its light is too faint to see (render/living_fog.hpp)
  float gone = 0;    // m it has gone since the world began: how old a tile's view of it is
  // A spot's beam: where it points, its two half angles (rad; half a turn for every other lamp),
  // and the angle it has turned and widened since the world began: how old a tile's mean of it is.
  float dir[3] = {0, 0, 0}, full = 0, half = 0, turned = 0;
  uint32_t of = 0;  // which guest has had this place
};

// What a tile knows of the guests that light it: its page of the guests' atlas.
struct RelightView {
  static constexpr uint8_t kNobody = 15;
  uint32_t tile = 0;
  uint32_t asked = 0;  // the last frame a guest lit it
  bool shown = false;  // traced for the eye, not for the bounce alone
  uint8_t who[4] = {kNobody, kNobody, kNobody, kNobody};
  uint32_t of[4] = {0, 0, 0, 0};
  float gone[4] = {0, 0, 0, 0};
  float turned[4] = {0, 0, 0, 0};
};

// A lamp whose light somewhere comes by a doorway: into Relight::still, and its gate.
struct RelightDoorLamp {
  uint32_t lamp = 0, gate = relight::kNoGate;
};

struct Relight {
  RelightSettings settings;
  // Group 3 of a world's pipeline, and of a figure's, which reads none of the walls' tiles'
  // textures (a browser allows 16 sampled textures a stage: render/frame.hpp § What a pass reads).
  wgpu::BindGroupLayout layout, figure_layout;
  wgpu::BindGroup group, figure_group;
  // The same with the still lamps' light alone (the header); nothing to draw with unless
  // `settings.still_view` was set when the frame was prepared.
  wgpu::BindGroup still_group, still_figure_group;
  // The atlas the pairs are drawn into.
  wgpu::Texture shade_atlas;
  wgpu::TextureView shade_view;
  std::vector<RelightPair> pairs;     // this frame's
  std::vector<uint32_t> staged_ways;  // where they stand from each lamp (render/relight_ways.hpp)
  RelightDoorWays door_ways;          // and the doors before each (render/relight_door_ways.hpp)
  std::vector<const bake::Light*> door_asks;
  RelightStats stats;

  // Its own.
  wgpu::Buffer info, still_info, book, lamps, live, jobs, grounds, sheets, means, changes, links,
      sent, gates;
  wgpu::Texture pages, rest, lean, guest_pages;
  wgpu::BindGroupLayout guests_layout, bounce_layout;
  wgpu::BindGroup guests_group, bounce_group;
  uint32_t p_guests = 0, p_send = 0, p_gather = 0, p_through = 0, p_door_lamps = 0;
  struct Round {
    float c[3], r, n[3], d;  // a tile's round and its plane
  };
  std::vector<Round> rounds;
  std::vector<Round> blocks;               // a round about every kRelightBlock tiles in order
  std::vector<bake::Light> still;          // the field's lamps as they were built
  std::vector<float> level;                // as last set
  std::vector<std::array<float, 3>> sway;  // how far each one's flame stands off, as last set
  std::vector<relight::Glow> glows;
  std::vector<float> glow_level;
  std::optional<bake::SkyDome> sky_built, sky_sent;  // the field's sky, and as last set
  std::vector<bake::DoorBox> doorways;               // the field's (render/relight_doors.hpp)
  std::vector<float> door_open;                      // how far each stands open, 0..1
  std::vector<RelightDoorLamp> door_lamps;
  uint32_t through = 0, door_tiles = 0;  // stand-ins seen through a doorway, tiles lit by one
  std::vector<RelightGuest> guest;       // kRelightGuests of them
  std::vector<RelightView> views;        // by page
  std::vector<uint32_t> view_of;         // a tile's page, ~0 for none
  std::vector<uint32_t> free_views, held_views;
  std::vector<uint32_t> staged_jobs;
  std::vector<uint8_t> staged_info, staged_still, staged_lamps;
  uint32_t tiles = 0, nodes = 0;
  uint32_t stamp = 0;
  int bounce_left = 0;        // half rounds the bounce still runs after the last change
  float bounce_at = 0;        // the frame clock at the last half round, s
  bool bounce_sends = false;  // this frame's half of a round: the tiles send, or the corners gather
  bool changed = false;
  std::vector<RelightHold> holds;  // the last frame's pairs
  float held_at = 0;               // the frame clock then, s
};

// The pipelines (added to `pipelines`), the layouts and the shade atlas, all that no world changes.
// `trace` is the layout of a TraceScene's group (render/trace.hpp), read by the guests' pass.
void create_relight(gpu::Device& device, gpu::PipelineSet& pipelines, Relight& relight,
                    const wgpu::BindGroupLayout& trace, const RelightSettings& settings = {});
// A world's field and its lamps uploaded, in place of the last world's.
void set_relight_field(gpu::Device& device, Relight& relight, const relight::Field& field,
                       std::span<const bake::Light> lamps);

// What a world's vertex carries of its triangle's sheet: the place on the lattice comes from `u`
// and `v` (world point . u, . v), the sheet's box as `box`.
struct RelightSheet {
  float u[3], v[3];  // per cell
  int32_t box[4];    // wgsl/relight.wgsl's RelightPlace::box; the last -1: takes no light
};
RelightSheet relight_sheet(const relight::Field& field, uint32_t triangle);

// Each still lamp's level (1: as built) for this frame; fewer than there are leave the others at 1.
void set_relight_levels(Relight& relight, std::span<const float> levels);
// How far each still lamp's flame stands from its place this frame, m: a torch's few centimetres.
// It moves the eye the figures' shadows are drawn from and nothing else: the light's own fall and
// the walls' shadows stay as built, so nothing is asked again. Fewer than there are leave the
// others still; none: every flame stands still.
void set_relight_sway(Relight& relight, std::span<const std::array<float, 3>> off);
// The same for each piece of what glows (relight::Field::glows): a pool of lava that flickers. Its
// light on the room is the live bounce's, soft and a frame or two late; the face itself is the
// game's to draw.
void set_relight_glows(Relight& relight, std::span<const float> levels);
// The sky as it is drawn now (render/sky_lamp.hpp), in place of the one the field was built under:
// its light on the world is the live bounce's, soft and a few frames late, and costs the walls
// nothing. A change too small to see (under 1 % of the sky's brightest piece) is let lie, so a sky
// that stands still runs no pass. A field built without a dome keeps its even sky.
void set_relight_sky(Relight& relight, const bake::SkyDome& sky);
// The frame's guests and figures; writes the frame's buffers. Guests past kRelightGuests are
// dropped, the last first, so hand the strongest over first. `seen`, the frame's own block: a wall
// it doesn't show asks the guests with a fifth of the rays, enough for the light it throws on; a
// caller that draws more views than one (a mirror, a split screen) leaves it out.
// Each frame prepared is encoded: the tiles' views are kept from one to the next.
// Before the first world's field it prepares nothing and leaves no pairs.
// `doors`: those that lamps near them ask about; past kRelightDoors the farthest from the eye go
// without (without `seen`, the last).
void prepare_relight(gpu::Device& device, Relight& relight, std::span<const bake::Light> guests,
                     std::span<const RelightFigure> figures, const FrameUniforms* seen = nullptr,
                     std::span<const RelightDoor> doors = {});
// The passes `relight.guests` and `relight.bounce` (each only when it has work).
void encode_relight(const Relight& relight, const gpu::PipelineSet& pipelines,
                    const TraceScene& trace, FrameRecorder& rec, wgpu::CommandEncoder& encoder);
// The pass the pairs are drawn in, its depth cleared: set each pair's viewport and draw its figure.
wgpu::RenderPassEncoder open_relight_shades(const Relight& relight, FrameRecorder& rec,
                                            wgpu::CommandEncoder& encoder);

}  // namespace ge::render
