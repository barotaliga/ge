// MESHLETS DRAWN (M105l; docs/rendering.md § Geometry and resources): a mesh cut into meshlets
// (render/meshlets.hpp) drawn two ways that give the same picture. On a GPU with mesh shaders the
// native side device draws it (`SideMeshletMesh`): one workgroup a visible meshlet, into a side
// image Dawn's frame can share. Everywhere else Dawn draws it (`DawnMeshletMesh`): the meshlets'
// triangles laid out as one index list in meshlet order, each run of visible meshlets one indexed
// draw. Both take the same view and keep the same meshlets: `visible_meshlets` drops a meshlet
// whose bounding sphere lies outside the view and one that faces away from the eye as a whole (its
// normal cone), and both cull the triangles that face away (counter-clockwise is the front).
//
//   std::vector<uint32_t> keep;
//   visible_meshlets(meshlets.meshlets, view.view_proj, view.eye, keep);     // what either path
//   draws SideMeshletMesh side;  create_side_meshlets(vk, meshlets, positions, side, &why);
//   draw_side_meshlets(side, image, view, clear, &why);            // culls, then draws, waits
//   DawnMeshletMesh dawn;  create_dawn_meshlets(device, meshlets, positions, format, dawn, &why);
//   draw_dawn_meshlets(device, dawn, encoder, target_view, view, clear);
//
// With depth (made so), the nearest triangle wins on both paths: the side pass writes the depth
// out as an R32F side image (SideImageUse::depth) beside its colour, Dawn's into a Depth32Float
// target; `copy_side_depth` (render/side_depth.hpp) puts the side's into Dawn's frame.
//
// ge:summary Meshlets drawn by the side device's mesh shader or by Dawn's indexed draws, same cull
// ge:keywords render meshlets mesh-shaders meshlet-draw cluster-culling frustum normal-cone
// ge:keywords side-path vulkan indexed-draw fallback visible_meshlets
// ge:skill render gpu
// ge:test tests/render_meshlet_draw_test.cpp
#pragma once

#include <cstdint>
#include <span>
#include <string>
#include <vector>

#include "gpu/device.hpp"
#include "gpu/native/vulkan_side.hpp"
#include "render/meshlets.hpp"

namespace ge::render {

// The camera a meshlet draw sees by: the view-projection (column-major, WebGPU's clip space: x
// and y in -1..1 with y up, z in 0..1), the eye in the mesh's space and the colour it is drawn in.
struct MeshletView {
  float view_proj[16] = {};
  float eye[3] = {};
  float colour[4] = {1.0f, 1.0f, 1.0f, 1.0f};
};

// The meshlets a draw keeps, in order: those whose sphere reaches into the view and that do not
// face away from `eye` as a whole.
void visible_meshlets(std::span<const Meshlet> meshlets, const float view_proj[16],
                      const float eye[3], std::vector<uint32_t>& out);

struct SideMeshletMesh {
  gpu::VulkanSide* side = nullptr;
  gpu::VulkanSide::PipelineId pipeline = 0;
  // Meshlet records, vertices, triangles, positions, visible numbers (the last rewritten a draw).
  gpu::VulkanSide::BufferId buffers[5] = {};
  std::vector<Meshlet> meshlets;  // the bounds the cull reads
  std::vector<uint32_t> visible;
  bool depth = false;  // tests depth and writes it out (draws take a depth image)
};

// The mesh's buffers and the pass's pipeline on the side device, with `depth` one that tests
// depth and writes it out. False with `why` where the GPU has no mesh shaders or the driver
// refuses them (draw it with Dawn instead).
bool create_side_meshlets(gpu::VulkanSide& side, const Meshlets& meshlets,
                          std::span<const float> positions, SideMeshletMesh& out, std::string* why,
                          bool depth = false);

// Clear `image` to `clear_rgba`, draw the visible meshlets over it and wait. A mesh made with
// depth also takes `depth`, a SideImageUse::depth image of the same size: cleared to 1 (far) and
// left holding the depth of every pixel drawn.
bool draw_side_meshlets(SideMeshletMesh& s, gpu::VulkanSide::ImageId image, const MeshletView& view,
                        const float clear_rgba[4], std::string* why,
                        gpu::VulkanSide::ImageId depth = 0);

struct DawnMeshletMesh {
  wgpu::Buffer positions, indices, uniform;
  wgpu::BindGroup group;
  wgpu::RenderPipeline pipeline;
  std::vector<Meshlet> meshlets;
  std::vector<uint32_t> first_index;  // each meshlet's first entry in `indices`
  std::vector<uint32_t> visible;
  bool depth = false;  // tests against a Depth32Float target (draws take its view)
};

// The mesh's buffers and a pipeline drawing into a `format` target, with `depth` testing against
// a Depth32Float one too (less, written). False with `why` on a mesh with no triangles.
bool create_dawn_meshlets(gpu::Device& device, const Meshlets& meshlets,
                          std::span<const float> positions, wgpu::TextureFormat format,
                          DawnMeshletMesh& out, std::string* why, bool depth = false);

// Record a pass clearing `target` to `clear_rgba` (and a mesh made with depth, `depth` to 1) and
// drawing the visible meshlets over it (the view goes up by a queue write before the pass). A null
// `clear_rgba` keeps what both targets hold: drawing over a frame another pass began, such as the
// side device's colour and depth taken in (render/side_image_in.hpp).
void draw_dawn_meshlets(gpu::Device& device, DawnMeshletMesh& d, wgpu::CommandEncoder& encoder,
                        const wgpu::TextureView& target, const MeshletView& view,
                        const float clear_rgba[4], const wgpu::TextureView& depth = {});

}  // namespace ge::render
