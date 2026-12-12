// Virtual textures (engine/render/virtual_texture.hpp): the page layout and its refusals, an
// image's pages with their borders, and on a device a texture read through the page table: the
// first frame falls back to the last mip, its feedback streams the pages it read and the next
// frame reads them; a zoom asks finer pages; an atlas too small evicts the pages read longest ago
// and a page left out still reads its nearest ancestor. A texel read (`vt_texel`) falls back the
// same way and marks its page; an sRGB atlas reads back linear colour.
//
// ge:summary Tests for virtual textures: layout, borders, feedback, streaming, fallback, eviction
// ge:keywords test virtual-texture page-table atlas feedback streaming eviction fallback
// ge:skill render testing
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <string>
#include <vector>

#include "check.hpp"
#include "gpu/pipeline.hpp"
#include "gpu/target.hpp"
#include "gpu_support.hpp"
#include "render/frame.hpp"
#include "render/virtual_texture.hpp"

namespace {

constexpr uint32_t kSize = 256;

// Each page one colour: its place in red and green, its mip in blue.
void fill_by_place(uint32_t mip, uint32_t px, uint32_t py, uint8_t* rgba, uint32_t tile) {
  for (uint32_t i = 0; i < tile * tile; ++i) {
    rgba[i * 4 + 0] = static_cast<uint8_t>(px * 32);
    rgba[i * 4 + 1] = static_cast<uint8_t>(py * 32);
    rgba[i * 4 + 2] = static_cast<uint8_t>(mip * 60);
    rgba[i * 4 + 3] = 255;
  }
}

struct Rig {
  ge::render::VirtualTexture vt;
  wgpu::BindGroupLayout view_layout;
  wgpu::Buffer view;
  wgpu::BindGroup view_group;
  wgpu::RenderPipeline pipeline;
  ge::gpu::Target target;
};

std::unique_ptr<Rig> make_rig(ge::gpu::Device& d, uint32_t tiles, bool srgb = false) {
  auto rig = std::make_unique<Rig>();
  ge::render::VirtualTextureDesc desc;
  desc.width = desc.height = 1024;
  desc.page = 128;
  desc.border = 4;
  desc.atlas_tiles_x = desc.atlas_tiles_y = tiles;
  desc.lod_bias = 0.5f;  // a read whose footprint is exactly a mip's texel stays on that mip
  desc.srgb = srgb;
  const uint32_t tile = desc.page + 2 * desc.border;
  std::string why;
  const bool made = rig->vt.create(
      d, desc,
      [tile](uint32_t mip, uint32_t px, uint32_t py, uint8_t* rgba) {
        fill_by_place(mip, px, py, rgba, tile);
      },
      "test.vt", &why);
  CHECK(made);
  if (!made) return nullptr;
  rig->view_layout = ge::render::make_layout(d, "test.vt.view", {ge::render::Slot::uniform},
                                             wgpu::ShaderStage::Vertex);
  rig->view = ge::render::make_buffer(d, "test.vt.view", 16, wgpu::BufferUsage::Uniform);
  rig->view_group = ge::render::make_group(d, "test.vt.view", rig->view_layout, {rig->view});
  const std::string text = rig->vt.wgsl(1, true);  // the debug view: a window of it
  const wgpu::ShaderModule m = ge::gpu::create_shader(d, text, "test.vt");
  wgpu::ColorTargetState target{};
  target.format = wgpu::TextureFormat::RGBA8Unorm;
  wgpu::FragmentState fragment{};
  fragment.module = m;
  fragment.entryPoint = "vt_view_fs";
  fragment.targetCount = 1;
  fragment.targets = &target;
  wgpu::RenderPipelineDescriptor pd{};
  pd.layout = ge::render::make_pipeline_layout(d, "test.vt", {rig->view_layout, rig->vt.layout()});
  pd.vertex.module = m;
  pd.vertex.entryPoint = "vt_view_vs";
  pd.fragment = &fragment;
  rig->pipeline = d.device.CreateRenderPipeline(&pd);
  rig->target = ge::gpu::create_target(d, "test.vt", kSize, kSize);
  return rig;
}

// One frame showing uv0..uv1 across the target; its feedback back before it returns (`wait`), or
// left to come back on its own as a game's frame loop leaves it.
ge::gpu::Image frame(ge::gpu::Device& d, Rig& rig, float u0, float v0, float u1, float v1,
                     bool wait = true) {
  const float uv[4] = {u0, v0, u1, v1};
  d.queue.WriteBuffer(rig.view, 0, uv, sizeof uv);
  wgpu::CommandEncoder e = d.device.CreateCommandEncoder();
  rig.vt.begin(e);
  wgpu::RenderPassColorAttachment colour{};
  colour.view = rig.target.view;
  colour.loadOp = wgpu::LoadOp::Clear;
  colour.storeOp = wgpu::StoreOp::Store;
  wgpu::RenderPassDescriptor rp{};
  rp.colorAttachmentCount = 1;
  rp.colorAttachments = &colour;
  wgpu::RenderPassEncoder pass = e.BeginRenderPass(&rp);
  pass.SetPipeline(rig.pipeline);
  pass.SetBindGroup(0, rig.view_group);
  pass.SetBindGroup(1, rig.vt.group());
  pass.Draw(3);
  pass.End();
  rig.vt.end(d, e);
  wgpu::CommandBuffer commands = e.Finish();
  d.queue.Submit(1, &commands);
  rig.vt.after_submit(d);
  if (!wait) return {};
  ge::gpu::Image img = ge::gpu::read_now(d, rig.target);
  rig.vt.wait_feedback(d);
  return img;
}

bool pixel_is(const ge::gpu::Image& img, uint32_t x, uint32_t y, int r, int g, int b) {
  if (img.rgba.size() != size_t{kSize} * kSize * 4) return false;
  const uint8_t* p = &img.rgba[(size_t{y} * kSize + x) * 4];
  const bool ok = std::abs(p[0] - r) <= 1 && std::abs(p[1] - g) <= 1 && std::abs(p[2] - b) <= 1;
  if (!ok)
    std::fprintf(stderr, "pixel (%u, %u) is %d %d %d, not %d %d %d\n", x, y, p[0], p[1], p[2], r, g,
                 b);
  return ok;
}

}  // namespace

TEST(the_layout_counts_every_mips_pages_and_refuses_odd_sizes) {
  ge::render::VirtualTextureDesc d;
  d.width = d.height = 1024;
  d.page = 128;
  const ge::render::VtLayout l = ge::render::vt_layout(d);
  CHECK(l.mips == 4);
  CHECK(l.pages == 64 + 16 + 4 + 1);
  CHECK(l.first.size() == 4 && l.first[3] == 84);
  CHECK(l.tile == 136);
  d.width = 2048;  // 16 x 8 pages: the last mip is one page, 2 x 1 above it
  const ge::render::VtLayout wide = ge::render::vt_layout(d);
  CHECK(wide.mips == 5 && wide.pages_x[3] == 2 && wide.pages_y[3] == 1 && wide.pages_y[4] == 1);
  std::string why;
  d.width = 384;  // three pages across
  CHECK(ge::render::vt_layout(d, &why).mips == 0);
  CHECK(why.find("power of two") != std::string::npos);
  d.width = 1000;
  CHECK(ge::render::vt_layout(d, &why).mips == 0);
  CHECK(why.find("whole number of pages") != std::string::npos);
}

TEST(an_images_pages_carry_their_neighbours_texels_as_a_border) {
  std::vector<uint8_t> rgba(size_t{256} * 256 * 4);
  for (uint32_t y = 0; y < 256; ++y) {
    for (uint32_t x = 0; x < 256; ++x) {
      uint8_t* p = &rgba[(size_t{y} * 256 + x) * 4];
      p[0] = static_cast<uint8_t>(x);
      p[1] = static_cast<uint8_t>(y);
      p[2] = 7;
      p[3] = 255;
    }
  }
  auto image = std::make_shared<ge::render::VtImage>(ge::render::vt_image(256, 256, rgba));
  CHECK(image->mips.size() == 9);
  CHECK(image->mips[8].size() == 4);
  ge::render::VirtualTextureDesc d;
  d.width = d.height = 256;
  d.page = 128;
  d.border = 4;
  std::vector<uint8_t> tile(size_t{136} * 136 * 4);
  auto at = [&](uint32_t i, uint32_t j) { return &tile[(size_t{j} * 136 + i) * 4]; };
  ge::render::vt_fill(image, d)(0, 1, 0, tile.data());
  CHECK(at(0, 4)[0] == 124 && at(0, 4)[1] == 0);  // the left border: the page to the left's
  CHECK(at(4, 0)[0] == 128 && at(4, 0)[1] == 0);  // above the top edge: clamped to row 0
  CHECK(at(135, 4)[0] == 255);                    // past the right edge: clamped
  CHECK(at(10, 20)[0] == 134 && at(10, 20)[1] == 16);
  d.wrap = true;
  ge::render::vt_fill(image, d)(0, 0, 0, tile.data());
  CHECK(at(0, 4)[0] == 252);  // wrapped from the far side
  CHECK(at(4, 0)[1] == 252);
}

TEST(a_frame_falls_back_then_streams_the_pages_it_read) {
  auto d = ge::test::test_device();
  if (!d) return;
  auto rig = make_rig(*d, 8);
  if (!rig) return;
  CHECK(rig->vt.stats().resident == 1);
  // The whole texture on 256 pixels: mip 2 (2 x 2 pages); only the last mip is in.
  ge::gpu::Image img = frame(*d, *rig, 0, 0, 1, 1);
  CHECK(pixel_is(img, 64, 64, 0, 0, 180));
  CHECK(pixel_is(img, 192, 192, 0, 0, 180));
  CHECK(rig->vt.update(*d, 16) == 4);
  CHECK(rig->vt.stats().requested == 4);
  CHECK(rig->vt.stats().missing == 0);
  CHECK(rig->vt.resident(2, 1, 1));
  CHECK(!rig->vt.resident(1, 0, 0));
  img = frame(*d, *rig, 0, 0, 1, 1);
  CHECK(pixel_is(img, 64, 64, 0, 0, 120));
  CHECK(pixel_is(img, 192, 64, 32, 0, 120));
  CHECK(pixel_is(img, 64, 192, 0, 32, 120));
  CHECK(rig->vt.update(*d, 16) == 0);  // nothing new asked

  // A quarter of it on 256 pixels: mip 0, pages 2 and 3 each way, first read from mip 2.
  img = frame(*d, *rig, 0.25f, 0.25f, 0.5f, 0.5f);
  CHECK(pixel_is(img, 64, 64, 0, 0, 120));
  CHECK(rig->vt.update(*d, 16) == 4);
  img = frame(*d, *rig, 0.25f, 0.25f, 0.5f, 0.5f);
  CHECK(pixel_is(img, 64, 64, 64, 64, 0));
  CHECK(pixel_is(img, 192, 192, 96, 96, 0));
  CHECK(rig->vt.stats().uploads == 9);
  CHECK(d->errors.load() == 0);
}

TEST(a_paced_frame_loop_that_never_waits_on_feedback_still_gets_it_back) {
  auto d = ge::test::test_device();
  if (!d) return;
  auto rig = make_rig(*d, 8);
  if (!rig) return;
  // A game's loop: update before the passes, then the frame and its one submit, never blocking
  // on the feedback. The readbacks come back once the GPU has done the frame that copied them,
  // so the loop is paced as a swap chain paces it: at most two frames in flight. (Unpaced, a
  // headless loop on a software GPU runs hundreds of frames ahead and every slot stays busy.)
  int uploaded = 0;
  std::vector<wgpu::Future> in_flight;
  for (int f = 0; f < 20 && uploaded == 0; ++f) {
    uploaded += rig->vt.update(*d, 16);
    frame(*d, *rig, 0.0f, 0.0f, 0.5f, 0.5f, false);
    in_flight.push_back(d->queue.OnSubmittedWorkDone(
        wgpu::CallbackMode::WaitAnyOnly, [](wgpu::QueueWorkDoneStatus, wgpu::StringView) {}));
    if (in_flight.size() > 2) {
      ge::gpu::wait(*d, in_flight.front());
      in_flight.erase(in_flight.begin());
    }
  }
  CHECK(uploaded > 0);
  CHECK(rig->vt.stats().requested > 0);
  CHECK(rig->vt.stats().dropped < 3);
}

TEST(a_small_atlas_evicts_the_pages_read_longest_ago) {
  auto d = ge::test::test_device();
  if (!d) return;
  auto rig = make_rig(*d, 2);  // four tiles: the last mip's and three more
  if (!rig) return;
  frame(*d, *rig, 0, 0, 1, 1);
  CHECK(rig->vt.update(*d, 16) == 3);
  CHECK(rig->vt.stats().missing == 1);
  ge::gpu::Image img = frame(*d, *rig, 0, 0, 1, 1);
  CHECK(!rig->vt.resident(2, 0, 0));        // the largest page number goes first: (0, 0) waits
  CHECK(pixel_is(img, 64, 64, 0, 0, 180));  // left out: its ancestor, the last mip
  CHECK(pixel_is(img, 192, 192, 32, 32, 120));
  CHECK(rig->vt.update(*d, 16) == 0);  // every tile holds a page this frame read
  frame(*d, *rig, 0.25f, 0.25f, 0.5f, 0.5f);
  CHECK(rig->vt.update(*d, 16) == 3);  // mip 2's pages, not read now, make room
  CHECK(rig->vt.stats().evictions == 3);
  CHECK(rig->vt.stats().resident == 4);
  CHECK(d->errors.load() == 0);
}

namespace {

// Texel reads through `vt_texel` in a compute pass, each (x, y, mip) packed as RGBA8 in a word;
// the pass's feedback back before it returns.
std::vector<uint32_t> texels(ge::gpu::Device& d, Rig& rig, const std::vector<uint32_t>& asks) {
  const std::string text = rig.vt.wgsl(1) + R"(
@group(0) @binding(0) var<storage, read_write> io: array<u32>;
@compute @workgroup_size(1) fn read_texels(@builtin(global_invocation_id) id: vec3u) {
  let i = id.x * 3u;
  io[i] = pack4x8unorm(vt_texel(vec2u(io[i], io[i + 1u]), io[i + 2u]));
}
)";
  const wgpu::ShaderModule m = ge::gpu::create_shader(d, text, "test.vt.texel");
  const wgpu::BindGroupLayout io_layout = ge::render::make_layout(
      d, "test.vt.io", {ge::render::Slot::storage}, wgpu::ShaderStage::Compute);
  const uint64_t bytes = asks.size() * 4;
  const wgpu::Buffer io = ge::render::make_buffer(
      d, "test.vt.io", bytes, wgpu::BufferUsage::Storage | wgpu::BufferUsage::CopySrc);
  d.queue.WriteBuffer(io, 0, asks.data(), bytes);
  wgpu::ComputePipelineDescriptor cd{};
  cd.layout = ge::render::make_pipeline_layout(d, "test.vt.texel", {io_layout, rig.vt.layout()});
  cd.compute.module = m;
  cd.compute.entryPoint = "read_texels";
  const wgpu::ComputePipeline pipeline = d.device.CreateComputePipeline(&cd);
  wgpu::BufferDescriptor rd{};
  rd.size = bytes;
  rd.usage = wgpu::BufferUsage::MapRead | wgpu::BufferUsage::CopyDst;
  const wgpu::Buffer back = d.device.CreateBuffer(&rd);
  wgpu::CommandEncoder e = d.device.CreateCommandEncoder();
  rig.vt.begin(e);
  wgpu::ComputePassEncoder pass = e.BeginComputePass();
  pass.SetPipeline(pipeline);
  pass.SetBindGroup(0, ge::render::make_group(d, "test.vt.io", io_layout, {io}));
  pass.SetBindGroup(1, rig.vt.group());
  pass.DispatchWorkgroups(static_cast<uint32_t>(asks.size() / 3));
  pass.End();
  rig.vt.end(d, e);
  e.CopyBufferToBuffer(io, 0, back, 0, bytes);
  const wgpu::CommandBuffer commands = e.Finish();
  d.queue.Submit(1, &commands);
  rig.vt.after_submit(d);
  bool mapped = false;
  ge::gpu::wait(d, back.MapAsync(wgpu::MapMode::Read, 0, bytes, wgpu::CallbackMode::WaitAnyOnly,
                                 [&](wgpu::MapAsyncStatus s, wgpu::StringView) {
                                   mapped = s == wgpu::MapAsyncStatus::Success;
                                 }));
  rig.vt.wait_feedback(d);
  if (!mapped) return {};
  const auto* p = static_cast<const uint32_t*>(back.GetConstMappedRange(0, bytes));
  std::vector<uint32_t> out;
  for (size_t i = 0; i < asks.size(); i += 3) out.push_back(p[i]);
  return out;
}

uint32_t rgb(uint32_t r, uint32_t g, uint32_t b) { return r | g << 8 | b << 16 | 255u << 24; }

}  // namespace

TEST(a_texel_read_falls_back_to_its_ancestor_then_reads_its_own_page) {
  auto d = ge::test::test_device();
  if (!d) return;
  auto rig = make_rig(*d, 8);
  if (!rig) return;
  // Mip 0 texel (900, 100) is page (7, 0); mip 1 texel (300, 400) is page (2, 3). Only the last
  // mip (3) is in: both read its one page.
  const std::vector<uint32_t> asks = {900, 100, 0, 300, 400, 1};
  std::vector<uint32_t> got = texels(*d, *rig, asks);
  CHECK(got.size() == 2u);
  if (got.size() == 2u) CHECK(got[0] == rgb(0, 0, 180) && got[1] == rgb(0, 0, 180));
  CHECK(rig->vt.update(*d, 16) == 2);  // the two pages the reads marked
  CHECK(rig->vt.resident(0, 7, 0) && rig->vt.resident(1, 2, 3));
  got = texels(*d, *rig, asks);
  if (got.size() == 2u) CHECK(got[0] == rgb(224, 0, 0) && got[1] == rgb(64, 96, 60));
  // Past the edge: clamped (the texture does not repeat) to the last texel of mip 0.
  got = texels(*d, *rig, {5000, 100, 0});
  if (got.size() == 1u) CHECK(got[0] == rgb(224, 0, 0));
  CHECK(d->errors.load() == 0);
}

TEST(an_srgb_atlas_reads_back_linear_colour) {
  auto d = ge::test::test_device();
  if (!d) return;
  auto rig = make_rig(*d, 8, true);
  if (!rig) return;
  // The last mip's page holds (0, 0, 180) encoded as sRGB: 180 is 0.456 linear, 116 of 255.
  const std::vector<uint32_t> got = texels(*d, *rig, {0, 0, 3});
  CHECK(got.size() == 1u);
  if (got.size() == 1u) {
    const uint32_t blue = got[0] >> 16 & 255u;
    CHECK((got[0] & 0xFFFFu) == 0 && blue >= 115 && blue <= 117);
  }
  CHECK(d->errors.load() == 0);
}
