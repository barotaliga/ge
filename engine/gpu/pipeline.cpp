// The shader compile-message lines and the async pipeline creation behind PipelineSet.
//
// ge:summary Shader compile messages as error lines; async pipeline creation and its counter
// ge:keywords gpu compilation-message create-render-pipeline-async
// ge:keywords create-compute-pipeline-async pipelines_after_load
// ge:skill gpu
// ge:test tests/gpu_device_test.cpp
#include "gpu/pipeline.hpp"

#include <chrono>

#include "core/output.hpp"
#include "shader/features.hpp"
#include "shader/reach.hpp"

namespace ge::gpu {

namespace out = core::output;

namespace {

// The `gpu` channel's debug lines: each pipeline as it is added, and how long a wait for them took
// (`--log=gpu=debug`): which pipelines a load builds, and what the load waited on them.
out::Channel gpu_log() {
  static const out::Channel ch = out::channel("gpu");
  return ch;
}

// The module of text that is plain WGSL (no directive left), kept by its text on the device.
wgpu::ShaderModule module_of(Device& device, std::string_view wgsl, std::string_view label) {
  // The same text gives the same module (its messages were said the first time).
  if (const auto known = device.shaders.find(std::string(wgsl)); known != device.shaders.end())
    return known->second;
  wgpu::ShaderSourceWGSL source{};
  source.code = wgpu::StringView(wgsl.data(), wgsl.size());
  wgpu::ShaderModuleDescriptor desc{};
  desc.nextInChain = &source;
  desc.label = wgpu::StringView(label.data(), label.size());
  wgpu::ShaderModule module = device.device.CreateShaderModule(&desc);
  const std::string name(label);
  wait(device, module.GetCompilationInfo(
                   wgpu::CallbackMode::WaitAnyOnly,
                   [&name](wgpu::CompilationInfoRequestStatus, const wgpu::CompilationInfo* info) {
                     if (!info) return;
                     for (size_t i = 0; i < info->messageCount; ++i) {
                       const wgpu::CompilationMessage& m = info->messages[i];
                       const std::string where = name + ".wgsl:" + std::to_string(m.lineNum) + ":" +
                                                 std::to_string(m.linePos);
                       if (m.type == wgpu::CompilationMessageType::Error) {
                         out::error("gpu: shader " + where + ": " + to_string(m.message) +
                                    " Run make shaders-check for every shader's errors; "
                                    "skill: gpu.");
                       } else {
                         out::warn("gpu: shader " + where + ": " + to_string(m.message) +
                                   " Run make shaders-check; skill: gpu.");
                       }
                     }
                   }));
  device.shaders.emplace(std::string(wgsl), module);
  return module;
}

}  // namespace

std::string cut_label(std::string_view label, std::span<const std::string_view> features) {
  std::string out(label);
  if (!features.empty()) out += "[" + shader::set_key(features) + "]";
  return out;
}

wgpu::ShaderModule create_shader(Device& device, std::string_view wgsl, const ShaderCut& cut,
                                 std::string_view label) {
  const std::string name = cut_label(label, cut.features);
  if (cut.features.empty() && cut.entries.empty() && !shader::has_directives(wgsl))
    return module_of(device, wgsl, name);
  shader::Cut made = shader::cut(wgsl, cut.features);
  for (const shader::Fault& f : made.faults) {
    out::error("gpu: shader " + name + ".wgsl:" + std::to_string(f.line) + ": " + f.what +
               " Run ge shader cut on the resolved file to read the text this gives; "
               "skill: gpu, § Features.");
  }
  if (!cut.entries.empty()) made.text = shader::pruned(made.text, cut.entries);
  return module_of(device, made.text, name);
}

wgpu::ShaderModule create_shader(Device& device, std::string_view wgsl, std::string_view label) {
  return create_shader(device, wgsl, ShaderCut{}, label);
}

uint32_t PipelineSet::find(std::string_view label) const {
  for (size_t i = 0; i < entries_.size(); ++i)
    if (entries_[i].label == label) return static_cast<uint32_t>(i);
  return kNone;
}

uint32_t PipelineSet::note(Device& device, std::string label) {
  ++device.pipelines_created;
  if (!device.loading) {
    ++device.pipelines_after_load;
    // For who works on the game (`--log=gpu=info`): a player can do nothing about it.
    out::log_on(
        gpu_log(), out::Level::info,
        "gpu: pipeline '" + label +
            "' created mid-run, after end_load. A pipeline compiles for milliseconds on a "
            "real GPU, so this is a hitch: add it to the manifest; skill: gpu, § Pipelines.");
  }
  if (label.empty()) {
    out::warn("gpu: a pipeline with no label; next: give it one, errors and captures name it.");
  }
  if (out::enabled(gpu_log(), out::Level::debug))
    out::log_on(gpu_log(), out::Level::debug,
                "gpu: pipeline " + std::to_string(entries_.size()) + " '" + label + "' added");
  Entry entry;
  entry.label = std::move(label);
  entries_.push_back(std::move(entry));
  return static_cast<uint32_t>(entries_.size() - 1);
}

uint32_t PipelineSet::add_render(Device& device, const wgpu::RenderPipelineDescriptor& desc) {
  const uint32_t i = note(device, to_string(desc.label));
  entries_[i].future = device.device.CreateRenderPipelineAsync(
      &desc, wgpu::CallbackMode::WaitAnyOnly,
      [this, i](wgpu::CreatePipelineAsyncStatus status, wgpu::RenderPipeline p,
                wgpu::StringView msg) {
        Entry& e = entries_[i];
        if (status == wgpu::CreatePipelineAsyncStatus::Success) {
          e.render = std::move(p);
          return;
        }
        e.failed = true;
        out::error("gpu: render pipeline '" + e.label + "' failed: " + to_string(msg) +
                   " Fix its descriptor or its shader; skill: gpu.");
      });
  return i;
}

uint32_t PipelineSet::add_compute(Device& device, const wgpu::ComputePipelineDescriptor& desc) {
  const uint32_t i = note(device, to_string(desc.label));
  entries_[i].future = device.device.CreateComputePipelineAsync(
      &desc, wgpu::CallbackMode::WaitAnyOnly,
      [this, i](wgpu::CreatePipelineAsyncStatus status, wgpu::ComputePipeline p,
                wgpu::StringView msg) {
        Entry& e = entries_[i];
        if (status == wgpu::CreatePipelineAsyncStatus::Success) {
          e.compute = std::move(p);
          return;
        }
        e.failed = true;
        out::error("gpu: compute pipeline '" + e.label + "' failed: " + to_string(msg) +
                   " Fix its descriptor or its shader; skill: gpu.");
      });
  return i;
}

bool PipelineSet::finish(Device& device) {
  const auto start = std::chrono::steady_clock::now();
  size_t waited = 0;
  bool ok = true;
  for (Entry& e : entries_) {
    if (e.future.id != 0) {
      wait(device, e.future);
      ++waited;
    }
    e.future = {};
    ok = ok && !e.failed;
  }
  if (waited > 0 && out::enabled(gpu_log(), out::Level::debug)) {
    const double ms =
        std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count();
    out::log_on(gpu_log(), out::Level::debug,
                "gpu: waited " + std::to_string(int(ms)) + " ms for " + std::to_string(waited) +
                    " of " + std::to_string(entries_.size()) + " pipelines");
  }
  return ok;
}

bool PipelineSet::ready(Device& device) {
  bool all = true;
  for (Entry& e : entries_) {
    if (e.future.id == 0) continue;
    if (device.instance.WaitAny(e.future, 0) == wgpu::WaitStatus::Success)
      e.future = {};
    else
      all = false;
  }
  return all;
}

}  // namespace ge::gpu
