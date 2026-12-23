// The GPU device (engine/gpu/device.hpp, pipeline.hpp): it is made on whatever adapter the
// machine has (lavapipe in the container and on CI), its feature tiers match the adapter and
// can be forced off, and a validation error, a shader error and a pipeline made after the load
// each become a counted, labelled error line.
//
// ge:summary Tests for the GPU device: adapter, feature tiers, error lines, pipeline counter
// ge:keywords test gpu device feature-tiers force_off validation-error shader-error
// ge:keywords pipeline-counter end_load ready poll shader-cache shader-cut begin_load find
// ge:skill gpu testing
#include <chrono>
#include <string>

#include "check.hpp"
#include "core/output.hpp"
#include "gpu/device.hpp"
#include "gpu/pipeline.hpp"
#include "gpu/target.hpp"
#include "gpu/test_scene.hpp"
#include "gpu_support.hpp"

namespace {

using ge::gpu::Feature;

bool logged(const std::string& needle) {
  for (const auto& line : ge::core::output::recent_logs()) {
    if (line.message.find(needle) != std::string::npos) return true;
  }
  return false;
}

// Let the device deliver its pending callbacks (uncaptured errors arrive on a tick).
void settle(ge::gpu::Device& d) {
  d.device.Tick();
  d.instance.ProcessEvents();
}

}  // namespace

TEST(device_names_its_adapter) {
  auto d = ge::test::test_device();
  if (!d) return;
  CHECK(!d->report.name.empty());
  CHECK(!d->report.backend.empty());
  CHECK(d->validation);
  CHECK(logged("gpu: adapter " + d->report.name));
  std::printf("adapter: %s\n", ge::gpu::adapter_line(*d).c_str());
}

TEST(features_are_the_adapters) {
  auto d = ge::test::test_device();
  if (!d) return;
  // Every tier on is on the device; spot-check the ones every adapter decides either way.
  for (int i = 0; i < ge::gpu::kFeatureCount; ++i) {
    CHECK(ge::gpu::feature_name(static_cast<Feature>(i)) != "unknown");
  }
  CHECK(d->features.has(Feature::timestamp_query) ==
        static_cast<bool>(d->device.HasFeature(wgpu::FeatureName::TimestampQuery)));
  CHECK(d->features.has(Feature::timestamp_query) ==
        static_cast<bool>(d->adapter.HasFeature(wgpu::FeatureName::TimestampQuery)));
}

TEST(a_feature_forced_off_stays_off) {
  ge::gpu::DeviceOptions options;
  for (bool& off : options.force_off) off = true;
  auto d = ge::test::test_device(options);
  if (!d) return;
  for (int i = 0; i < ge::gpu::kFeatureCount; ++i) CHECK(!d->features.on[i]);
  CHECK(!d->device.HasFeature(wgpu::FeatureName::TimestampQuery));
}

TEST(no_stage_reads_more_storage_buffers_than_the_smallest_gpu_gives) {
  auto d = ge::test::test_device();
  if (!d) return;
  wgpu::Limits held;
  d->device.GetLimits(&held);
  CHECK(held.maxStorageBuffersPerShaderStage <= ge::gpu::kStorageBuffersAStage);
}

TEST(a_validation_error_is_counted_and_names_the_object) {
  auto d = ge::test::test_device();
  if (!d) return;
  wgpu::BufferDescriptor desc{};
  desc.label = "test.bad-usage";
  desc.size = 16;
  desc.usage = wgpu::BufferUsage::MapRead | wgpu::BufferUsage::Storage;  // not allowed together
  wgpu::Buffer bad = d->device.CreateBuffer(&desc);
  settle(*d);
  CHECK(d->errors.load() == 1);
  CHECK(logged("test.bad-usage"));
  CHECK(logged("skill: gpu"));
}

TEST(a_shader_is_parsed_once_a_device) {
  auto d = ge::test::test_device();
  if (!d) return;
  const char* kA = "@compute @workgroup_size(1) fn main() {}\n";
  const char* kB = "@compute @workgroup_size(2) fn main() {}\n";
  const wgpu::ShaderModule a = ge::gpu::create_shader(*d, kA, "test.a");
  const wgpu::ShaderModule again = ge::gpu::create_shader(*d, kA, "test.a_again");
  const wgpu::ShaderModule b = ge::gpu::create_shader(*d, kB, "test.b");
  CHECK(a.Get() == again.Get());  // the same text: the module made the first time
  CHECK(a.Get() != b.Get());
  CHECK(d->shaders.size() == 2);
  CHECK(d->errors.load() == 0);
}

TEST(a_shader_error_names_its_line) {
  auto d = ge::test::test_device();
  if (!d) return;
  ge::gpu::create_shader(*d, "fn broken( -> {}\n", "test.broken");
  settle(*d);
  CHECK(logged("gpu: shader test.broken.wgsl:1:"));
}

TEST(a_shader_is_cut_to_its_features_and_entries) {
  auto d = ge::test::test_device();
  if (!d) return;
  // `broken` would not compile: the cut with `tint` off never hands it to the compiler, and the
  // module pruned to one entry does not hold the other's function.
  const std::string_view kText =
      "#feature tint broken\n"
      "#value level = 2\n"
      "fn red() -> vec4f { return vec4f(1.0, 0.0, 0.0, 1.0); }\n"
      "#if broken\n"
      "fn nonsense( -> {}\n"
      "#endif\n"
      "#if tint\n"
      "fn shade() -> vec4f { return red() * f32(level); }\n"
      "#else\n"
      "fn shade() -> vec4f { return vec4f(0.0); }\n"
      "#endif\n"
      "@fragment fn fs_main() -> @location(0) vec4f { return shade(); }\n"
      "@compute @workgroup_size(1) fn cs_main() { _ = red(); }\n";
  const wgpu::ShaderModule plain = ge::gpu::create_shader(*d, kText, "test.cut");
  const std::string_view tint[] = {"tint", "level=3"};
  const std::string_view compute[] = {"cs_main"};
  const wgpu::ShaderModule tinted = ge::gpu::create_shader(*d, kText, {tint, {}}, "test.cut");
  const wgpu::ShaderModule pruned = ge::gpu::create_shader(*d, kText, {tint, compute}, "test.cut");
  settle(*d);
  CHECK(plain.Get() != tinted.Get() && tinted.Get() != pruned.Get());
  CHECK(ge::gpu::create_shader(*d, kText, {tint, {}}, "test.other").Get() == tinted.Get());
  CHECK(d->errors.load() == 0);
  CHECK(ge::gpu::cut_label("test.cut", tint) == "test.cut[level=3+tint]");
  // A feature the shader does not declare is an error line naming it.
  const std::string_view wrong[] = {"tnit"};
  ge::gpu::create_shader(*d, kText, {wrong, {}}, "test.cut");
  CHECK(
      logged("gpu: shader test.cut[tnit].wgsl:0: the shader declares no feature or value 'tnit'"));

  // The manifest is keyed by the pipeline's label: a load asks before it adds.
  ge::gpu::PipelineSet manifest;
  CHECK(manifest.find("test.cut[level=3+tint].compute") == ge::gpu::PipelineSet::kNone);
  wgpu::ComputePipelineDescriptor desc{};
  const std::string label = ge::gpu::cut_label("test.cut", tint) + ".compute";
  desc.label = wgpu::StringView(label.data(), label.size());
  desc.compute.module = pruned;
  desc.compute.entryPoint = "cs_main";
  const uint32_t index = manifest.add_compute(*d, desc);
  CHECK(manifest.find(label) == index);
  CHECK(manifest.finish(*d));
  CHECK(manifest.compute(index) != nullptr);
}

TEST(a_load_reopened_takes_pipelines_again) {
  auto d = ge::test::test_device();
  if (!d) return;
  ge::gpu::end_load(*d);
  ge::gpu::begin_load(*d);  // a look switched from a menu: its pipelines are a load step
  ge::gpu::PipelineSet manifest;
  ge::gpu::add_test_scene(*d, manifest, wgpu::TextureFormat::RGBA8Unorm);
  CHECK(manifest.finish(*d));
  CHECK(d->pipelines_after_load == 0);
  ge::gpu::end_load(*d);
}

TEST(a_pipeline_after_end_load_is_an_error) {
  auto d = ge::test::test_device();
  if (!d) return;
  ge::gpu::PipelineSet manifest;
  ge::gpu::add_test_scene(*d, manifest, wgpu::TextureFormat::RGBA8Unorm);
  CHECK(manifest.finish(*d));
  CHECK(d->pipelines_created == 1);
  CHECK(d->pipelines_after_load == 0);
  ge::gpu::end_load(*d);
  ge::gpu::PipelineSet late;
  ge::gpu::add_test_scene(*d, late, wgpu::TextureFormat::RGBA8Unorm);
  CHECK(late.finish(*d));
  CHECK(d->pipelines_created == 2);
  CHECK(d->pipelines_after_load == 1);
  CHECK(logged("pipeline 'gpu.test_scene' created mid-run"));
  CHECK(d->errors.load() == 0);
}

TEST(ready_polls_the_manifest_without_waiting) {
  auto d = ge::test::test_device();
  if (!d) return;
  ge::gpu::PipelineSet manifest;
  CHECK(manifest.ready(*d));  // nothing added: nothing to wait for
  ge::gpu::add_test_scene(*d, manifest, wgpu::TextureFormat::RGBA8Unorm);
  // Asked again until the compile is done, as a window asks once a frame.
  bool done = false;
  const auto until = std::chrono::steady_clock::now() + std::chrono::seconds(30);
  while (!done && std::chrono::steady_clock::now() < until) done = manifest.ready(*d);
  CHECK(done);
  CHECK(manifest.finish(*d));  // at once: every future is already done
  CHECK(manifest.render(0) != nullptr);
}

TEST(a_device_without_validation_still_draws) {
  // The release build's device: skip_validation and disable_robustness on.
  auto d = ge::gpu::create_device({.validation = 0});
  if (!d) {
    ge::test::test_device();  // the same skip-or-fail as every other test
    return;
  }
  CHECK(!d->validation);
  CHECK(ge::gpu::adapter_line(*d).find("validation off") != std::string::npos);
  ge::gpu::PipelineSet manifest;
  const uint32_t scene = ge::gpu::add_test_scene(*d, manifest, wgpu::TextureFormat::RGBA8Unorm);
  CHECK(manifest.finish(*d));
  const ge::gpu::Target target = ge::gpu::create_target(*d, "test.unvalidated", 16, 16);
  wgpu::CommandEncoder encoder = d->device.CreateCommandEncoder();
  ge::gpu::draw_test_scene(encoder, manifest.render(scene), target.view);
  wgpu::CommandBuffer commands = encoder.Finish();
  d->queue.Submit(1, &commands);
  const ge::gpu::Image img = ge::gpu::read_now(*d, target);
  CHECK(img.rgba.size() == size_t{16} * 16 * 4);
  CHECK(!img.rgba.empty() && img.rgba[3] == 255);
  CHECK(d->errors.load() == 0);
}
