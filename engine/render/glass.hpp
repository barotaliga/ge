// REAL WINDOWS (docs/rendering.md § Glass): the panes engine/glass planned off a level, drawn as
// slabs of glass over the finished world: what lies behind seen through the glass's own colour, the
// room and the sky mirrored by both its surfaces, more the more it is seen aslant, ground and
// carved parts that glow with the light of both rooms, paint on it lit as paint, dust in the
// frame's corners, broken rims that catch the light, and the lamps' glints.
//
// - THE PANE KEEPS ITS TWO ROOMS. No second view of the level is drawn while one looks at a window:
//   each window has a STAND inside its pane (glass::Plan::stands), and the level seen from there is
//   kept in a cube with distances (render/room_probe.hpp, `still` rooms). The same cube holds the
//   room BEHIND the pane, so an etched emblem glows with that room's light with no copy of the
//   picture taken.
// - THE LEVEL'S OWN EDGES (`GlassShape`, `set_glass_level`): a cube seen from one point knows what
//   colour a wall is but not where its edge falls in the picture. So the level's bare triangles are
//   drawn once more, turned over the pane's plane, depth alone and only where the pane lies on the
//   screen: that says how far each mirrored ray goes, the cube what colour lies there, and what the
//   stand could not see takes the colour of what it sees round the thing in the way.
// - A FEW ROOMS AT A TIME (`GlassSettings::rooms`): the windows that fill the most of the view get
//   them; a new one is drawn a face a frame (`GlassWork`), softened, then faded in. A kept room is
//   looked at again seldom (a face every `refresh_frames`), blended in, so a changed lamp or an
//   open door arrives softly.
// - THE GAME DRAWS THE FACES, as it draws its second views: `prepare_glass` says which,
//   and gives the frame block to draw with.
// - WHO STANDS BEFORE IT (`GlassMirror`): the kept rooms hold no one, so the pane that fills
//   the most of the view gets the figures alone drawn as its mirror image sees them (`mirror`, half
//   the picture's size, nothing of the level in it), laid over the kept room where they stand
//   nearer than its walls. No figure near, nothing is drawn.
// - A WINDOW PAINTED ON A WALL (glass::Kind::painted) shines over its own picture,
//   each leaded piece at its own lean.
//
// The frame:   work = prepare_glass(...);
//              for each face of work: the game draws the level into glass.face_colour_view /
//              face_depth_view with glass_face_group's block, then encode_glass_keep(...);
//              encode_glass_soften(...);
//              when glass.mirror.on: the game draws its figures (cleared to 0; colour, motion,
//              depth) into the mirror's targets with the frame block glass.mirror.uniforms;  ...
//              encode_glass_shape(..., movers);
//              the world ... draw_glass(..., over, frame);  first of what lies over the world
//              (smoke drifts before it)
//
// ge:summary Real windows: slabs of glass that mirror and are lit by the rooms on both their sides
// ge:keywords render glass window pane reflection fresnel transmission etched frosted broken-glass
// ge:keywords create_glass set_glass prepare_glass draw_glass encode_glass_keep still-room mirror
// ge:keywords set_glass_level encode_glass_shape follow_glass_clock
// ge:keywords stained-glass
// ge:skill render
// ge:test tests/render_glass_test.cpp
#pragma once

#include <cstdint>
#include <limits>
#include <span>
#include <vector>

#include "glass/picture.hpp"
#include "glass/plan.hpp"
#include "gpu/device.hpp"
#include "gpu/pipeline.hpp"
#include "render/frame.hpp"
#include "render/room_probe.hpp"
#include "render/view.hpp"

namespace ge::render {

inline constexpr uint32_t kMaxGlassLamps = 8;
inline constexpr uint32_t kMaxGlassRooms = 16;
inline constexpr uint32_t kMaxGlassMovers = 255;

struct GlassSettings {
  uint32_t size = 384;      // texels a face of a room is drawn with
  uint32_t fine = 1;        // times finer it is drawn than kept, each way: 2 smooths its edges
  uint32_t rooms = 6;       // rooms kept at once, at most kMaxGlassRooms
  int faces_a_frame = 1;    // of a room being drawn for the first time
  int refresh_frames = 12;  // frames between two faces looked at again; 0: never
  double reflect = 1.6;     // the mirror against bare window glass's (4 % straight on)
  double dirt = 1;          // dust and grime
  double waver = 0.0032;    // rad: how far from flat the panes are
  double behind = 0.5;      // the light behind a painted window, of the brightest white's; 0: none
  double fade_s = 0.35;     // a new room's fade in
  double sky = 1;           // the sky in a kept room, times this: above 1 where a level's sky is a
                            // picture no brighter than its walls, as no real one is
  bool figures = true;      // the figures mirrored in the pane most in view
};

// A light the kept rooms do not hold (a flash, a rocket): its glint in the panes.
struct GlassLamp {
  double at[3];           // world m
  double size = 0.05;     // m
  float light[3];         // candela over the sun's lux, as every lamp's (render/lights.hpp)
  bool in_white = false;  // `light` 1: at 1 m as bright as a white wall lit as painted
  // The share of `light` its image shines with; ground glass and dust keep it whole. Below 1 where
  // what gives the light is drawn dimmer than its light says, as a burst is.
  float image = 1;
  // An aimed lamp (a flashlight): the way it shines, unit, and the cosines its cone is whole inside
  // and dark outside, smooth between them. An outer cosine of -1: it shines every way.
  float dir[3] = {0, 0, 1};
  float cone_cos[2] = {-1, -1};
  float core = 0;   // m: it falls off as 1 / (d^2 + core^2), for a lamp whose strength is told so
  float reach = 0;  // m: it fades to nothing there; 0: no end
};

// The share of a lamp's `light` that lights a face turned to it at world `at`, 1/m^2 (glass.wgsl's
// and portal_water.wgsl's `lamp_lights`): the cone, the fall-off and the reach. `least`: the square
// of the nearest it is told apart from, m^2.
[[nodiscard]] double glass_lamp_lights(const GlassLamp& lamp, const double at[3], double least);

// The faces the game draws this frame: `count` faces of one room from `first` on.
struct GlassWork {
  int first = 0, count = 0;
  uint32_t room = 0;
  bool again = false;         // a kept room looked at again
  double eye[3] = {0, 0, 0};  // where the room is seen from
};

// The figures as one pane mirrors them. The view is the frame's own from the eye's image behind the
// pane, its left and right swapped, so the figures' pipelines draw it as they draw the frame (front
// faces stay front faces). Places in it are from the FRAME'S OWN eye, so draws staged for the frame
// are drawn as they are. `eye_delta`'s w 1 marks such a block and its sixth plane is the pane, by
// which render/morph.wgsl leaves out who stands behind it, looks from the image, and shows whole a
// player's own figure that the first person cuts off below the neck or hides (MorphDraw::cut).
struct GlassMirror {
  bool on = false;                         // this frame's: draw the figures into it
  double eye[3] = {0, 0, 0};               // the eye's image (world m)
  double normal[3] = {0, 0, 0}, from = 0;  // the pane's plane: dot(p, normal) = from
  FrameUniforms view{};                    // its block, as `uniforms` holds it
  uint32_t width = 0, height = 0;
  wgpu::Buffer uniforms;
  wgpu::Texture colour, motion, depth;
  wgpu::TextureView colour_view, motion_view, depth_view;
};
// Whether a body of radius `radius` at `at` may stand in the mirror's picture: before the pane.
bool in_glass_mirror(const GlassMirror& mirror, const double at[3], double radius);
// Turns the frame's block `u` into the mirror's by its plane, and sets the mirror's `eye`.
void turn_to_mirror(FrameUniforms& u, const FrameView& view, GlassMirror& mirror);

// A part of the level that moves (a door, a lift): `count` corners from `first` on of the level's
// (`set_glass_level`), and where it stands now.
struct GlassMover {
  uint32_t first = 0, count = 0;
  float place[12] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0};  // three rows: world m
};

// WHERE THE MIRRORED WAYS END: the level's bare triangles turned over the panes' planes, drawn from
// the frame's eye where those panes lie on the screen (render/glass_shape.wgsl). The depth says how
// far along each pixel's mirrored ray the level is met, so an edge in a pane is the level's own and
// the kept room only gives the colour there. The stencil says whose plane a pixel is.
struct GlassShape {
  static constexpr size_t kMost = 8;  // planes a frame
  struct Plane {
    double normal[3] = {0, 0, 0}, from = 0;
    bool made = false;
    // Of the still triangles, corner numbers: those wholly before the plane, those across it, and
    // the sky's.
    wgpu::Buffer list, turn;
    wgpu::BindGroup group;
    uint32_t whole = 0, across = 0, sky = 0;
  };
  std::vector<Plane> planes;  // the plan's, each once
  std::vector<int> plane_of;  // a sheet's, -1: a slab's rim
  std::vector<int> picked;    // this frame's

  std::vector<float> corners;  // the level's, xyz, three a triangle, then the sky's
  uint32_t level = 0;          // the corners before the sky's
  uint32_t still = 0;          // the corners of what never moves, the first ones
  wgpu::Buffer vertices, view, ways, pane_vertices;
  wgpu::BindGroupLayout view_layout, turn_layout;
  wgpu::BindGroup view_group;
  uint32_t p_pane = 0, p_whole = 0, p_across = 0, p_sky = 0;
  uint32_t width = 0, height = 0;  // the picture's, whether there is a level or not
  wgpu::Texture depth;
  wgpu::TextureView target, depth_view, stencil_view;
};

struct Glass {
  GlassSettings settings;
  GlassMirror mirror;
  GlassShape shape;
  RoomProbe rooms;
  wgpu::Texture face_colour, face_depth;  // what the game draws a face into
  wgpu::TextureView face_colour_view, face_depth_view;
  wgpu::Buffer face_uniforms[6];

  glass::Plan plan;
  struct Bounds {
    double lo[3], hi[3];
  };
  std::vector<Bounds> bounds;  // a sheet's

  // A kept room: whose stand it is and how far along.
  struct Kept {
    int stand = -1;
    int drawn = 0;  // faces of its first look
    int next = 0;   // the face looked at again next
    bool ready = false;
    double since = 0;  // when it was
    // When it was last wanted; one never given out is older than any clock, below 0 too.
    double age = -std::numeric_limits<double>::infinity();
  };
  std::vector<Kept> kept;
  GlassWork work;
  bool soften = false;  // the room's softened levels are due this frame
  double clock = -std::numeric_limits<double>::infinity();  // the last frame's time, s
  uint64_t frame = 0;

  std::vector<uint32_t> order;  // this frame's sheets, the farthest first
  std::vector<float> stand_rows;

  wgpu::BindGroupLayout pane_layout, picture_layout;
  wgpu::Buffer corners, sheets, edges, stands, params, lamps;
  wgpu::Sampler room_sampler, picture_sampler;
  wgpu::BindGroup pane_group;
  std::vector<wgpu::Texture> pictures;
  std::vector<wgpu::BindGroup> picture_groups;
  uint32_t p_through = 0, p_light = 0;
};

void create_glass(gpu::Device& device, gpu::PipelineSet& pipelines, Glass& glass,
                  const GlassSettings& settings = {});

// The frame's time to the kept rooms, for prepare_glass. A clock that goes back (a recording wound
// back, a new run) leaves none of them wanted later than now, which would hold it for ever, nor
// still to fade in: those that are whole show at once.
void follow_glass_clock(Glass& glass, double now);

// The mirror's targets for a picture of this size (again whenever it changes).
void bind_glass_targets(gpu::Device& device, Glass& glass, uint32_t width, uint32_t height);

// The level's windows (`pictures` by glass::Sheet::picture); an empty plan: none. Every kept room
// is let go. May be called at any time (a new level).
void set_glass(gpu::Device& device, Glass& glass, const glass::Plan& plan,
               std::span<const glass::Picture> pictures);

// The level as its kept rooms show it: every triangle the game draws into a room's face (no sky, no
// pane, no figure), corners xyz in world m, those that never move first (`still` corners) and each
// moving part's in one run, at its own place. `sky`: the faces the level shows its sky on, which
// hide whatever of it lies behind them; left out, that shows in the mirror. No corners:
// where a mirrored ray ends is guessed from the kept rooms, which leaves loose edges. After or
// before set_glass, once a level.
void set_glass_level(gpu::Device& device, Glass& glass, std::span<const float> corners,
                     uint32_t still, std::span<const float> sky = {});

// This frame's panes and rooms. `frame` is the frame's own block, filled. `hidden`, when given, is
// a flag a sheet the game knows cannot be seen (its cell is not visible from the eye's). `figures`:
// there is someone to mirror (the player's own body too).
const GlassWork& prepare_glass(gpu::Device& device, Glass& glass, const FrameView& view,
                               const FrameUniforms& frame, std::span<const GlassLamp> lamps = {},
                               std::span<const uint8_t> hidden = {}, bool figures = false);
// How many of the plan's kept rooms are whole and shown.
int glass_rooms_ready(const Glass& glass);

// Face `face` (of the work) as the game drew it, into its room; then once, after the last face:
void encode_glass_keep(const Glass& glass, const gpu::PipelineSet& pipelines, FrameRecorder& rec,
                       wgpu::CommandEncoder& encoder, int face);
void encode_glass_soften(const Glass& glass, const gpu::PipelineSet& pipelines, FrameRecorder& rec,
                         wgpu::CommandEncoder& encoder);

// "glass.shape": where the panes' mirrored ways end. Every frame before draw_glass; `movers` as
// they stand in it (at most kMaxGlassMovers). Nothing without a level or a pane in view.
void encode_glass_shape(gpu::Device& device, Glass& glass, const gpu::PipelineSet& pipelines,
                        FrameRecorder& rec, wgpu::CommandEncoder& encoder,
                        std::span<const GlassMover> movers = {});

// The panes over the world, the farthest first.
void draw_glass(const Glass& glass, const gpu::PipelineSet& pipelines, OverPass& over,
                const FrameGroup& frame);

// glass_shape.cpp's halves of create_glass, bind_glass_targets, set_glass and prepare_glass.
void create_glass_shape(gpu::Device& device, gpu::PipelineSet& pipelines, GlassShape& shape);
void bind_glass_shape(gpu::Device& device, GlassShape& shape);
void plan_glass_shape(gpu::Device& device, GlassShape& shape, const glass::Plan& plan);
void pick_glass_shape(gpu::Device& device, Glass& glass, const double eye[3],
                      const FrameUniforms& frame);
// The corners' numbers of the triangles before the plane: those wholly before it, `whole` numbers,
// then those that reach through it. One behind it or in it is mirrored nowhere.
std::vector<uint32_t> triangles_before(std::span<const float> corners, const double normal[3],
                                       double from, uint32_t& whole);
// How much of the view sheet `i` fills, roughly (sr).
double glass_sheet_fills(const Glass& glass, size_t i, const double eye[3]);

}  // namespace ge::render
