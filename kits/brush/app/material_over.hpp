// A MATERIAL'S OWN STAGES PLAYED OVER THE MODERN FRAME. The modern look draws a 46 map one
// picture a surface under the engine's light (bsp_draw.hpp over brush/material_face.hpp), and a
// surface with no picture has nothing to show there: a flame, a beam of light, a teleporter's
// glow, a mark laid over a wall, a plain colour. A surface with a picture loses what its later
// stages add to it: a lamp's glow that pulses, an energy scrolling over a pad, a shine. Those
// are drawn here the way the classic
// picture draws them, stage by stage (material_draw.hpp), INTO the modern frame: after its
// surfaces, tested against their depth, each stage's colour turned into light at the frame's
// white (material_scene.hpp's `over_parts`) so the frame's bloom and tone curve take them as
// they take everything else. A map's own sky (its far box and cloud layers) is played the same
// way, at the far plane, where the frame's surfaces left the depth clear.
//
//   OverDraw over;
//   // the frame's own pictures made without the light played here:
//   //   material_pictures(map, book, files, true)
//   const std::vector<uint32_t> only = textures_played_over(map, book, files, true);
//   open_over(device, pipelines, map, book, pictures, look, only, over, &why);   // at load
//   pipelines.finish(device);
//   // a frame, after the frame's own surfaces are encoded:
//   prepare_over(device, over, eye, uniforms, options.brightness);
//   encode_over(device, over, pipelines, rec, encoder, targets, frame_group);
//
// - **Only the textures asked for** are in its scene (`build_material_scene`'s `only`), so the
//   pictures the modern scene already holds are not read twice.
// - **The frame's white** is a number only the frame's shaders can work out (the sky's light on
//   a white face); `FrameWhite` has it written into one texel a frame, which the stages read.
// - **The frame's own projection** places the stages (`frame_clip_rows`), so their depth is the
//   frame's to within the rounding of two routes; every stage is drawn a hair nearer the eye,
//   and a decal a little more, so a mark on a wall never fights the wall.
// - **A portal or a mirror** is a hole in the frame's own surfaces (its material is looked
//   through, brush/material_face.hpp), filled here: the frame's renderer draws the map once
//   more from the eye the portal gives (`over_portal`, then `portal_frame` for that view's
//   block), the stages are played over that view too (`encode_over_portal`), and the surface
//   shows the view's picture texel for pixel before its own stages are played over it.
//
//   PortalView through;
//   if (over_portal(over, eye, &through)) {
//     portal_frame(uniforms, eye, through, view_proj, inverse, eye_m, plane);
//     ... the frame's renderer draws the view (bsp_views.hpp's `prepare_bsp_portal`) ...
//     prepare_over(device, over, eye, uniforms, brightness, &the_view's_uniforms);
//   }
//   // encoded before the frame's own surfaces:
//   encode_bsp_portal(...); encode_over_portal(device, over, pipelines, rec, encoder, ...);
//
// ge:summary A 46 map's picture-less materials, fog, portals and own sky played stage by stage
// ge:summary over the modern frame
// ge:keywords material over material-over played-over modern-look additive flame beam glow decal
// ge:keywords own-sky sky-box cloud-layers frame-white open_over prepare_over encode_over
// ge:keywords frame_clip_rows hdr light stage q3 portal mirror over_portal portal_frame
// ge:keywords encode_over_portal window
// ge:skill brush render
// ge:test tests/brush_material_over_test.cpp
#pragma once

#include <cstdint>
#include <span>
#include <string>

#include "brush/app/material_draw.hpp"
#include "brush/app/material_portal.hpp"
#include "brush/app/material_scene.hpp"
#include "gpu/device.hpp"
#include "gpu/pipeline.hpp"
#include "render/frame.hpp"

namespace ge::brush::app {

// The share of the depth what the eye holds is drawn in, at the near end: the world behind it
// keeps the rest, so the held weapon is always in front of what it would reach into. Over another
// frame (its depth 1 at the near plane) that is from 1 - kHeldDepth to 1.
inline constexpr float kHeldDepth = 0.3f;

// One texel holding the frame's white, written each frame.
struct FrameWhite {
  wgpu::Texture texture;
  wgpu::TextureView view;
  uint32_t pipeline = 0;
};
void create_frame_white(gpu::Device& device, gpu::PipelineSet& pipelines, FrameWhite& white);
// After the frame's uniforms and its sky's tables are written for the frame.
void encode_frame_white(const FrameWhite& white, const gpu::PipelineSet& pipelines,
                        render::FrameRecorder& rec, wgpu::CommandEncoder& encoder,
                        const render::FrameGroup& frame);

// The frame's colour copied into the draw's `under` picture before the first stage that reads
// it (OverColour's `under_*`), so such a stage blends as the classic picture does.
struct FrameUnder {
  wgpu::BindGroupLayout layout;
  uint32_t pipeline = 0;
  // The frame's colour, and the sky scene's view's.
  struct Read {
    wgpu::BindGroup group;     // over `colour`
    WGPUTextureView colour{};  // the colour the group reads, compared, never used
  };
  Read frame, scene;
};
void create_frame_under(gpu::Device& device, gpu::PipelineSet& pipelines, FrameUnder& under);

// The rows that take a point in map units, measured from the eye, to the clip space of a frame
// whose block holds `view_proj` (the engine's: metres from the eye, y up, column by column).
void frame_clip_rows(const float view_proj[16], float rows[4][4]);

struct OverDraw {
  MaterialScene scene;
  MaterialDraw draw;
  FrameWhite white;
  FrameUnder under;
  float rows[4][4] = {};         // of the frame last prepared
  float portal_rows[4][4] = {};  // and of the view through a portal, when it looked through one
  float scene_rows[4][4] = {};   // and of the sky scene's, when it had one
  bool white_written = false;    // this frame's, by the first view drawn over
  float mirror_rows[4][4] = {};  // and of the pane's that mirrors the meshes
  uint32_t textures = 0;         // of the map, played over
  uint32_t runs = 0;             // the scene's
};

// Everything built at load for the stages `only` marks (a texture of `map` each, a bit a stage:
// brush/material_face.hpp's `textures_played_over`); false, with `why`, when the map has no
// materials. `pipelines.finish` after it.
bool open_over(gpu::Device& device, gpu::PipelineSet& pipelines, const Map& map,
               const MaterialBook& book, const PictureSource& pictures, const MaterialLook& look,
               std::span<const uint32_t> only, OverDraw& over, std::string* why = nullptr,
               const wgpu::TextureView* window = nullptr);

// The same in two steps, for a loader that reads on one thread and uploads on another: with
// `over.scene` built already (`build_material_scene` with `only`), everything of the GPU's.
// `meshes`: the most a frame's meshes that are not the map come to (`MaterialView::meshes`: a
// game's figures and effects, whose materials joined `over.scene` before this); its lights are
// not taken, the frame's renderer lights the map.
void create_over(gpu::Device& device, gpu::PipelineSet& pipelines, std::span<const uint32_t> only,
                 OverDraw& over, const wgpu::TextureView* window = nullptr,
                 const MeshRoom& meshes = {});

// Another picture for the window its portal surfaces show (the view's target made anew at a new
// size); only for a draw opened with one.
void set_over_window(OverDraw& over, const wgpu::TextureView& window);

// The view through a portal or a mirror the frame from `eye` looks through (the first of the
// map's portal surfaces in the picture that `eye.portals` stands something at), or false. Only
// a draw opened with a `window` shows one.
bool over_portal(OverDraw& over, const MaterialView& eye, PortalView* through);

// That view's block for the frame's renderer, off the frame's own `frame` (drawn from `eye`):
// its `view_proj` and `inverse` (the frame's with the view's axes turned onto the eye's, so
// the portal's surface lies in both pictures on the same pixels), its eye in metres and the
// plane (a . p + d >= 0 kept, p in metres) nothing behind which is drawn.
void portal_frame(const render::FrameUniforms& frame, const MaterialView& eye,
                  const PortalView& through, float view_proj[16], float inverse[16], float eye_m[3],
                  float plane[4]);
// The same off the frame's eye as its axes (a teleporter's view, tele_view.hpp).
void portal_frame(const render::FrameUniforms& frame, const SceneEye& own,
                  const PortalView& through, float view_proj[16], float inverse[16], float eye_m[3],
                  float plane[4]);

// THE MESHES AS A PANE OF GLASS MIRRORS THEM (a game's own figures; render/glass.hpp's GlassMirror
// drawn by a 46 map's materials): that picture's block, whose places are from the frame's eye, and
// the pane's plane (engine metres: dot(p, normal) = from).
struct OverMirror {
  const render::FrameUniforms* view = nullptr;
  double normal[3] = {0, 0, 0}, from = 0;
};

// A frame's draws for `eye` (the classic picture's eye: map units and degrees, the same eye the
// frame is drawn from, with its fields of view) over the frame whose block is `frame`.
// `white_share`: the share of the frame's white a display value of 1 stands for (bsp_draw.hpp's
// `Options::brightness`). `eye.sight` leaves out what the eye's place cannot see. `eye.meshes`
// are drawn (a draw made with room for them); its models and lights are not: the frame's
// renderer moves the map's own models and lights the map.
// `portal`: the block of the view through `over_portal`'s portal, when the frame's renderer
// drew it this frame (null: no view is looked through, and portal surfaces show nothing).
// `scene`: the block of the sky scene's view (`eye.distance.scene`), when one was drawn
// (sky_behind.hpp): the sky is then played in that view, not in the frame's own.
// `mirror`: a pane that mirrors `eye.meshes` this frame; none is while a portal is looked through.
void prepare_over(gpu::Device& device, OverDraw& over, const MaterialView& eye,
                  const render::FrameUniforms& frame, double white_share,
                  const render::FrameUniforms* portal = nullptr,
                  const render::FrameUniforms* scene = nullptr, const OverMirror* mirror = nullptr);

// The mirrored meshes over `colour` and `depth` (the frame's formats; what the engine's own figures
// were drawn into first): the pass "material.over.glass", none when nothing is mirrored.
void encode_over_mirror(gpu::Device& device, OverDraw& over, const gpu::PipelineSet& pipelines,
                        render::FrameRecorder& rec, wgpu::CommandEncoder& encoder,
                        const wgpu::TextureView& colour, const wgpu::TextureView& depth,
                        const render::FrameGroup& frame);

// The draws over the view through a portal (`colour` and `depth`, the frame's formats and its
// sky's pixels at the cleared depth; `frame` the frame's own group, for its white): the pass
// "material.over.portal", empty when the frame last prepared looks through none. Before the
// frame's own surfaces and `encode_over`.
void encode_over_portal(gpu::Device& device, OverDraw& over, const gpu::PipelineSet& pipelines,
                        render::FrameRecorder& rec, wgpu::CommandEncoder& encoder,
                        const wgpu::TextureView& colour, const wgpu::TextureView& depth,
                        const render::FrameGroup& frame);

// The same over the sky scene's view, `width` by `height`: the pass "material.over.scene", none
// without one.
void encode_over_scene(gpu::Device& device, OverDraw& over, const gpu::PipelineSet& pipelines,
                       render::FrameRecorder& rec, wgpu::CommandEncoder& encoder,
                       const wgpu::TextureView& colour, const wgpu::TextureView& depth,
                       uint32_t width, uint32_t height, const render::FrameGroup& frame);

// The white's texel (unless one of the two above wrote it this frame), then the draws over
// `targets`' colour and depth: the pass "material.over". `turn` splits them for a frame that
// darkens or reads what is solid before the rest goes over it (an ambient occlusion off the
// depth): the solid surfaces and things alone, then, in a second call, the rest, whose pass is
// "material.over.blend".
enum class OverTurn : uint8_t { all, solids, rest };
void encode_over(gpu::Device& device, OverDraw& over, const gpu::PipelineSet& pipelines,
                 render::FrameRecorder& rec, wgpu::CommandEncoder& encoder,
                 const render::FrameTargets& targets, const render::FrameGroup& frame,
                 OverTurn turn = OverTurn::all);

}  // namespace ge::brush::app
