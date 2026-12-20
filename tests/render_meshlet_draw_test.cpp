// Meshlets drawn by a mesh shader on the native side path's Vulkan device: a grid over the whole
// clip square cut by `render::build_meshlets` into small meshlets, uploaded as storage buffers and
// drawn one workgroup a meshlet, covers every pixel in several meshlets' colours; a push constant
// that moves the grid off the target leaves only the clear. Runs where the side device has mesh
// shaders (lavapipe has them); elsewhere it returns at once. Then the meshlet pass itself
// (render/meshlet_draw.hpp): a sphere drawn in perspective by the side device's mesh shader and by
// Dawn's indexed draws gives the same pixels, both keeping the same meshlets; with depth both keep
// the nearest of two spheres, and Dawn takes the side pass's depth (R32F) into its own exactly.
//
// ge:summary Tests for meshlets drawn by a mesh shader on the side path, from storage buffers
// ge:keywords test render meshlets mesh-shaders vulkan_side storage-buffer push-constants
// ge:keywords meshlet-draw visible_meshlets readback-match side-depth depth-copy
// ge:skill render gpu testing
#include <cmath>
#include <cstdint>
#include <cstring>
#include <set>
#include <span>
#include <string>
#include <vector>

#include "check.hpp"
#include "gpu/native/vulkan_side.hpp"
#include "gpu/target.hpp"
#include "gpu_support.hpp"
#include "gpu_vulkan_side_meshlet_shader.hpp"
#include "gpu_vulkan_side_shaders.hpp"
#include "render/frame.hpp"
#include "render/meshlet_draw.hpp"
#include "render/meshlets.hpp"
#include "render/side_depth.hpp"
#include "render/side_image_in.hpp"

namespace {

namespace r = ge::render;
using ge::gpu::VulkanSide;

template <class T>
std::vector<uint8_t> bytes_of(const std::vector<T>& v) {
  std::vector<uint8_t> out(v.size() * sizeof(T));
  if (!out.empty()) std::memcpy(out.data(), v.data(), out.size());
  return out;
}

// A sphere of radius 1 at `centre`, `rings` by `segments` quads, every triangle wound
// counter-clockwise seen from outside.
void sphere(const float centre[3], int rings, int segments, std::vector<float>& pos,
            std::vector<uint32_t>& idx) {
  const float pi = 3.14159265f;
  for (int r = 0; r <= rings; ++r) {
    const float t = pi * static_cast<float>(r) / static_cast<float>(rings);
    for (int s = 0; s <= segments; ++s) {
      const float p = 2.0f * pi * static_cast<float>(s) / static_cast<float>(segments);
      pos.insert(pos.end(), {centre[0] + (std::sin(t) * std::cos(p)), centre[1] + std::cos(t),
                             centre[2] + (std::sin(t) * std::sin(p))});
    }
  }
  const auto at = [&](int r, int s) { return static_cast<uint32_t>((r * (segments + 1)) + s); };
  const auto add = [&](uint32_t a, uint32_t b, uint32_t c) {
    // Outward when the face's normal points away from the centre; else turned over.
    const float* A = &pos[size_t{a} * 3];
    const float* B = &pos[size_t{b} * 3];
    const float* C = &pos[size_t{c} * 3];
    const float u[3] = {B[0] - A[0], B[1] - A[1], B[2] - A[2]};
    const float v[3] = {C[0] - A[0], C[1] - A[1], C[2] - A[2]};
    const float n[3] = {(u[1] * v[2]) - (u[2] * v[1]), (u[2] * v[0]) - (u[0] * v[2]),
                        (u[0] * v[1]) - (u[1] * v[0])};
    const float out =
        (n[0] * (A[0] - centre[0])) + (n[1] * (A[1] - centre[1])) + (n[2] * (A[2] - centre[2]));
    if (out >= 0.0f) {
      idx.insert(idx.end(), {a, b, c});
    } else {
      idx.insert(idx.end(), {a, c, b});
    }
  };
  for (int r = 0; r < rings; ++r) {
    for (int s = 0; s < segments; ++s) {
      if (r > 0) add(at(r, s), at(r, s + 1), at(r + 1, s));
      if (r < rings - 1) add(at(r, s + 1), at(r + 1, s + 1), at(r + 1, s));
    }
  }
}

// A camera at (0, 0, 3) looking down -z, 60 degrees high, square, WebGPU's depth 0..1.
r::MeshletView camera() {
  r::MeshletView v;
  const float f = 1.0f / std::tan(0.5f * 1.0471976f);
  const float near_ = 0.1f, far_ = 100.0f;
  const float a = far_ / (near_ - far_), b = (near_ * far_) / (near_ - far_);
  const float m[16] = {f, 0, 0, 0, 0, f, 0, 0, 0, 0, a, -1, 0, 0, (-3.0f * a) + b, 3.0f};
  std::memcpy(v.view_proj, m, sizeof m);
  v.eye[2] = 3.0f;
  v.colour[0] = 0.0f;
  v.colour[1] = 1.0f;
  v.colour[2] = 0.0f;
  return v;
}

}  // namespace

TEST(meshlets_drawn_by_a_mesh_shader_cover_the_target_and_move_by_push_constant) {
  auto d = ge::test::test_device();
  if (!d || d->report.backend != "vulkan") return;
  std::string why;
  auto side = VulkanSide::open(*d, &why);
  if (!side || !side->caps().mesh_shaders) return;

  // A 6 by 6 grid of quads over the clip square, cut small so it makes several meshlets.
  constexpr int kN = 6;
  std::vector<float> pos;
  std::vector<uint32_t> idx;
  for (int y = 0; y <= kN; ++y) {
    for (int x = 0; x <= kN; ++x) {
      pos.insert(pos.end(), {(-1.0f + (2.0f * static_cast<float>(x) / kN)),
                             (-1.0f + (2.0f * static_cast<float>(y) / kN)), 0.0f});
    }
  }
  const auto at = [](int x, int y) { return static_cast<uint32_t>((y * (kN + 1)) + x); };
  for (int y = 0; y < kN; ++y) {
    for (int x = 0; x < kN; ++x) {
      idx.insert(idx.end(), {at(x, y), at(x + 1, y), at(x, y + 1)});
      idx.insert(idx.end(), {at(x + 1, y), at(x + 1, y + 1), at(x, y + 1)});
    }
  }
  const r::Meshlets ms = r::build_meshlets(pos, idx, 16, 12);
  CHECK(ms.meshlets.size() >= 6);
  std::vector<uint32_t> records;
  for (const r::Meshlet& m : ms.meshlets) {
    records.insert(records.end(),
                   {m.vertex_offset, m.triangle_offset, m.vertex_count, m.triangle_count});
  }
  std::vector<uint8_t> tris = ms.triangles;
  tris.resize((tris.size() + 3) / 4 * 4, 0);

  const VulkanSide::BufferId buffers[4] = {
      side->make_buffer(bytes_of(records), &why), side->make_buffer(bytes_of(ms.vertices), &why),
      side->make_buffer(tris, &why), side->make_buffer(bytes_of(pos), &why)};
  for (const VulkanSide::BufferId b : buffers) CHECK(b != 0);
  VulkanSide::MeshInputs inputs;
  inputs.storage_buffers = 4;
  inputs.push_bytes = 16;
  const VulkanSide::PipelineId pipeline =
      side->mesh_pipeline(ge::test::kSideMeshletSpirv, ge::test::kSideFragmentSpirv, &why, inputs);
  CHECK(pipeline != 0);
  if (pipeline == 0) return;
  const VulkanSide::ImageId image = side->make_image(32, 32, &why);
  const float magenta[4] = {1.0f, 0.0f, 1.0f, 1.0f};
  const auto draw = [&](float dx) {
    const float push[4] = {dx, 0.0f, 1.0f, 1.0f};  // offset xy, scale zw
    std::vector<uint8_t> px;
    const auto groups = static_cast<uint32_t>(ms.meshlets.size());
    CHECK(side->draw_mesh(image, pipeline, groups, magenta, &why, buffers,
                          std::span(reinterpret_cast<const uint8_t*>(push), sizeof(push))));
    CHECK(side->read_back(image, &px, &why));
    return px;
  };

  // In place: no pixel left magenta, and the meshlets' colours tell them apart.
  std::vector<uint8_t> px = draw(0.0f);
  CHECK(px.size() == size_t{32} * 32 * 4);
  size_t clear = 0;
  std::set<uint32_t> colours;
  for (size_t i = 0; i + 3 < px.size(); i += 4) {
    if (px[i] == 255 && px[i + 1] == 0 && px[i + 2] == 255) ++clear;
    colours.insert(px[i] | (uint32_t{px[i + 1]} << 8) | (uint32_t{px[i + 2]} << 16));
  }
  CHECK(clear == 0);
  CHECK(colours.size() >= ms.meshlets.size());

  // Pushed two units right: off the target, only the clear is left.
  px = draw(2.0f);
  size_t covered = 0;
  for (size_t i = 0; i + 3 < px.size(); i += 4) covered += px[i + 1] != 0 ? 1 : 0;
  CHECK(covered == 0);

  // A draw whose buffers do not match the pipeline's inputs is refused.
  CHECK(!side->draw_mesh(image, pipeline, 1, magenta, &why, std::span(buffers, 2)));
  CHECK(d->errors.load() == 0);
}

TEST(the_meshlet_pass_draws_the_same_pixels_on_the_side_device_and_on_dawn) {
  auto d = ge::test::test_device();
  if (!d) return;
  const float black[4] = {0.0f, 0.0f, 0.0f, 1.0f};
  constexpr uint32_t kSize = 64;
  const r::MeshletView view = camera();

  for (const float x : {0.0f, 1.6f}) {  // in the middle; then half out of the view on the right
    const float centre[3] = {x, 0.0f, 0.0f};
    std::vector<float> pos;
    std::vector<uint32_t> idx;
    sphere(centre, 12, 16, pos, idx);
    const r::Meshlets ms = r::build_meshlets(pos, idx, 32, 24);
    std::vector<uint32_t> keep;
    r::visible_meshlets(ms.meshlets, view.view_proj, view.eye, keep);
    // The far side faces away as a whole and is dropped; half out, fewer still.
    CHECK(!keep.empty());
    CHECK(keep.size() < ms.meshlets.size());

    // Dawn's indexed draws, everywhere.
    std::string why;
    r::DawnMeshletMesh dawn;
    CHECK(r::create_dawn_meshlets(*d, ms, pos, wgpu::TextureFormat::RGBA8Unorm, dawn, &why));
    ge::gpu::Target target = ge::gpu::create_target(*d, "test.meshlets", kSize, kSize);
    wgpu::CommandEncoder enc = d->device.CreateCommandEncoder();
    r::draw_dawn_meshlets(*d, dawn, enc, target.view, view, black);
    const wgpu::CommandBuffer cb = enc.Finish();
    d->queue.Submit(1, &cb);
    const ge::gpu::Image dawn_px = ge::gpu::read_now(*d, target);
    CHECK(dawn.visible == keep);
    size_t covered = 0;
    for (size_t i = 0; i + 3 < dawn_px.rgba.size(); i += 4) covered += dawn_px.rgba[i + 1] > 127;
    // The sphere's disc: radius 1 seen from 3 spans 0.61 of the half-height at 60 degrees, so
    // about pi * 19.6^2 pixels whole; centred near the right edge, a little over half of it.
    const size_t whole = 1206;
    CHECK(covered > (x == 0.0f ? whole * 9 / 10 : whole * 4 / 10));
    CHECK(covered < (x == 0.0f ? whole * 11 / 10 : whole * 8 / 10));
    CHECK(d->errors.load() == 0);

    // The side device's mesh shader, where it has one: the same pixels.
    if (d->report.backend != "vulkan") continue;
    auto side = VulkanSide::open(*d, &why);
    if (!side || !side->caps().mesh_shaders) continue;
    r::SideMeshletMesh mesh;
    CHECK(r::create_side_meshlets(*side, ms, pos, mesh, &why));
    const VulkanSide::ImageId image = side->make_image(kSize, kSize, &why);
    CHECK(r::draw_side_meshlets(mesh, image, view, black, &why));
    CHECK(mesh.visible == keep);
    std::vector<uint8_t> side_px;
    CHECK(side->read_back(image, &side_px, &why));
    CHECK(side_px.size() == dawn_px.rgba.size());
    size_t differ = 0;
    for (size_t i = 0; i + 3 < side_px.size() && i + 3 < dawn_px.rgba.size(); i += 4) {
      differ += (side_px[i + 1] > 127) != (dawn_px.rgba[i + 1] > 127);
    }
    // The same rasteriser either way; at most an edge pixel here and there may round apart.
    CHECK(differ <= covered / 100);
  }
}

TEST(the_meshlet_pass_culls_the_triangles_that_face_away_on_both_paths) {
  auto d = ge::test::test_device();
  if (!d) return;
  // Two triangles in one meshlet, side by side at z = 0 before the camera: the left one wound
  // counter-clockwise as seen (the front), the right one clockwise. The meshlet's normals point
  // both ways, so it is kept whole and each triangle is culled on its own.
  const std::vector<float> pos = {-1.0f, -1.0f, 0.0f, -0.1f, -1.0f, 0.0f, -0.1f, 1.0f,  0.0f,
                                  0.1f,  -1.0f, 0.0f, 1.0f,  1.0f,  0.0f, 1.0f,  -1.0f, 0.0f};
  const std::vector<uint32_t> idx = {0, 1, 2, 3, 4, 5};
  const r::Meshlets ms = r::build_meshlets(pos, idx);
  CHECK(ms.meshlets.size() == 1);
  const r::MeshletView view = camera();
  const float black[4] = {0.0f, 0.0f, 0.0f, 1.0f};
  constexpr uint32_t kSize = 64;
  // Green pixels left and right of the middle column.
  const auto halves = [&](const std::vector<uint8_t>& px, size_t* left, size_t* right) {
    *left = *right = 0;
    for (uint32_t y = 0; y < kSize; ++y) {
      for (uint32_t x = 0; x < kSize; ++x) {
        if (px[((size_t{y} * kSize) + x) * 4 + 1] <= 127) continue;
        ++*(x < kSize / 2 ? left : right);
      }
    }
  };

  std::string why;
  r::DawnMeshletMesh dawn;
  CHECK(r::create_dawn_meshlets(*d, ms, pos, wgpu::TextureFormat::RGBA8Unorm, dawn, &why));
  ge::gpu::Target target = ge::gpu::create_target(*d, "test.meshlets.cull", kSize, kSize);
  wgpu::CommandEncoder enc = d->device.CreateCommandEncoder();
  r::draw_dawn_meshlets(*d, dawn, enc, target.view, view, black);
  const wgpu::CommandBuffer cb = enc.Finish();
  d->queue.Submit(1, &cb);
  const ge::gpu::Image dawn_px = ge::gpu::read_now(*d, target);
  size_t left = 0, right = 0;
  halves(dawn_px.rgba, &left, &right);
  CHECK(left > 100);
  CHECK(right == 0);

  if (d->report.backend != "vulkan") return;
  auto side = VulkanSide::open(*d, &why);
  if (!side || !side->caps().mesh_shaders) return;
  r::SideMeshletMesh mesh;
  CHECK(r::create_side_meshlets(*side, ms, pos, mesh, &why));
  const VulkanSide::ImageId image = side->make_image(kSize, kSize, &why);
  CHECK(r::draw_side_meshlets(mesh, image, view, black, &why));
  std::vector<uint8_t> side_px;
  CHECK(side->read_back(image, &side_px, &why));
  size_t side_left = 0, side_right = 0;
  halves(side_px, &side_left, &side_right);
  CHECK(side_right == 0);
  CHECK(side_left + (left / 100) >= left && side_left <= left + (left / 100));
  CHECK(d->errors.load() == 0);
}

TEST(the_meshlet_pass_with_depth_keeps_the_nearest_surface_on_both_paths_and_dawn_takes_it) {
  auto d = ge::test::test_device();
  if (!d) return;
  // Two spheres, the second nearer the camera and to the right, overlapping the first.
  constexpr uint32_t kSize = 64;
  const float black[4] = {0.0f, 0.0f, 0.0f, 1.0f};
  const r::MeshletView view = camera();
  const float far_centre[3] = {0.0f, 0.0f, 0.0f};
  const float near_centre[3] = {0.7f, 0.0f, 1.0f};
  std::vector<float> far_pos, near_pos, both_pos;
  std::vector<uint32_t> far_idx, near_idx, both_idx;
  sphere(far_centre, 12, 16, far_pos, far_idx);
  sphere(near_centre, 12, 16, near_pos, near_idx);
  both_pos = far_pos;
  both_pos.insert(both_pos.end(), near_pos.begin(), near_pos.end());
  both_idx = far_idx;
  const auto shift = static_cast<uint32_t>(far_pos.size() / 3);
  for (const uint32_t i : near_idx) both_idx.push_back(i + shift);

  std::string why;
  const auto dawn_depth = [&](const std::vector<float>& pos, const std::vector<uint32_t>& idx) {
    const r::Meshlets ms = r::build_meshlets(pos, idx, 32, 24);
    r::DawnMeshletMesh mesh;
    CHECK(r::create_dawn_meshlets(*d, ms, pos, wgpu::TextureFormat::RGBA8Unorm, mesh, &why, true));
    ge::gpu::Target target = ge::gpu::create_target(*d, "test.meshlets.depth", kSize, kSize);
    const wgpu::Texture depth = r::make_texture(
        *d, "test.meshlets.depth", kSize, kSize, 1, wgpu::TextureFormat::Depth32Float,
        wgpu::TextureUsage::RenderAttachment | wgpu::TextureUsage::CopySrc);
    wgpu::CommandEncoder enc = d->device.CreateCommandEncoder();
    r::draw_dawn_meshlets(*d, mesh, enc, target.view, view, black, depth.CreateView());
    const wgpu::CommandBuffer cb = enc.Finish();
    d->queue.Submit(1, &cb);
    return r::read_red(*d, depth, 0, kSize, kSize, wgpu::TextureFormat::Depth32Float);
  };
  const std::vector<float> far_alone = dawn_depth(far_pos, far_idx);
  const std::vector<float> near_alone = dawn_depth(near_pos, near_idx);
  const std::vector<float> both = dawn_depth(both_pos, both_idx);
  CHECK(d->errors.load() == 0);
  // Where both spheres cover a pixel the nearer one's depth is the one kept, whichever meshlet was
  // drawn last; the overlap is a real part of the picture.
  size_t overlap = 0, wrong = 0;
  for (size_t i = 0; i < both.size(); ++i) {
    const float want = std::fmin(far_alone[i], near_alone[i]);
    wrong += both[i] != want;
    overlap += far_alone[i] < 1.0f && near_alone[i] < 1.0f;
  }
  CHECK(overlap > 100);
  CHECK(wrong == 0);

  // Dawn takes a depth written out as R32F (the side pass's, or here Dawn's own as a stand-in)
  // into its Depth32Float target, every float the same.
  const auto copied = [&](const std::vector<float>& r32) {
    const wgpu::Texture side =
        r::make_texture(*d, "test.side.depth", kSize, kSize, 1, wgpu::TextureFormat::R32Float,
                        wgpu::TextureUsage::TextureBinding | wgpu::TextureUsage::CopyDst);
    wgpu::TexelCopyTextureInfo dst{};
    dst.texture = side;
    wgpu::TexelCopyBufferLayout layout{};
    layout.bytesPerRow = kSize * 4;
    layout.rowsPerImage = kSize;
    const wgpu::Extent3D size{kSize, kSize, 1};
    d->queue.WriteTexture(&dst, r32.data(), r32.size() * 4, &layout, &size);
    const wgpu::Texture depth =
        r::make_texture(*d, "test.frame.depth", kSize, kSize, 1, wgpu::TextureFormat::Depth32Float,
                        wgpu::TextureUsage::RenderAttachment | wgpu::TextureUsage::CopySrc);
    r::SideDepthCopy copy;
    r::create_side_depth_copy(*d, copy);
    wgpu::CommandEncoder enc = d->device.CreateCommandEncoder();
    r::copy_side_depth(*d, copy, enc, side.CreateView(), depth.CreateView());
    const wgpu::CommandBuffer cb = enc.Finish();
    d->queue.Submit(1, &cb);
    return r::read_red(*d, depth, 0, kSize, kSize, wgpu::TextureFormat::Depth32Float);
  };
  CHECK(copied(both) == both);
  CHECK(d->errors.load() == 0);

  // The side device's pass with depth, where it has mesh shaders: the same nearest depth, written
  // out as R32F, and the same colour where only the colour was kept.
  if (d->report.backend != "vulkan") return;
  auto side = VulkanSide::open(*d, &why);
  if (!side || !side->caps().mesh_shaders) return;
  const r::Meshlets ms = r::build_meshlets(both_pos, both_idx, 32, 24);
  r::SideMeshletMesh mesh;
  CHECK(r::create_side_meshlets(*side, ms, both_pos, mesh, &why, true));
  const VulkanSide::ImageId image = side->make_image(kSize, kSize, &why);
  const VulkanSide::ImageId depth =
      side->make_image(kSize, kSize, &why, ge::gpu::SideImageUse::depth);
  CHECK(depth != 0);
  // A pipeline with depth needs its depth image, and only it takes one.
  CHECK(!r::draw_side_meshlets(mesh, image, view, black, &why));
  CHECK(r::draw_side_meshlets(mesh, image, view, black, &why, depth));
  std::vector<uint8_t> raw;
  CHECK(side->read_back(depth, &raw, &why));
  CHECK(raw.size() == both.size() * 4);
  std::vector<float> side_depth(both.size());
  if (raw.size() == both.size() * 4) std::memcpy(side_depth.data(), raw.data(), raw.size());
  size_t covered = 0, apart = 0;
  for (size_t i = 0; i < both.size(); ++i) {
    covered += both[i] < 1.0f;
    // The same rasteriser either way: equal depths, an edge pixel here and there aside.
    apart += std::fabs(side_depth[i] - both[i]) > 1e-6f;
  }
  CHECK(covered > 1000);
  CHECK(apart <= covered / 100);
  // And what Dawn takes from it is that depth, exactly.
  CHECK(copied(side_depth) == side_depth);
  CHECK(d->errors.load() == 0);
}

TEST(a_side_mesh_shader_pass_composes_into_dawns_frame_with_its_depth) {
  auto d = ge::test::test_device();
  if (!d || d->report.backend != "vulkan") return;
  std::string why;
  auto side = VulkanSide::open(*d, &why);
  if (!side || !side->caps().mesh_shaders) return;
  // The far sphere drawn by the side device's mesh shader (green), the near one by Dawn (red) into
  // the same frame after the side's colour and depth are taken in; the picture must equal the
  // frame Dawn draws alone, both spheres its own, the nearer surface winning either way.
  constexpr uint32_t kSize = 64;
  const float black[4] = {0.0f, 0.0f, 0.0f, 1.0f};
  const float far_centre[3] = {0.0f, 0.0f, 0.0f};
  const float near_centre[3] = {0.7f, 0.0f, 1.0f};
  std::vector<float> far_pos, near_pos;
  std::vector<uint32_t> far_idx, near_idx;
  sphere(far_centre, 12, 16, far_pos, far_idx);
  sphere(near_centre, 12, 16, near_pos, near_idx);
  const r::Meshlets far_ms = r::build_meshlets(far_pos, far_idx, 32, 24);
  const r::Meshlets near_ms = r::build_meshlets(near_pos, near_idx, 32, 24);
  r::MeshletView green = camera();
  r::MeshletView red = camera();
  red.colour[0] = 1.0f;
  red.colour[1] = 0.0f;

  const auto frame_depth = [&] {
    return r::make_texture(*d, "test.frame.depth", kSize, kSize, 1,
                           wgpu::TextureFormat::Depth32Float,
                           wgpu::TextureUsage::RenderAttachment | wgpu::TextureUsage::CopySrc);
  };
  r::DawnMeshletMesh near_mesh, far_mesh;
  CHECK(r::create_dawn_meshlets(*d, near_ms, near_pos, wgpu::TextureFormat::RGBA8Unorm, near_mesh,
                                &why, true));
  CHECK(r::create_dawn_meshlets(*d, far_ms, far_pos, wgpu::TextureFormat::RGBA8Unorm, far_mesh,
                                &why, true));

  // Dawn alone: the far sphere cleared in, the near one drawn over it.
  ge::gpu::Target alone = ge::gpu::create_target(*d, "test.alone", kSize, kSize);
  {
    const wgpu::Texture depth = frame_depth();
    wgpu::CommandEncoder enc = d->device.CreateCommandEncoder();
    r::draw_dawn_meshlets(*d, far_mesh, enc, alone.view, green, black, depth.CreateView());
    const wgpu::CommandBuffer cb = enc.Finish();
    d->queue.Submit(1, &cb);
    wgpu::CommandEncoder enc2 = d->device.CreateCommandEncoder();
    r::draw_dawn_meshlets(*d, near_mesh, enc2, alone.view, red, nullptr, depth.CreateView());
    const wgpu::CommandBuffer cb2 = enc2.Finish();
    d->queue.Submit(1, &cb2);
  }
  const ge::gpu::Image want = ge::gpu::read_now(*d, alone);

  // The side's far sphere, its colour and depth taken into the frame (shared or host copy).
  r::SideMeshletMesh side_mesh;
  CHECK(r::create_side_meshlets(*side, far_ms, far_pos, side_mesh, &why, true));
  const VulkanSide::ImageId colour = side->make_image(kSize, kSize, &why);
  const VulkanSide::ImageId depth =
      side->make_image(kSize, kSize, &why, ge::gpu::SideImageUse::depth);
  CHECK(r::draw_side_meshlets(side_mesh, colour, green, black, &why, depth));
  r::SideImageIn colour_in, depth_in;
  const wgpu::Texture colour_t = r::take_side_image(*d, *side, colour, kSize, kSize,
                                                    ge::gpu::SideImageUse::draw, colour_in, &why);
  const wgpu::Texture depth_t = r::take_side_image(*d, *side, depth, kSize, kSize,
                                                   ge::gpu::SideImageUse::depth, depth_in, &why);
  CHECK(colour_t && depth_t);
  if (!colour_t || !depth_t) return;
  if (d->report.software) CHECK(!colour_in.shared && !depth_in.shared);  // lavapipe cannot share

  // The frame's colour target, which the side's colour is copied into before Dawn draws over it.
  ge::gpu::Target composed;
  composed.name = "test.composed";
  composed.texture =
      r::make_texture(*d, "test.composed", kSize, kSize, 1, wgpu::TextureFormat::RGBA8Unorm,
                      wgpu::TextureUsage::RenderAttachment | wgpu::TextureUsage::CopySrc |
                          wgpu::TextureUsage::CopyDst);
  composed.view = composed.texture.CreateView();
  composed.width = kSize;
  composed.height = kSize;
  const wgpu::Texture composed_depth = frame_depth();
  r::SideDepthCopy copy;
  r::create_side_depth_copy(*d, copy);
  wgpu::CommandEncoder enc = d->device.CreateCommandEncoder();
  wgpu::TexelCopyTextureInfo src{};
  src.texture = colour_t;
  wgpu::TexelCopyTextureInfo dst{};
  dst.texture = composed.texture;
  const wgpu::Extent3D size{kSize, kSize, 1};
  enc.CopyTextureToTexture(&src, &dst, &size);
  r::copy_side_depth(*d, copy, enc, depth_t.CreateView(), composed_depth.CreateView());
  const wgpu::CommandBuffer cb = enc.Finish();
  d->queue.Submit(1, &cb);
  wgpu::CommandEncoder enc2 = d->device.CreateCommandEncoder();
  r::draw_dawn_meshlets(*d, near_mesh, enc2, composed.view, red, nullptr,
                        composed_depth.CreateView());
  const wgpu::CommandBuffer cb2 = enc2.Finish();
  d->queue.Submit(1, &cb2);
  CHECK(r::return_side_image(*d, *side, colour, colour_in, &why));
  CHECK(r::return_side_image(*d, *side, depth, depth_in, &why));
  const ge::gpu::Image got = ge::gpu::read_now(*d, composed);
  CHECK(d->errors.load() == 0);

  // Both spheres show, and the composed frame is Dawn's own, an edge pixel here and there aside.
  CHECK(got.rgba.size() == want.rgba.size());
  if (got.rgba.size() != want.rgba.size()) return;
  size_t reds = 0, greens = 0, apart = 0;
  for (size_t i = 0; i + 3 < got.rgba.size(); i += 4) {
    reds += got.rgba[i] > 128 && got.rgba[i + 1] < 64;
    greens += got.rgba[i + 1] > 128 && got.rgba[i] < 64;
    apart += got.rgba[i] != want.rgba[i] || got.rgba[i + 1] != want.rgba[i + 1] ||
             got.rgba[i + 2] != want.rgba[i + 2];
  }
  CHECK(reds > 300);
  CHECK(greens > 300);
  CHECK(apart <= (reds + greens) / 100);
}
