// LAB `gpu-modern`: the modern GPU features (engine/gpu/modern.hpp; docs/goals/M105.md) and
// whether each runs. First the verdicts on four reference machines (an Apple GPU on Metal, a
// Windows GPU on Direct3D 12 with the resource table, a Linux GPU on Vulkan without it, and a
// software adapter): a pure function of what each device reports, so they are in the digest and a
// change to any feature's detection shows as a changed row. Then this machine's own verdicts, with
// its adapter, measured (they differ from machine to machine). As M105's rows land, each adds its
// pictures here (the HDR tone curve, the upscalers side by side).
//
// ge:summary Lab: each modern GPU feature's verdict on reference machines and on this one
// ge:keywords lab gpu modern-features verdict hdr upscale bindless low-latency gpu_features
// ge:skill gpu labs
// ge:test tests/gpu_modern_test.cpp
#include <string>

#include "gpu/device.hpp"
#include "gpu/modern.hpp"
#include "lab/lab.hpp"

namespace {

using ge::lab::Det;
namespace gpu = ge::gpu;

gpu::ModernInputs reference(std::string_view backend, bool software, bool table) {
  gpu::ModernInputs in;
  in.backend = backend;
  in.software = software;
  in.features.on[static_cast<int>(gpu::Feature::resource_table)] = table;
  return in;
}

ge::lab::LabTable verdicts(std::string title, const std::vector<std::string>& names,
                           const std::vector<gpu::ModernInputs>& machines) {
  ge::lab::LabTable t;
  t.title = std::move(title);
  t.columns = {"feature", "setting", "row"};
  for (const std::string& n : names) t.columns.push_back(n);
  for (int i = 0; i < gpu::kModernCount; ++i) {
    const auto f = static_cast<gpu::ModernFeature>(i);
    const gpu::ModernVerdict v0 = gpu::modern_verdict(machines.front(), f);
    std::vector<std::string> row = {std::string(gpu::modern_name(f)),
                                    v0.setting.empty() ? "-" : std::string(v0.setting),
                                    std::string(v0.row)};
    for (const auto& m : machines)
      row.push_back(std::string(gpu::support_word(gpu::modern_verdict(m, f).support)));
    t.rows.push_back(std::move(row));
  }
  return t;
}

void run(ge::lab::Lab& lab) {
  std::vector<gpu::ModernInputs> machines = {
      reference("metal", false, true), reference("d3d12", false, true),
      reference("vulkan", false, false), reference("vulkan", true, false)};
  // What each one's own API reports (gpu/native).
  for (gpu::ModernInputs& m : machines) {
    m.native.probed = true;
    m.native.mesh_shaders = true;
    m.native.vrs_draw = m.native.async_compute = !m.software;
  }
  machines[0].native.upscaler = machines[0].native.frame_gen = "metalfx";
  machines[1].native.latency = "reflex";
  machines[2].native.latency = "anti-lag";
  lab.table(verdicts("Each modern feature on four reference machines",
                     {"apple-metal", "windows-d3d12", "linux-vulkan", "software"}, machines));
  int runs = 0, unused = 0;
  for (int i = 0; i < gpu::kModernCount; ++i) {
    const auto s = gpu::modern_verdict(machines[0], static_cast<gpu::ModernFeature>(i)).support;
    runs += s == gpu::Support::yes || s == gpu::Support::at_window;
    unused += s == gpu::Support::not_used;
  }
  lab.metric("apple.runs", runs, "count");
  lab.metric("apple.not-used", unused, "count");

  auto device = gpu::create_device();
  if (!device) {
    lab.note("No GPU adapter on this machine: only the reference machines' verdicts.");
    return;
  }
  lab.note("adapter: " + gpu::adapter_line(*device));
  lab.note("native side path: " + gpu::native_line(gpu::modern_inputs(*device).native));
  lab.table(verdicts("This machine's verdicts", {"here"}, {gpu::modern_inputs(*device)}),
            Det::measured);
  for (const std::string& l : gpu::modern_lines(gpu::modern_inputs(*device))) lab.note(l);
}

const ge::lab::LabSpec kSpec{
    "gpu-modern",
    ge::lab::LabKind::sim,
    "engine",
    "engine/gpu/modern (HDR, upscalers, bindless, low latency, the native side path's features)",
    "gpu",
    "Which modern GPU features run on each kind of machine, and why does each one that does not?",
    {},
    "",
    run,
};
GE_LAB(kSpec);

}  // namespace
