// SHADERS AND PIPELINES, made at load. A shader module is made from embedded WGSL (the
// `ge_embed_wgsl` CMake step turns `<name>.wgsl` into `<name>.wgsl.hpp`, so no shader is read
// from disk at run time) and its compile messages become error lines with the label and the
// line. A pipeline is made through a `PipelineSet`, the game's pipeline manifest: every entry
// starts compiling asynchronously when it is added and `finish` waits for them all, so a load
// compiles in parallel and a frame never does. `ready` asks without waiting, so a window can keep
// drawing (a loading spinner, the last map) while a new map's pipelines compile, and finish once
// it says they are done.
//
// A SHADER CUT BY FEATURE: a shader that serves several looks or games wraps what varies in
// `#if` blocks (shader/features.hpp), and a pipeline's module is made from the text with only its
// own features' blocks, pruned to what its entry points reach (shader/reach.hpp). The GPU's
// compiler is handed that text and nothing else. A manifest keys each pipeline by its label with
// the cut in it (`cut_label`: "world.draw[fog+taps=8]"), and `find` asks whether a load has it
// already, so a load adds only the pipelines its content can show, and a look switched from a
// menu is a load step (`begin_load`, device.hpp) that adds what is missing.
//
// THE CREATION COUNTER: every pipeline counts on its device (`pipelines_created`). After
// `end_load` (device.hpp), adding one is an error line naming it and counts in
// `pipelines_after_load`, which tests and labs read: a pipeline made mid-run is a hitch on a
// real GPU. The fix is always to add it to the manifest.
//
// ge:summary Shader modules from embedded WGSL; the pipeline manifest and its creation counter
// ge:keywords gpu shader wgsl shader-module compilation-info pipeline render-pipeline
// ge:keywords compute-pipeline manifest pipeline-set create-async creation-counter mid-run
// ge:keywords create_shader add_render add_compute finish ready poll background-load
// ge:keywords shader-cache shader-cut features entries cut_label find keyed begin_load
// ge:skill gpu
// ge:test tests/gpu_device_test.cpp tests/gpu_capture_test.cpp
#pragma once

#include <cstdint>
#include <limits>
#include <string>
#include <string_view>
#include <vector>

#include <span>

#include "gpu/device.hpp"

namespace ge::gpu {

// Compile `wgsl` into a module labelled `label`. Compile errors are error lines quoting the
// label, line and column; the module is still returned (Dawn makes it an error object, and
// a pipeline that uses it fails validation by name). A device keeps each module by its text
// (`Device::shaders`): the same WGSL asked for again, by another pass or the next map's world,
// is the module made the first time, its parse and its messages not repeated. Text with feature
// directives is cut with every feature off (the shader's empty set).
wgpu::ShaderModule create_shader(Device& device, std::string_view wgsl, std::string_view label);

// What to make of a shader's text for one pipeline (or a few that share a module).
struct ShaderCut {
  // The features on ("fog") and the values changed ("taps=8"); the rest are off or at their
  // defaults. A name the shader does not declare is an error line.
  std::span<const std::string_view> features;
  // When not empty: the module holds only what these entry points reach (and every `override`,
  // which a pipeline may set by name). Empty keeps every declaration the cut left.
  std::span<const std::string_view> entries;
};

// The module of `wgsl` cut to `cut`, labelled `cut_label(label, cut.features)`. A directive's
// mistake is an error line with its line in the embedded text; `ge shader cut` prints the text
// a cut gives.
wgpu::ShaderModule create_shader(Device& device, std::string_view wgsl, const ShaderCut& cut,
                                 std::string_view label);

// "<label>[fog+taps=8]", the features sorted; `label` alone for no features. The key of a cut
// shader's module and of the pipelines made from it.
std::string cut_label(std::string_view label, std::span<const std::string_view> features);

// A pipeline manifest being loaded. Entries are indices in the order they were added.
class PipelineSet {
 public:
  // Start compiling a pipeline; `desc.label` names it (required: it is the error's subject).
  uint32_t add_render(Device& device, const wgpu::RenderPipelineDescriptor& desc);
  uint32_t add_compute(Device& device, const wgpu::ComputePipelineDescriptor& desc);

  // Wait for every pipeline added so far. False when any failed (each failure was an error
  // line naming its pipeline).
  bool finish(Device& device);
  // Whether every pipeline added so far is done (compiled or failed), without waiting; `finish`
  // then returns at once.
  bool ready(Device& device);

  // The entry labelled `label` (the manifest's key: a pipeline's label names its pass and its
  // cut), or kNone. A load asks before it adds, so a pipeline another map or look already made
  // is not made again.
  static constexpr uint32_t kNone = std::numeric_limits<uint32_t>::max();
  uint32_t find(std::string_view label) const;

  const wgpu::RenderPipeline& render(uint32_t i) const { return entries_[i].render; }
  const wgpu::ComputePipeline& compute(uint32_t i) const { return entries_[i].compute; }
  size_t size() const { return entries_.size(); }

 private:
  struct Entry {
    std::string label;
    wgpu::Future future{};
    wgpu::RenderPipeline render;
    wgpu::ComputePipeline compute;
    bool failed = false;
  };
  uint32_t note(Device& device, std::string label);
  std::vector<Entry> entries_;
};

}  // namespace ge::gpu
