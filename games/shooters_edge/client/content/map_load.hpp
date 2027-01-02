// A MAP LOADED BEHIND THE WINDOW: the window keeps drawing (the title, or the map still playing,
// and a spinner in the corner) while a map is read, its world made and its pipelines compiled.
// Three steps, the first two on a thread of their own:
//
//   1. the map's file read (`load_map`: listen.hpp's `load_named_map`); the caller starts it on
//      the listen server (which knows then which models the world needs) and asks for its world;
//   2. the world's CPU half read (`load_world`: world_draw.hpp's `read_world`, the seconds of a
//      load: the textures and skins decoded, the rebaked light read);
//   3. its GPU half begun on the window's thread and its pipelines compiled while frames go on
//      (`world_compiled`), then finished: `step_load` hands the world over.
//
// A thread reads only what the load holds itself (the map's bytes, the picture's settings, the
// model names, copied when the step starts) and the search path, which the caller keeps until
// `cancel_load` has waited the threads out. A world asked for while one is loading takes its
// place; the old one's thread is let run out and its result dropped.
//
// ge:summary A map loaded behind the window: read and decoded on a thread, compiled while drawing
// ge:keywords map-load background-load async loading spinner load_map load_world step_load
// ge:keywords cancel_load take_load freeze hitch title warm-up no-visibility no_visibility
// ge:keywords level-picture loading-picture draw_level_picture draw_title_loading new_level_loading
// ge:skill render shooter
#pragma once

#include <atomic>
#include <chrono>
#include <cstdint>
#include <functional>
#include <future>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "console/console.hpp"
#include "console/view.hpp"
#include "gpu/device.hpp"
#include "shooters_edge/app/look.hpp"
#include "shooters_edge/client/content/files.hpp"
#include "shooters_edge/client/content/game_folder.hpp"
#include "shooters_edge/client/listen/listen.hpp"
#include "shooters_edge/client/module/game_adapter.hpp"
#include "shooters_edge/client/module/game_screen.hpp"
#include "shooters_edge/client/remix/remix.hpp"
#include "shooters_edge/client/window/load_line.hpp"
#include "shooters_edge/client/window/loading_screen.hpp"
#include "shooters_edge/client/world/world_draw.hpp"
#include "shooters_edge/menu/classic_art.hpp"
#include "shooters_edge/menu/loading_page.hpp"
#include "ui/draw.hpp"
#include "viewmodel/held.hpp"

namespace shooters_edge::client {

struct MapRead {
  std::unique_ptr<LoadedMap> map;
  std::string error;
  std::string said;  // classic remix's line for another game's map ("" none)
};
struct WorldReadDone {
  WorldReadPtr read;
  std::string error;
};

struct DemoState;
struct JoinGreeting;

struct MapLoad {
  std::string what;    // the map loading, for the spinner's caption ("" none)
  double since_s = 0;  // the window's clock when it began
  std::string shown;   // the map of the world last handed over ("" none yet)
  std::string game;    // the id of the game whose world is loading (its adapter's)
  std::chrono::steady_clock::time_point began;  // the same, for the line a world's arrival says
  std::future<MapRead> map;
  std::future<WorldReadDone> world;
  std::shared_ptr<std::atomic<float>> read_share;  // how far that read is, 0..1, by its thread
  WorldDrawPtr compiling;                          // its GPU half, its pipelines compiling
  WorldDrawPtr warming;  // made, warmed up offscreen a few frames before it is shown (warm_world)
  int warmed = 0;        // the warm-up frames it has had
  std::vector<std::future<WorldReadDone>> dropped;  // reads let run out
  // The figures the last world asked for was read with (demo_video.hpp's `demo_models`).
  std::vector<std::string> figures;
  // Classic remix's other game (client/remix/remix.hpp): a map its packs hold is read from them and
  // its world drawn with its own files; null or off: the played game's alone. The window's,
  // outliving the load.
  const RemixFiles* remix = nullptr;
  bool plaque_gone = false;  // the loading plaque gave up on this load (kPlaqueMostS)
  // The server's model list's length the world shown last tried to read its models again for
  // (take_load): a list grown mid-level is read once at each length, not every frame on a failure.
  size_t models_tried = 0;
};

// The most seconds the loading plaque stays over a load: then "Loading plaque timed out." and the
// spinner in its place, the load going on.
inline constexpr double kPlaqueMostS = 120;

// Whether `f` holds a result now; with `wait`, waited for (false only when it holds none).
template <class T>
bool arrived(std::future<T>& f, bool wait) {
  if (!f.valid()) return false;
  if (wait) f.wait();
  return f.wait_for(std::chrono::seconds(0)) == std::future_status::ready;
}

// Whether any step is in flight.
bool busy(const MapLoad& load);
// Whether a level other than the one last shown is loading (a world made again for the same
// level, its figures changed, is not one): what a game's own loading picture is drawn for.
bool new_level_loading(const MapLoad& load);
// The spinner's caption: LOADING and the map's name in capitals ("LOADING" before it has one);
// "" when nothing is in flight.
std::string load_caption(const MapLoad& load);
// The same for the loading screen (menu/loading_page.hpp): what the step in flight does, and the
// share of the whole load done.
shooters_edge::menu::LoadingWork load_work(const MapLoad& load);

// A classic game's map loading in its console (load_line.hpp): while `load` is busy at `now_s`,
// its line printed or rewritten and the console held. False when nothing loads.
bool console_load_line(const MapLoad& load, LoadLine& line, ge::console::Console& con,
                       ge::console::ConsoleView& view, double now_s);
// Once `load` is done, or at once while the world shown is another's (`elsewhere`): the console it
// held let go, unless `keep` (a game's start or a demo's first frames still hold it).
void release_load_line(const MapLoad& load, LoadLine& line, ge::console::ConsoleView& view,
                       bool keep, bool elsewhere = false);
// What a load in flight shows over the frame: a single-player game in its pack's pictures the
// loading plaque (gfx/loading) for up to kPlaqueMostS; anything else the spinner and its caption,
// over the game's own picture of a new level (`draw_level_picture`) when `screens` has one.
void draw_loading(ge::ui::DrawList& dl, const MapLoad& load, const Listen& l,
                  const shooters_edge::menu::ClassicArt& art, int w, int h, double now_s,
                  const GameScreens* screens = nullptr);
// While a new level loads (`new_level_loading`), the loading game's own picture of it from its
// screen (game_screen.hpp's `draw_loading`) over the whole `w` by `h` screen; false: none.
bool draw_level_picture(ge::ui::DrawList& dl, const MapLoad& load, const GameScreens& screens,
                        int w, int h);
// The title's frames while a world loads with none shown: the game's picture of the new level,
// or with none what a joined server says of itself (`told`, null: none joined), then the spinner
// with `caption` ("": none) turning `for_s` seconds at `now_s`.
void draw_title_loading(ge::ui::DrawList& dl, const MapLoad& load, const GameScreens& screens,
                        std::string_view caption, double for_s, double now_s, int w, int h,
                        const JoinGreeting* told = nullptr);
// The same with Shooter's Edge's loading screen for the spinner: `page` over all of it while a
// start or a switch of game is under way (`up`), else where the game has no picture of the level
// and `told` says nothing. Whether the page was drawn.
bool draw_title_page(ge::ui::DrawList& dl, const MapLoad& load, const GameScreens& screens,
                     std::string_view caption, double for_s, double now_s, int w, int h,
                     const JoinGreeting* told, LoadingScreen& page);

// Step 1: `name` read from `files` on a thread.
void load_map(MapLoad& load, const SearchPath& files, const std::string& name, double now_s);
// Step 2: `map`'s world (in `picture`'s look, with the server's `models` standing in it) read on
// a thread; a world already loading is dropped for it. `vweps`: the server's visible weapons'
// list (world_models.hpp's ModelLoad).
void load_world(MapLoad& load, const SearchPath& files, const LoadedMap& map,
                const look::Picture& picture, std::span<const std::string> models,
                const GameAdapter& game, double now_s, std::span<const std::string> vweps = {},
                std::span<const std::string> figures = {});

// What a recording's or a joined match's world is read with: its models, its visible weapons
// and its figures, the last kept in `load` (`MapLoad::figures`) for `figures_due` to tell by.
ModelLoad demo_models(const DemoState& s, MapLoad& load);
// Whether the world is to be made again for the figures the match shows now: the last frame drew
// one in another's look (`world_wants_figures`), the figures are not those it was read with,
// no load is running, and the moment suits (`figures_moment`, demo.hpp; `behind`: the world is made
// again on a thread while the last stays drawn).
bool figures_due(const WorldDraw* world, const MapLoad& load, const DemoState& s,
                 bool behind = false);
// Whether `s` names a figure its world was not read with, before any picture shows it: a film's own
// scene names all of its people at once.
bool figures_missing(const MapLoad& load, const DemoState& s);

// What a Quake II map read with no visibility says (the map still plays, everything drawn).
inline constexpr std::string_view kNoVisibility =
    "Map has no Visibility, expect bugs and bad performance!";

// What a frame's step gave: a map read (start it on the server, then `load_world`), a world made
// (draw it from now on), or a step that failed (which, and its reason).
enum class LoadFailed : uint8_t { none, map, world };
struct LoadStep {
  std::unique_ptr<LoadedMap> map;
  WorldDrawPtr world;
  LoadFailed failed = LoadFailed::none;
  std::string error;
  std::string said;  // classic remix's line for another game's map ("" none)
};
// One frame's look at the load: what has finished, and the next step begun. With `wait` each step
// in flight is waited for (a measured run, which must not draw a frame before its map).
LoadStep step_load(MapLoad& load, ge::gpu::Device& device, uint32_t width, uint32_t height,
                   wgpu::TextureFormat format, const look::Picture& picture,
                   std::span<const ge::viewmodel::HeldModel> weapons, bool wait);

// THE WINDOW'S TURN: one frame's step taken (every step with `measured`): a map read started on
// `listen` (`game_folder.hpp`'s `start_map`; a game's first map that does not read loads nothing,
// and the window goes back to its title) and its world asked for; a rebuild that failed said on
// `con`, the old world kept; a world made warmed up from `at.view` a frame at a time (a measured
// run: not at all) and then handed over to `world` (`current`: it is the server's map's; `fresh`: a
// new map's, so what was seen of the last is let go). 0, or the window's exit code (1 the world, 2
// the server) with the error line said. A world shown whose server's model list grew since (a model
// a hosted game library first precached mid-level) reads the new models in, the map kept.
struct LoadWindow {
  ge::gpu::Device* device = nullptr;
  uint32_t width = 0, height = 0;
  wgpu::TextureFormat format = wgpu::TextureFormat::Undefined;
  look::Picture* picture = nullptr;  // its `fog_level` written as a world is shown
  std::span<const ge::viewmodel::HeldModel> weapons;
  const SearchPath* files = nullptr;
  const GameAdapter* adapter = nullptr;
  const GameContent* content = nullptr;
  // Where the player will first see the new world from (a warm-up frame's view).
  std::function<ge::render::FrameView()> view;
};
// A warm-up frame's new shadow cubes (a frame shown draws 2), and the most frames a world is
// warmed before it is shown whatever is left.
inline constexpr int kWarmCubes = 2, kMostWarmFrames = 40;
int take_load(MapLoad& load, const LoadWindow& at, Listen& listen, ge::console::Console& con,
              bool measured, double now_s, WorldDrawPtr& world, bool& current, bool& fresh);
// A demo's or a joined game's world (started with `load_world`): read on its thread and built a
// step a frame, so the window keeps its frames; `wait` (a timedemo, or leaving one) does it all
// now. `world` takes it once it is made. False when it failed (said on the log).
bool step_demo_world(MapLoad& load, const LoadWindow& at, bool wait, WorldDrawPtr& world);

// Every step stopped, its threads waited out (before the search path they read is let go).
void cancel_load(MapLoad& load);

}  // namespace shooters_edge::client
