// THE ROOM ROUND THE EYE (docs/rendering.md § Reflections): a small colour cube of the world seen
// from the eye, the distance to what each texel shows in its alpha, for the reflections the
// screen cannot hold. A shiny floor's mirror (and a wet pool's, and the water's) is marched
// first through the last frame's picture (render/mirror.hpp); where the reflected ray leaves the
// picture (the view tilted down at a floor, a wall button behind and above the eye) the screen
// knows nothing, and the reflection used to vanish. The cube does not end at the screen's edge:
// the reflected ray is marched once more through it (render/wgsl/room_probe.wgsl's
// `probe_along`) and the screen's share fades into what the cube found.
//
// - THE CUBE: kHdrFormat, `size` texels a face, six faces; each face a 90 degree view from the
//   eye (`cube_face_matrices`: camera-relative, reversed depth with no far plane, as the frame's
//   own), drawn by the game (the world as it draws a second view, the models left out) into a
//   target of its own, then KEPT into the face's layer (`encode_room_probe_keep`): the colour,
//   and in alpha the distance from the eye (m; 0 where nothing was drawn or a sky face shows, its
//   colour's alpha 0), so the march knows where a ray meets a wall.
// - FROM THE EYE, EVERY FRAME: the six faces are drawn each frame from the frame's own eye, so
//   the cube's centre is the eye and its readers need no centre of their own (a ray's point
//   relative to the eye is relative to the cube); no face is ever stale.
// - SOFTENED, for the rough surfaces (`create_room_probe(..., soft)`, `encode_room_probe_soften`
//   once a frame's faces are kept): the cube's lower levels, each the one above blurred across the
//   faces' edges, so brushed steel reflects its room with one look instead of many scattered ones.
//   A softened level holds rgb times the share of it that shows something, and that share in
//   alpha; level 0 is as it was, and a reader that looks at level 0 alone sees no difference.
// - ROOMS THAT STAND STILL (`RoomProbeSettings::rooms`, `still`): the same cube seen from places in
//   the world instead of from the eye, several of them in one cube array (`array<layer>` in a
//   shader), for what must mirror a room no eye stands in: a window's pane (render/glass.hpp). Each
//   is drawn once, a face at a time, and seldom again; a face may be blended over the one it had
//   (`share`), so a lamp's change comes in softly. A still room keeps what lies past the world too:
//   nothing drawn is that colour `kRoomProbeFar` away, so a pane outdoors mirrors the sky.
//   Its alpha is how NEAR the surface is (1/m), not how far: that runs straight over a flat wall
//   from texel to texel, so a reader finds the wall between texels too. Its softened levels keep
//   the nearest in alpha, so one look says how near anything in a wide stretch can be. Drawn `fine`
//   times finer than it is kept, each texel is the mean of what it covers and an edge is no stair.
// - OFF: readers bind a blank (`make_blank_cube`: 1 texel a face), and the march returns nothing
//   where the cube is that small, as the mirror's does for its 1 x 1 blank.
//
// ge:summary The room round the eye: a colour cube with distances, the reflections' fallback
// ge:keywords render room-probe reflection-probe cube-probe cubemap reflection fallback
// ge:keywords create_room_probe cube_face_matrices encode_room_probe_keep probe_along
// ge:keywords cube_face_uniforms cube-array still-room rooms
// ge:keywords r_reflections_probe make_blank_cube encode_room_probe_soften prefilter mips rough
// ge:skill render
// ge:test tests/render_room_probe_test.cpp
#pragma once

#include <cstdint>
#include <vector>

#include "gpu/device.hpp"
#include "gpu/pipeline.hpp"
#include "render/frame.hpp"

namespace ge::render {

inline constexpr uint32_t kRoomProbeSize = 128;    // texels a face (r_reflections_probe 1)
inline constexpr uint32_t kRoomProbeSoft = 5;      // levels under the sharp one, at most
inline constexpr uint32_t kRoomProbeMostSoft = 8;  // the same for `RoomProbeSettings::soft`
inline constexpr double kRoomProbeFar =
    2000;  // m: how far a still room's sky is (the keep shader's)
inline constexpr double kRoomProbeNear = 0.05;  // m: the faces' near plane

struct RoomProbeSettings {
  uint32_t size = kRoomProbeSize;  // texels a face
  uint32_t soft = 0;  // softened levels under the sharp one, at most kRoomProbeMostSoft
  uint32_t rooms = 1;
  bool still = false;  // rooms at places of their own: `cube_view` is a cube array, the sky is kept
  double sky = 1;      // a still room's sky, times this
  uint32_t fine = 1;   // a still room's faces are drawn this many times finer, each way
};

struct RoomProbe {
  uint32_t size = 0, levels = 1;  // levels: 1, or with the softened ones
  uint32_t rooms = 1;
  bool still = false;
  wgpu::Texture cube;                          // the six faces, a room after another
  wgpu::TextureView cube_view;                 // as a cube (still: a cube array), every level
  std::vector<wgpu::TextureView> layer_views;  // each room's faces as 2D targets
  wgpu::BindGroupLayout layout;
  uint32_t p_keep = 0;
  wgpu::BindGroup keep[6];  // each face's: its drawn colour, its depth, its frame block
  wgpu::BindGroupLayout soften_layout;
  wgpu::Sampler sampler;
  uint32_t p_first = 0, p_next = 0;
  // Each softened level's, room by room: the one above, and its own.
  std::vector<wgpu::BindGroup> soften;
};

// A cube of 1 texel a face (zeros) and its cube view: what a reader binds where no room is drawn.
wgpu::Texture make_blank_cube(gpu::Device& device, const char* label, wgpu::TextureView& view);

// The view of face `face` (0 .. 5: +x, -x, +y, -y, +z, -z, the order and orientation a cube
// texture samples them in) from the eye, camera-relative: `vp` maps a camera-relative point to
// clip space (the depth `near_m` / distance along the face's axis, reversed, no far plane), `inv`
// back. Column-major, as FrameUniforms keeps them.
void cube_face_matrices(int face, double near_m, float vp[16], float inv[16]);

// The frame block `u` (the frame's own, filled) turned to face `face` of a cube of `size` texels a
// face seen from `eye` (world m): what a game draws a still room's face with. No fog of the
// screen's, no jitter and no motion in it.
void cube_face_uniforms(FrameUniforms& u, const double eye[3], int face, uint32_t size,
                        double near_m = kRoomProbeNear);

// The block's six frustum planes again off its `view_proj` (inside >= 0, unit), after one changed
// it.
void frustum_rows(FrameUniforms& u);

// The cube (`size` texels a face; `soft`: with the softened levels) and its passes' pipelines into
// the manifest.
void create_room_probe(gpu::Device& device, gpu::PipelineSet& pipelines, RoomProbe& probe,
                       uint32_t size = kRoomProbeSize, bool soft = false);
void create_room_probe(gpu::Device& device, gpu::PipelineSet& pipelines, RoomProbe& probe,
                       const RoomProbeSettings& settings);
// Face `face`'s keep group: the colour and depth the game drew the face into (`size` square) and
// the frame block it drew it with.
void bind_room_probe_face(gpu::Device& device, RoomProbe& probe, int face,
                          const wgpu::TextureView& colour, const wgpu::TextureView& depth,
                          const wgpu::Buffer& uniforms);
// "<label>" part `part` of `parts`: face `face`'s drawn colour and depth into room `room`'s layer;
// `share` below 1 (a still room's alone) blends the colour over the one it had.
void encode_room_probe_keep(const RoomProbe& probe, const gpu::PipelineSet& pipelines,
                            FrameRecorder& rec, wgpu::CommandEncoder& encoder, int face,
                            const char* label, int part, int parts, uint32_t room = 0,
                            double share = 1);
// "room.soften": room `room`'s softened levels off its six faces as they are kept now; nothing for
// a cube made without them.
void encode_room_probe_soften(const RoomProbe& probe, const gpu::PipelineSet& pipelines,
                              FrameRecorder& rec, wgpu::CommandEncoder& encoder, uint32_t room = 0);

}  // namespace ge::render
