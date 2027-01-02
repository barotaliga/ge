// A map loaded behind the window (map_load.hpp).
//
// ge:summary The map loader's threads and steps: the file, the world's CPU half, the compile
// ge:keywords map-load load_map load_world step_load cancel_load future thread
// ge:skill render shooter
#include "shooters_edge/client/content/map_load.hpp"

#include "shooters_edge/client/demos/demo_video.hpp"
#include "shooters_edge/client/join/join_greeting.hpp"

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <exception>
#include <memory>
#include <string>
#include <thread>
#include <utility>

#include "core/num_text.hpp"
#include "core/output.hpp"
#include "hud/spinner.hpp"
#include "prof/zones.hpp"
#include "shooters_edge/hud/layout.hpp"
#include "shooters_edge/menu/level_screens.hpp"

namespace shooters_edge::client {

namespace {

// A thread's step that threw (out of memory, a file system's error): the step fails with it.
std::string failed_on(const std::string& what, const std::exception& e) {
  return what + " did not read: " + e.what();
}

// The threads' steps: a throw is the step's failure, with its reason.
MapRead read_map(const SearchPath* files, const RemixFiles* remix, const std::string& name) {
  MapRead r;
  try {
    r.map = load_remixed_map(*files, name, remix, r.error, &r.said);
    // A Quake II map with no visibility loads, everything seen from everywhere: the player told.
    if (r.map && r.map->bsp.map.family == ge::bsp::Family::v38 && r.map->bsp.map.pvs.empty())
      r.said += std::string(r.said.empty() ? "" : "\n") + std::string(kNoVisibility);
  } catch (const std::exception& e) {
    r.map.reset();
    r.error = failed_on("the map " + name, e);
  }
  return r;
}

WorldReadDone read_world_of(const SearchPath* files, const GameAdapter* game,
                            const std::shared_ptr<const LoadedMap>& map,
                            const std::shared_ptr<const std::vector<std::string>>& names,
                            const std::shared_ptr<const std::vector<std::string>>& vweps,
                            const std::shared_ptr<const std::vector<std::string>>& figures,
                            const look::Picture& picture,
                            const std::shared_ptr<std::atomic<float>>& share) {
  WorldReadDone r;
  try {
    ModelLoad load{*names, {}, *vweps, *figures};
    load.share = share.get();
    r.read = read_world(*files, *map, picture, load, r.error, *game);
  } catch (const std::exception& e) {
    r.read.reset();
    r.error = failed_on("the world of " + map->name, e);
  }
  return r;
}

template <class T>
bool done(const std::future<T>& f) {
  return f.valid() && f.wait_for(std::chrono::seconds(0)) == std::future_status::ready;
}

// `next` drawn from now on; `same`: made again for the level shown, whose fog stays.
void show_world(WorldDrawPtr& world, WorldDrawPtr next, bool same, look::Picture& picture) {
  if (same && world) keep_world_fog(*next, *world);
  picture.fog_level = world_fog_level(*next);
  world = std::move(next);
}

}  // namespace

bool new_level_loading(const MapLoad& l) { return busy(l) && !l.what.empty() && l.what != l.shown; }

bool busy(const MapLoad& l) {
  return l.map.valid() || l.world.valid() || l.compiling != nullptr || l.warming != nullptr;
}

std::string load_caption(const MapLoad& l) {
  if (!busy(l)) return "";
  std::string s = "LOADING";
  if (!l.what.empty()) s += " ";
  for (const char c : l.what) s += (c >= 'a' && c <= 'z') ? char(c - 'a' + 'A') : c;
  return s;
}

shooters_edge::menu::LoadingWork load_work(const MapLoad& l) {
  // Where each step begins on the bar, by about how long it takes.
  constexpr float kRead = 0.05f, kBuild = 0.7f, kWarm = 0.92f;
  if (l.map.valid()) return {"", "Opening " + l.what, 0.01f};
  if (l.world.valid())
    return {"", "Loading " + l.what,
            kRead + (kBuild - kRead) * (l.read_share ? l.read_share->load() : 0)};
  if (l.compiling) {
    const float built = world_built_share(*l.compiling);  // then its pipelines are waited for
    return {"", built < 1 ? "Building " + l.what : "Preparing the graphics",
            kBuild + (kWarm - kBuild) * built};
  }
  const float warm = static_cast<float>(l.warmed) / static_cast<float>(kMostWarmFrames);
  return {"", "Almost ready", kWarm + (1 - kWarm) * std::min(1.0f, warm)};
}

bool console_load_line(const MapLoad& load, LoadLine& line, ge::console::Console& con,
                       ge::console::ConsoleView& view, double now_s) {
  if (!busy(load) || line.given_up) return false;
  hold_load_line(load.what, load.since_s, line, con, view, now_s);
  return true;
}

void release_load_line(const MapLoad& load, LoadLine& line, ge::console::ConsoleView& view,
                       bool keep, bool elsewhere) {
  release_load_line(busy(load), elsewhere, line, view, keep);
}

void load_map(MapLoad& l, const SearchPath& files, const std::string& name, double now_s) {
  l.what = name;
  l.since_s = now_s;
  l.began = std::chrono::steady_clock::now();
  l.plaque_gone = false;
  l.map = std::async(std::launch::async, read_map, &files, l.remix, name);
}

void load_world(MapLoad& l, const SearchPath& files, const LoadedMap& map,
                const look::Picture& picture, std::span<const std::string> models,
                const GameAdapter& game, double now_s, std::span<const std::string> vweps,
                std::span<const std::string> figures) {
  if (l.world.valid()) l.dropped.push_back(std::move(l.world));
  l.compiling.reset();
  l.warming.reset();  // a world made again replaces one still warming
  l.game = game.game->id;
  if (l.what.empty() || l.what != map.name) {
    l.what = map.name;
    l.since_s = now_s;
    l.began = std::chrono::steady_clock::now();
    l.plaque_gone = false;
  }
  // The thread's own copies: the map's bytes (the server keeps its own map), the names.
  auto copy = std::make_shared<LoadedMap>();
  copy->name = map.name;
  copy->from_file = map.from_file;
  copy->file = map.file;
  copy->from_game = map.from_game;
  copy->played_by = map.played_by;
  std::shared_ptr<const LoadedMap> at = std::move(copy);
  // Another game's map (classic remix): its world from both games' files, its textures in its own
  // palette (world_draw.cpp); the same files for a game's own map whose rules wear the other
  // game's weapons or whose monsters are its (their models are the other game's).
  const SearchPath* from =
      l.remix != nullptr ? &l.remix->level_from(files, !map.from_game.empty()) : &files;
  auto listed = std::make_shared<const std::vector<std::string>>(models.begin(), models.end());
  auto listed_vweps = std::make_shared<const std::vector<std::string>>(vweps.begin(), vweps.end());
  auto shown = std::make_shared<const std::vector<std::string>>(figures.begin(), figures.end());
  l.read_share = std::make_shared<std::atomic<float>>(0.0f);
  l.world = std::async(std::launch::async, read_world_of, from, &game, at, listed, listed_vweps,
                       shown, picture, l.read_share);
}

LoadStep step_load(MapLoad& l, ge::gpu::Device& device, uint32_t width, uint32_t height,
                   wgpu::TextureFormat format, const look::Picture& picture,
                   std::span<const ge::viewmodel::HeldModel> weapons, bool wait) {
  LoadStep out;
  // The reads let run out, dropped once they have.
  std::erase_if(l.dropped, [](const std::future<WorldReadDone>& f) { return done(f); });
  if (l.map.valid() && (wait || done(l.map))) {
    MapRead r = l.map.get();
    out.map = std::move(r.map);
    out.said = std::move(r.said);
    if (!out.map) {
      out.failed = LoadFailed::map;
      out.error = r.error;
      l.what.clear();
    }
    return out;  // the caller starts it on the server, then asks for its world
  }
  if (l.world.valid() && (wait || done(l.world))) {
    WorldReadDone r = l.world.get();
    if (!r.read) {
      out.failed = LoadFailed::world;
      out.error = r.error;
      l.what.clear();
      return out;
    }
    GE_ZONE("load.begin_world");  // the world's GPU half started: its uploads
    l.compiling =
        begin_world(device, std::move(r.read), width, height, format, picture, weapons, out.error);
    if (!l.compiling) {
      out.failed = LoadFailed::world;
      l.what.clear();
      return out;
    }
  }
  if (l.compiling && (wait || world_compiled(device, *l.compiling))) {
    GE_ZONE("load.finish_world");
    if (!finish_world(device, *l.compiling, width, height, out.error)) {
      out.failed = LoadFailed::world;
      l.compiling.reset();
      l.what.clear();
      return out;
    }
    out.world = std::move(l.compiling);  // `what` stays up while it warms
  }
  return out;
}

int take_load(MapLoad& l, const LoadWindow& at, Listen& listen, ge::console::Console& con,
              bool measured, double now_s, WorldDrawPtr& world, bool& current, bool& fresh) {
  namespace out = ge::core::output;
  fresh = false;
  // The game left while its world was being made: nobody will stand in it.
  if (!listen.map && (l.world.valid() || l.compiling || l.warming)) {
    if (l.world.valid()) l.dropped.push_back(std::move(l.world));
    l.compiling.reset();
    l.warming.reset();
    l.what.clear();
    current = false;
  }
  if (busy(l) && listen.campaign_host && !l.plaque_gone && now_s - l.since_s >= kPlaqueMostS) {
    l.plaque_gone = true;
    con.print("Loading plaque timed out.");
  }
  while (busy(l)) {
    LoadStep step =
        step_load(l, *at.device, at.width, at.height, at.format, *at.picture, at.weapons, measured);
    std::string error;
    if (step.failed == LoadFailed::world && current) {
      con.print("map: " + step.error);  // a rebuild that failed: the old world stays
    } else if (step.failed == LoadFailed::world) {
      out::error("shooters_edge: the new world draw did not load: " + step.error +
                 "; see docs/rendering.md");
      return 1;
    } else if (step.failed == LoadFailed::map) {
      con.print("map: " + step.error);
      listen.pending_map.clear();  // nothing playing: the window goes back to its title
    }
    // A game whose matches are its own server's (profiles::GameProfile's `module_rules`): the
    // map is there, so the game's server is started on it inside the window and joined
    // (host_local.hpp, through host_dedicated.hpp's word); the window's listen server stays out.
    if (step.map && at.adapter->game->module_rules) {
      con.insert("hostdedicated " + step.map->name + take_asked(listen.opt) + "\n");
      listen.pending_map.clear();
      step.map.reset();
    }
    if (step.map) {
      for (size_t at_line = 0; at_line < step.said.size();) {  // a line each
        const size_t end = std::min(step.said.find('\n', at_line), step.said.size());
        con.print(step.said.substr(at_line, end - at_line));
        at_line = end + 1;
      }
      GE_ZONE("load.start_map");  // the server on the new map (its bots' navigation too)
      // The window's sv_cheats is its own server's (Quake II's `cheats`): taken at each map.
      listen_cheats(listen, con.cvars().cheats());
      if (const auto* n = con.cvars().find("name"); n != nullptr && !n->value.empty())
        listen.opt.player = n->value;  // as he is called now, not when the window opened
      if (!start_map(listen, *at.content, std::move(step.map), error)) {
        out::error("shooters_edge: the map change failed: " + error +
                   "; see docs/shooters-edge.md § Playing it");
        return 2;
      }
      current = false;  // the server plays the new map; its world is made next
      load_world(l, *at.files, *listen.map, *at.picture, listen.server->models, *at.adapter, now_s,
                 listen.server->vwep);
    }
    if (step.world) {
      l.warming = std::move(step.world);
      l.warmed = 0;
      if (!measured) break;  // warmed from the next frame
    }
    // Warmed up offscreen until every cube near the player's eyes is in (a measured run shows it at
    // once: its first frame draws them all, as a map's first frame does).
    GE_ZONE("load.warm");
    if (l.warming && (measured || warm_world(*at.device, *l.warming, at.view(), kWarmCubes,
                                             ++l.warmed >= kMostWarmFrames))) {
      fresh = fresh || !current;
      const std::chrono::duration<double> took = std::chrono::steady_clock::now() - l.began;
      out::status("shooters_edge: " + listen.map->name + " drawn " +
                  ge::core::num::to_fixed(took.count(), 2) + " s after it was asked for");
      show_world(world, std::move(l.warming), current, *at.picture);
      resize_world(*at.device, *world, at.width, at.height);  // the window's size as it warmed
      current = true;
      l.shown = std::move(l.what);
      l.what.clear();
    }
    if (!measured) break;  // one step a frame; a measured run waits them all out
  }
  // The level's model list grown after its world was read: the new models read and drawn, the
  // world kept (a classic client loads the one model where it arrives).
  if (world && current && !busy(l) && listen.server != nullptr &&
      listen.server->models.size() > world_listed_models(*world) &&
      listen.server->models.size() != l.models_tried) {
    l.models_tried = listen.server->models.size();
    GE_ZONE("load.models_grown");
    std::string error;
    const ModelLoad load{listen.server->models, {}, listen.server->vwep};
    if (!remake_world_models(*at.device, *world, *at.files, load, error, *at.adapter) &&
        !error.empty())
      con.print("map: " + error);
  }
  return 0;
}

void cancel_load(MapLoad& l) {
  if (l.map.valid()) l.map.wait();
  l.map = {};
  if (l.world.valid()) l.world.wait();
  l.world = {};
  for (std::future<WorldReadDone>& f : l.dropped) f.wait();
  l.dropped.clear();
  l.compiling.reset();
  l.warming.reset();
  l.what.clear();
}

void draw_loading(ge::ui::DrawList& dl, const MapLoad& load, const Listen& l,
                  const shooters_edge::menu::ClassicArt& art, int w, int h, double now_s,
                  const GameScreens* screens) {
  if (!busy(load)) return;
  if (screens != nullptr) draw_level_picture(dl, load, *screens, w, h);
  if (l.campaign_host && !load.plaque_gone && art.find("loading") != nullptr) {
    shooters_edge::menu::draw_plaque(dl, art, w, h, "loading");
    return;
  }
  const ge::hud::Style style = shooters_edge::hud::hud_style();
  ge::hud::draw_spinner(dl, ge::hud::frame_for(w, h, style), style, now_s, load_caption(load),
                        now_s - load.since_s);
}

bool draw_level_picture(ge::ui::DrawList& dl, const MapLoad& load, const GameScreens& screens,
                        int w, int h) {
  return new_level_loading(load) && draw_screens_loading(screens, dl, load.game, load.what, w, h);
}

void draw_title_loading(ge::ui::DrawList& dl, const MapLoad& load, const GameScreens& screens,
                        std::string_view caption, double for_s, double now_s, int w, int h,
                        const JoinGreeting* told) {
  if (!draw_level_picture(dl, load, screens, w, h) && told != nullptr)
    draw_greeting_page(dl, *told, w, h);
  if (caption.empty()) return;
  const ge::hud::Style style = shooters_edge::hud::hud_style();
  ge::hud::draw_spinner(dl, ge::hud::frame_for(w, h, style), style, now_s, caption, for_s);
}

bool draw_title_page(ge::ui::DrawList& dl, const MapLoad& load, const GameScreens& screens,
                     std::string_view caption, double for_s, double now_s, int w, int h,
                     const JoinGreeting* told, LoadingScreen& page) {
  if (page.up || (told == nullptr && !draw_level_picture(dl, load, screens, w, h))) {
    // The first one of all waits for its plate: a moment, once.
    draw_loading_screen(dl, page, w, h, page.up);
    return true;
  }
  draw_title_loading(dl, load, screens, caption, for_s, now_s, w, h, told);
  return false;
}

}  // namespace shooters_edge::client

namespace shooters_edge::client {

bool step_demo_world(MapLoad& l, const LoadWindow& at, bool wait, WorldDrawPtr& world) {
  while (busy(l)) {
    LoadStep step =
        step_load(l, *at.device, at.width, at.height, at.format, *at.picture, at.weapons, wait);
    if (step.failed != LoadFailed::none) {
      ge::core::output::error("shooters_edge: the world draw did not load: " + step.error +
                              "; see docs/rendering.md");
      return false;
    }
    if (step.world) {
      show_world(world, std::move(step.world), !new_level_loading(l), *at.picture);
      resize_world(*at.device, *world, at.width, at.height);  // the window's size as it was made
      l.shown = std::move(l.what);
      l.what.clear();
      return true;
    }
    if (!wait) break;  // a step a frame
  }
  // Nothing to draw until it comes (a new level): the loop shows no frame, so it waits a little
  // instead of spinning a core the read's thread wants.
  if (!world && busy(l)) std::this_thread::sleep_for(std::chrono::milliseconds(4));
  return true;
}

ModelLoad demo_models(const DemoState& s, MapLoad& load) {
  load.figures = demo_figures(s);
  return {s.models, {}, demo_vweps(s), load.figures};
}

bool figures_due(const WorldDraw* world, const MapLoad& load, const DemoState& s, bool behind) {
  if (world == nullptr || busy(load) || !world_wants_figures(*world)) return false;
  if (!figures_moment(load.figures, s, behind)) return false;
  return demo_figures(s) != load.figures;
}

bool figures_missing(const MapLoad& load, const DemoState& s) {
  const std::vector<std::string> named = demo_figures(s);
  return std::ranges::any_of(named, [&](const std::string& f) {
    return !f.empty() && std::ranges::find(load.figures, f) == load.figures.end();
  });
}

}  // namespace shooters_edge::client
