// gpustats: any game's next frames measured off its recorder (gpu_watch.hpp).
//
// ge:summary gpustats: the frames read, their medians, the report, the command
// ge:keywords gpustats gpu-watch report median add_gpustats
// ge:skill render perf
// ge:test tests/render_gpu_watch_test.cpp
#include "render/gpu_watch.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>

#include "console/console.hpp"
#include "gpu/device.hpp"
#include "gpu/modern.hpp"

namespace ge::render {

namespace {

double median(std::vector<double> v) {
  if (v.empty()) return 0;
  const auto mid = v.begin() + static_cast<std::ptrdiff_t>(v.size() / 2);
  std::nth_element(v.begin(), mid, v.end());
  return *mid;
}

std::string fixed(double v, int places) {
  char b[48];
  std::snprintf(b, sizeof b, "%.*f", places, v);
  return b;
}

}  // namespace

void start_gpu_watch(GpuWatch& w, int frames, bool quiet, bool all) {
  w = {};
  w.left = std::clamp(frames, 1, 6000);
  w.quiet = quiet;
  w.all = all;
}

void gpu_watch_frame(GpuWatch& w, const FrameStats& stats, double frame_s, console::Console& con) {
  if (w.left <= 0) return;
  w.frame_ms.push_back(frame_s * 1000);
  double cpu = stats.prepare_ms;  // the frame's decisions, then each pass's encoding
  for (int i = 0; i < stats.count; ++i) cpu += stats.passes[static_cast<size_t>(i)].cpu_ms;
  w.cpu_ms.push_back(cpu);
  // The GPU's side of the frame its times are of, once each; stats made by hand have only passes.
  const double span = stats.gpu_span_ms();
  if (!std::isnan(span) && (stats.timed_count == 0 || stats.timed_frame != w.timed_frame)) {
    w.timed_frame = stats.timed_frame;
    w.span_ms.push_back(span);
    auto add = [&w](std::string_view name, bool worked, double ms) {
      if (!worked || std::isnan(ms)) return;
      auto at = std::find_if(w.pass_ms.begin(), w.pass_ms.end(),
                             [&](const auto& e) { return e.first == name; });
      if (at == w.pass_ms.end()) at = w.pass_ms.insert(w.pass_ms.end(), {std::string(name), {}});
      at->second.push_back(ms);
    };
    for (int i = 0; i < stats.timed_count; ++i) {
      const TimedPass& p = stats.timed[static_cast<size_t>(i)];
      add(p.name, p.worked, p.gpu_ms);
    }
    for (int i = 0; i < stats.count && stats.timed_count == 0; ++i) {
      const PassStat& p = stats.passes[static_cast<size_t>(i)];
      add(p.name, p.draws + p.dispatches > 0, p.gpu_ms);
    }
  }
  ++w.read;
  if (--w.left > 0) return;
  w.report = gpu_watch_report(w);
  if (!w.quiet)
    for (const std::string& l : w.report) con.print(l);
}

std::vector<std::string> gpu_watch_report(const GpuWatch& w, size_t passes) {
  const double frame = median(w.frame_ms), cpu = median(w.cpu_ms);
  std::vector<std::string> out = {
      "gpustats: frame " + fixed(frame, 2) + " ms (" + fixed(frame > 0 ? 1000 / frame : 0.0, 0) +
      " fps) median over " + std::to_string(w.read) + " frames; the frame's CPU " + fixed(cpu, 2) +
      " ms; the rest (game, effects, HUD, waiting for the display) " +
      fixed(std::max(0.0, frame - cpu), 2) + " ms"};
  if (w.span_ms.empty()) {
    out.push_back("gpustats: GPU frame not measured (this GPU has no timestamp queries)");
    return out;
  }
  out.push_back("gpustats: GPU frame span, median " + fixed(median(w.span_ms), 2) + " ms");
  if (w.span_ms.size() >= 20) {  // by tenths of the run: a GPU that slowed partway is a step
    std::string tenths = "gpustats: span median by tenth of the run, ms:";
    const size_t n = w.span_ms.size();
    for (size_t k = 0; k < 10; ++k)
      tenths +=
          " " + fixed(median({w.span_ms.begin() + static_cast<std::ptrdiff_t>(n * k / 10),
                              w.span_ms.begin() + static_cast<std::ptrdiff_t>(n * (k + 1) / 10)}),
                      2);
    out.push_back(tenths);
  }
  if (w.all) passes = w.pass_ms.size();
  if (w.pass_ms.empty() || w.span_ms.empty()) return out;
  std::vector<std::pair<double, size_t>> order;
  for (size_t i = 0; i < w.pass_ms.size(); ++i) {
    double sum = 0;
    for (const double ms : w.pass_ms[i].second) sum += ms;
    order.push_back({sum / static_cast<double>(w.span_ms.size()), i});
  }
  std::sort(order.begin(), order.end(),
            [](const auto& a, const auto& b) { return a.first > b.first; });
  out.push_back("  GPU by pass (mean a frame; median where it ran, in how many):");
  for (size_t k = 0; k < order.size() && k < passes; ++k) {
    const auto& [name, ms] = w.pass_ms[order[k].second];
    out.push_back("    " + name + " " + fixed(order[k].first, 3) + " ms; " + fixed(median(ms), 3) +
                  " ms in " + std::to_string(ms.size()) + " of " +
                  std::to_string(w.span_ms.size()));
  }
  return out;
}

void add_gpustats(console::Console& con, GpuWatch& w) {
  con.add_command("gpustats",
                  "gpustats [frames] [all]: Prints what the next frames cost on the GPU, the most "
                  "costly parts first. all lists every part.",
                  [&w](console::Console& c, const console::Args& a) {
                    int frames = 60;
                    bool all = false;  // in either order, and alone
                    for (size_t i = 1; i < a.size(); ++i) {
                      if (a[i] == "all")
                        all = true;
                      else
                        frames = std::atoi(a[i].c_str());
                    }
                    start_gpu_watch(w, frames, false, all);
                    c.print("gpustats: reading the next " + std::to_string(w.left) + " frames...");
                  });
  con.set_command_related("gpustats", "gpudebug profile framestats");
}

std::string shown_line(const gpu::Device::Shown& s) {
  if (s.format.empty()) return "shown: no window surface yet";
  std::string l = "shown: " + s.format + (s.format == "RGBA16Float" ? " (HDR)" : " (SDR)");
  if (s.sdr_white > 0) {
    char b[96];
    std::snprintf(b, sizeof b, ", SDR white %.2f, headroom %.2f", s.sdr_white, s.headroom);
    l += b;
  } else if (s.format == "RGBA16Float") {
    l += ", the post pass draws SDR into it (vid_hdr off)";
  }
  return l;
}

void add_gpu_features(console::Console& con, const gpu::Device* device) {
  con.add_command("gpu_features",
                  "gpu_features: Lists the modern GPU features (HDR, upscaling, bindless, low "
                  "latency and more), whether each runs on this machine, and why not.",
                  [device](console::Console& c, const console::Args&) {
                    if (device == nullptr) {
                      c.print("gpu_features: no GPU is drawing this game.");
                      return;
                    }
                    for (const std::string& l : gpu::modern_lines(gpu::modern_inputs(*device)))
                      c.print("gpu_features: " + l);
                    c.print("gpu_features: " + shown_line(device->shown));
                  });
  con.set_command_related("gpu_features", "gpustats gpudebug");
}

std::vector<std::string> gpu_notes(const GpuWatch& w, const gpu::Device* device) {
  std::vector<std::string> out = {"# gpu"};
  if (device != nullptr) {
    out.push_back("adapter " + gpu::adapter_line(*device));
    for (const std::string& l : gpu::modern_lines(gpu::modern_inputs(*device)))
      out.push_back("modern " + l);
  }
  if (w.report.empty()) {
    out.push_back(
        "no frames measured (the frames before the picture drew no world: a menu, the "
        "title or a lobby)");
  } else {
    out.insert(out.end(), w.report.begin(), w.report.end());
  }
  return out;
}

}  // namespace ge::render
