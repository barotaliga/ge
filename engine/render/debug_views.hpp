// THE RENDERER'S DEBUG VIEWS, for every game's window: the settings a pass reads to show how a
// frame is made, the frame's counters printed as it runs, and the lists of what is loaded.
//
// - THE VIEWS (`DebugViews`, `add_debug_view_cvars`, cheats: they show what a player should not
//   see): `r_showtris` every surface's triangle edges over the frame, `r_shownormals` each
//   vertex's normal as a short line, `r_drawworld 0` the level left out (only what moves is
//   drawn), `r_nocull` nothing culled (the whole level drawn, to see what culling saves),
//   `r_measureoverdraw` each pixel's count of fragments as a heat picture, `r_showimages` every
//   loaded image laid out as a sheet in place of the frame. A pass reads the struct and honours
//   what it can (terrain.hpp and instances.hpp have the wire and overdraw probes these drive);
//   the window owns one and binds it.
// - THE COUNTERS (`r_speeds`, not a cheat): 1 prints, once a second, the frames drawn, the mean
//   frame, the CPU's part, the GPU's span, the draws and the dispatches; 2 adds the dearest passes
//   of the last frame (`speeds_frame` after each frame, off the FrameRecorder's stats).
// - THE LISTS (`imagelist`, `modellist`, `shaderlist`, `skinlist`): what the game has loaded, each
//   row its name, its size and a note, the total last; a word after the command keeps the rows
//   whose name holds it. A game registers the lists it keeps (`AssetLists`); one it leaves empty
//   has no command.
//
// Each setting is an engine name; a game whose own layer registers one of them declares it
// (`same` or `own`, docs/console.md § Layers), so the window binds them only when the game asks.
//
// ge:summary Renderer debug views: r_showtris and friends, r_speeds, and imagelist, modellist...
// ge:keywords debug-views r_showtris r_shownormals r_drawworld r_nocull r_measureoverdraw
// ge:keywords r_showimages r_speeds wireframe normals overdraw culling-off world-off
// ge:keywords imagelist modellist shaderlist skinlist asset-lists add_debug_view_cvars
// ge:keywords add_asset_list_commands speeds_frame speeds_report asset_list_lines add_speeds_cvar
// ge:skill render
// ge:test tests/render_debug_views_test.cpp
#pragma once

#include <cstdint>
#include <functional>
#include <string>
#include <string_view>
#include <vector>

#include "render/frame.hpp"

namespace ge::console {
class Console;
class Cvars;
}  // namespace ge::console

namespace ge::render {

struct DebugViews {
  bool show_tris = false;         // r_showtris
  bool show_normals = false;      // r_shownormals
  bool draw_world = true;         // r_drawworld
  bool no_cull = false;           // r_nocull
  bool measure_overdraw = false;  // r_measureoverdraw
  bool show_images = false;       // r_showimages
  int32_t speeds = 0;             // r_speeds: 0 off, 1 the totals, 2 and the dearest passes
};

// r_speeds alone, bound to `level` (a window that honours none of the views yet).
void add_speeds_cvar(console::Cvars& cvars, int32_t& level, uint32_t extra = 0);
// The seven settings bound to `v`: the views as cheats, r_speeds a player's, each with `extra`
// flags beside.
void add_debug_view_cvars(console::Cvars& cvars, DebugViews& v, uint32_t extra = 0);

// r_speeds' second: the frames read since the last line.
struct SpeedsWatch {
  double since_s = 0;  // wall time read
  int frames = 0;
  double frame_ms = 0, cpu_ms = 0, span_ms = 0;  // sums
  int spans = 0;                                 // frames whose GPU span was read
  uint64_t draws = 0, dispatches = 0;
};

// After each frame: its stats read while `level` is above 0, and once a second of wall time has
// passed the line (and at 2 the dearest passes) printed to `con`. Level 0 clears the watch.
void speeds_frame(SpeedsWatch& w, int level, const FrameStats& stats, double frame_s,
                  console::Console& con);
// The lines `speeds_frame` prints for `w` and the last frame's `stats`.
std::vector<std::string> speeds_report(const SpeedsWatch& w, int level, const FrameStats& stats);

// One row of a list: the name, its size in bytes (0 unknown), a note (its size in pixels, its
// format, its frames).
struct AssetRow {
  std::string name;
  uint64_t bytes = 0;
  std::string detail;
};
using AssetList = std::function<std::vector<AssetRow>()>;

// The lists a game keeps (an empty one has no command).
struct AssetLists {
  AssetList images, models, shaders, skins;
};

// imagelist, modellist, shaderlist and skinlist on `con` for the lists `lists` has (which must
// outlive it).
void add_asset_list_commands(console::Console& con, const AssetLists& lists);
// The lines a list command prints: the rows whose name holds `filter` ("" every one), each its
// size and name and note, then "<n> <plural>, <size>".
std::vector<std::string> asset_list_lines(std::string_view plural, std::vector<AssetRow> rows,
                                          std::string_view filter);

}  // namespace ge::render
