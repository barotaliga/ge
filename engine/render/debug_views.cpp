// The renderer's debug views: the settings, r_speeds' line once a second, the lists' commands.
//
// ge:summary Renderer debug views: the cvars, r_speeds' counting and report, the list commands
// ge:keywords debug-views r_speeds speeds_frame imagelist modellist shaderlist skinlist
// ge:skill render
// ge:test tests/render_debug_views_test.cpp
#include "render/debug_views.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <utility>

#include "console/console.hpp"
#include "console/cvar.hpp"

namespace ge::render {

namespace {

std::string fixed(double v, int places) {
  char b[48];
  std::snprintf(b, sizeof b, "%.*f", places, v);
  return b;
}

std::string size_text(uint64_t bytes) {
  if (bytes >= uint64_t{1024} * 1024)
    return fixed(static_cast<double>(bytes) / (1024.0 * 1024.0), 1) + " MB";
  if (bytes >= 1024u) return fixed(static_cast<double>(bytes) / 1024.0, 1) + " KB";
  return std::to_string(bytes) + " B";
}

constexpr int kDearest = 5;  // passes r_speeds 2 names

}  // namespace

void add_speeds_cvar(console::Cvars& cvars, int32_t& level, uint32_t extra) {
  namespace cn = console;
  cvars.bind({.name = "r_speeds",
              .fallback = "0",
              .flags = extra,
              .help = "Prints what the frames cost, once a second.",
              .kind = cn::CvarKind::integer,
              .min = 0,
              .max = 2,
              .values = "0: off (the default); 1: the frame, the CPU, the GPU, the draws; 2: and "
                        "the dearest passes",
              .related = "gpustats r_nocull"},
             &level);
}

void add_debug_view_cvars(console::Cvars& cvars, DebugViews& v, uint32_t extra) {
  namespace cn = console;
  struct View {
    const char* name;
    const char* help;
    bool* field;
    const char* related;
  };
  const View views[] = {
      {"r_showtris", "Draws every surface's triangle edges over the picture.", &v.show_tris,
       "r_shownormals r_measureoverdraw"},
      {"r_shownormals", "Draws each vertex's normal as a short line.", &v.show_normals,
       "r_showtris"},
      {"r_nocull", "Draws the whole level, nothing culled, to show what culling saves.", &v.no_cull,
       "r_speeds r_drawworld"},
      {"r_measureoverdraw", "Shows how many times each pixel was drawn, as a heat picture.",
       &v.measure_overdraw, "r_showtris r_speeds"},
      {"r_showimages", "Shows every loaded image as a sheet in place of the picture.",
       &v.show_images, "imagelist"},
  };
  for (const View& w : views)
    cvars.bind({.name = w.name,
                .fallback = "0",
                .flags = cn::kCheat | extra,
                .help = w.help,
                .kind = cn::CvarKind::boolean,
                .related = w.related},
               w.field);
  cvars.bind({.name = "r_drawworld",
              .fallback = "1",
              .flags = cn::kCheat | extra,
              .help = "Whether the level is drawn; 0 leaves only what moves.",
              .kind = cn::CvarKind::boolean,
              .related = "r_nocull"},
             &v.draw_world);
  add_speeds_cvar(cvars, v.speeds, extra);
}

void speeds_frame(SpeedsWatch& w, int level, const FrameStats& stats, double frame_s,
                  console::Console& con) {
  if (level <= 0) {
    w = {};
    return;
  }
  ++w.frames;
  w.since_s += frame_s;
  w.frame_ms += frame_s * 1000;
  double cpu = stats.prepare_ms;
  for (int i = 0; i < stats.count; ++i) cpu += stats.passes[static_cast<size_t>(i)].cpu_ms;
  w.cpu_ms += cpu;
  const double span = stats.gpu_span_ms();
  if (std::isfinite(span)) {
    w.span_ms += span;
    ++w.spans;
  }
  w.draws += stats.draws();
  w.dispatches += stats.dispatches();
  if (w.since_s < 1.0) return;
  for (const std::string& l : speeds_report(w, level, stats)) con.print(l);
  w = {};
}

std::vector<std::string> speeds_report(const SpeedsWatch& w, int level, const FrameStats& stats) {
  std::vector<std::string> out;
  if (w.frames <= 0) return out;
  const double n = w.frames;
  const double frame = w.frame_ms / n;
  std::string line =
      "speeds: " + std::to_string(w.frames) + " frames, " + fixed(frame, 2) + " ms each (" +
      fixed(frame > 0 ? 1000 / frame : 0.0, 0) + " fps), CPU " + fixed(w.cpu_ms / n, 2) +
      " ms, GPU " +
      (w.spans > 0 ? fixed(w.span_ms / w.spans, 2) + " ms" : std::string("unmeasured")) + ", " +
      std::to_string(static_cast<uint64_t>(std::llround(static_cast<double>(w.draws) / n))) +
      " draws, " +
      std::to_string(static_cast<uint64_t>(std::llround(static_cast<double>(w.dispatches) / n))) +
      " dispatches a frame";
  out.push_back(std::move(line));
  if (level < 2) return out;
  std::vector<const PassStat*> passes;
  for (int i = 0; i < stats.count; ++i) {
    const PassStat& p = stats.passes[static_cast<size_t>(i)];
    if (p.draws + p.dispatches > 0) passes.push_back(&p);
  }
  // The dearest on the GPU first; with no GPU times, the dearest to encode.
  const bool timed = std::any_of(passes.begin(), passes.end(),
                                 [](const PassStat* p) { return std::isfinite(p->gpu_ms); });
  auto cost = [timed](const PassStat* p) {
    return timed ? (std::isfinite(p->gpu_ms) ? p->gpu_ms : -1.0) : p->cpu_ms;
  };
  std::stable_sort(passes.begin(), passes.end(),
                   [&](const PassStat* a, const PassStat* b) { return cost(a) > cost(b); });
  if (passes.size() > kDearest) passes.resize(kDearest);
  for (const PassStat* p : passes)
    out.push_back("  " + std::string(p->name) + ": " +
                  (std::isfinite(p->gpu_ms) ? fixed(p->gpu_ms, 2) + " ms GPU, " : std::string()) +
                  fixed(p->cpu_ms, 2) + " ms CPU, " + std::to_string(p->draws) + " draws, " +
                  std::to_string(p->dispatches) + " dispatches");
  return out;
}

std::vector<std::string> asset_list_lines(std::string_view plural, std::vector<AssetRow> rows,
                                          std::string_view filter) {
  if (!filter.empty())
    std::erase_if(rows,
                  [filter](const AssetRow& r) { return r.name.find(filter) == std::string::npos; });
  std::stable_sort(rows.begin(), rows.end(),
                   [](const AssetRow& a, const AssetRow& b) { return a.name < b.name; });
  std::vector<std::string> out;
  out.reserve(rows.size() + 1);
  uint64_t total = 0;
  for (const AssetRow& r : rows) {
    total += r.bytes;
    std::string size = r.bytes > 0 ? size_text(r.bytes) : std::string("-");
    size.insert(0, size.size() < 10 ? 10 - size.size() : 0, ' ');
    out.push_back(size + "  " + r.name + (r.detail.empty() ? "" : "  " + r.detail));
  }
  out.push_back(std::to_string(rows.size()) + " " + std::string(plural) +
                (filter.empty() ? "" : " named with " + std::string(filter)) + ", " +
                size_text(total));
  return out;
}

void add_asset_list_commands(console::Console& con, const AssetLists& lists) {
  struct Kind {
    const char* word;
    const char* plural;
    const AssetList* list;
  };
  const Kind kinds[] = {{"imagelist", "images", &lists.images},
                        {"modellist", "models", &lists.models},
                        {"shaderlist", "shaders", &lists.shaders},
                        {"skinlist", "skins", &lists.skins}};
  for (const Kind& k : kinds) {
    if (!*k.list) continue;
    con.add_command(
        k.word,
        std::string(k.word) + " [word]: Lists the " + k.plural +
            " loaded, their sizes and the total; a word keeps those whose names hold it.",
        [k](console::Console& c, const console::Args& a) {
          const std::string_view filter = a.size() > 1 ? std::string_view(a[1]) : "";
          for (const std::string& l : asset_list_lines(k.plural, (*k.list)(), filter)) c.print(l);
        });
  }
}

}  // namespace ge::render
