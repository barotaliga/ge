// Meshlets drawn by a mesh shader on the native side path's Vulkan device: a grid over the whole
// clip square cut by `render::build_meshlets` into small meshlets, uploaded as storage buffers and
// drawn one workgroup a meshlet, covers every pixel in several meshlets' colours; a push constant
// that moves the grid off the target leaves only the clear. Runs where the side device has mesh
// shaders (lavapipe has them); elsewhere it returns at once.
//
// ge:summary Tests for meshlets drawn by a mesh shader on the side path, from storage buffers
// ge:keywords test render meshlets mesh-shaders vulkan_side storage-buffer push-constants
// ge:skill render gpu testing
#include <cstdint>
#include <cstring>
#include <set>
#include <span>
#include <string>
#include <vector>

#include "check.hpp"
#include "gpu/native/vulkan_side.hpp"
#include "gpu_support.hpp"
#include "gpu_vulkan_side_meshlet_shader.hpp"
#include "gpu_vulkan_side_shaders.hpp"
#include "render/meshlets.hpp"

namespace {

namespace r = ge::render;
using ge::gpu::VulkanSide;

template <class T>
std::vector<uint8_t> bytes_of(const std::vector<T>& v) {
  std::vector<uint8_t> out(v.size() * sizeof(T));
  if (!out.empty()) std::memcpy(out.data(), v.data(), out.size());
  return out;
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
