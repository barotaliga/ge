// Recordings played for a film (movie_reel.hpp).
//
// ge:summary MovieReel: a recording stood at a film's time and drawn and heard from its camera
// ge:keywords movie-reel film-cut open-recording seek-to-cut footage-camera film-sound
// ge:skill shooter replay render
// ge:test tests/shooters_edge_movie_footage_test.cpp
#include "shooters_edge/client/movie/movie_reel.hpp"
#include "core/output.hpp"
#include "shooters_edge/client/movie/film_guests.hpp"
#include "shooters_edge/client/movie/movie_hand.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <future>
#include <system_error>
#include <utility>

#include "bsp/map.hpp"
#include "bsp/trace.hpp"
#include "camera/first_person.hpp"
#include "shooters_edge/client/content/map_load.hpp"
#include "shooters_edge/client/demos/demo_fx.hpp"
#include "shooters_edge/client/demos/demo_players.hpp"
#include "shooters_edge/client/demos/demo_video.hpp"
#include "shooters_edge/client/demos/timedemo.hpp"
#include "shooters_edge/client/effects/world_fx.hpp"
#include "shooters_edge/client/figures/fallen_figures.hpp"
#include "shooters_edge/client/figures/moved_body.hpp"
#include "shooters_edge/client/listen/listen.hpp"
#include "shooters_edge/client/view/view.hpp"
#include "shooters_edge/client/world/world_draw.hpp"
#include "shooters_edge/livemap/level_above.hpp"
#include "shooters_edge/livemap/live_map.hpp"

namespace shooters_edge::client {

namespace gm = ge::movie;

namespace {

constexpr double kHandLens = 75;  // degrees
constexpr double kDegrees = 180 / 3.14159265358979323846;
constexpr double kDeadWarmS = 20;        // and the dead from their deaths, when no longer ago
constexpr size_t kMostBodySounds = 8;    // heard of them in a picture
constexpr float kWallGap = 8;            // units a camera keeps from the wall it stops at
constexpr double kSetAtS = 1.2;          // the moment of a set's recording that stands
constexpr double kWarmStepS = 1.0 / 30;  // a cut's effects are run up to it in such steps
constexpr float kFeet = 24;              // a body's place over its feet, units
constexpr float kDrop = 512;             // it is let down no further than this

const std::string kPages = "pages";  // the open recording the film's pages are drawn from

std::string set_name(const std::string& map) { return "set:" + map; }

// A place on the engine's axes as the map has it, units.
sh::Vec3f map_place(const ge::core::Vec3& p) {
  return {static_cast<float>(p.x), static_cast<float>(p.z), static_cast<float>(p.y)};
}

// The screen's own tints and shakes of whoever recorded it: a film's camera has none of them.
void nobodys_eyes(FxFrame& fx) {
  for (int k = 0; k < 4; k++) fx.blend[k] = fx.blend_dry[k] = fx.apart[k] = fx.damage[k] = 0;
  fx.screen = fx.screen_dry = {};
  fx.rules_blend = false;
  fx.arrival_s = fx.held_built_s = -1;
  fx.own_powers = 0;
}

// What the dead fall on: the level's clip hull or its brushes.
FallenWorld fallen_level(const LoadedMap& map, std::unique_ptr<ge::bsp::BrushTracer>& brushes) {
  FallenWorld w;
  if (!map.bsp.world.models.empty() && map.bsp.world.models[0].hulls[0].nodes != nullptr) {
    w.hull = &map.bsp.world.models[0].hulls[0];
  } else if (!map.bsp.map.models.empty()) {
    if (brushes == nullptr) brushes = std::make_unique<ge::bsp::BrushTracer>(map.bsp.map);
    w.brushes = brushes.get();
  }
  return w;
}

}  // namespace

// What stops a film's figures and cameras: walls and floors, and the panes and clips the
// families of brushes hold beside them (their contents' first two bits).
constexpr int32_t kStops = 3;

struct Reach {
  bool inside = false;  // it starts in a solid
  float share = 1;      // how far it gets
};

// A recording or a set stood at a moment.
struct MovieReel::Stood {
  Open* o = nullptr;
  double at_s = 0;  // its own time
  int slot = -1;    // whose eyes
  bool jumped = false;
  double since_s = -1, new_from = -1;  // what began after these is new
  const DemoState* read = nullptr;     // the frame it is drawn towards
  const DemoState* seen = nullptr;     // as drawn
};

struct MovieReel::Open {
  std::string file;
  Timedemo t;
  DemoFolder program;                // the packs of the program that made it
  const SearchPath* from = nullptr;  // those, or the window's
  std::string map_name;
  std::unique_ptr<LoadedMap> map;
  std::unique_ptr<ge::bsp::BrushTracer> brushes;  // over `map`, when it has no clip hulls
  WorldDrawPtr world;
  size_t models = 0;  // the model list's length the world was made with
  uint32_t width = 0, height = 0;
  wgpu::TextureFormat format = wgpu::TextureFormat::Undefined;
  MapLoad made;
  FxState fx_state;
  DemoFx demo_fx;
  FxFrame fx;
  ge::particles::Book book;
  uint32_t jumps = 0;
  double shown_s = -1;  // the recording's time drawn last (-1: none)
  uint64_t frame = 0;
  bool ended = false;
  bool ahead = false;         // it is being loaded for a scene to come
  bool ahead_failed = false;  // the scene itself says why
  int warmed = 0;             // the pictures drawn unseen of its world
  // A staged scene's: the game's, its dead left as the film has them (no ragdoll takes them over);
  // a page's with nothing of the map drawn.
  ge::classic::look::Picture staged_look;
  std::unique_ptr<MovieSet> set;  // a level the film puts its own figures on
  MovieHand hand;                 // the weapon of whoever's eyes the camera is
  view::ViewSettings hand_look;
  ThingsTrace trace;
  int hand_of = -1;  // his slot, or the film's actor
  bool hand_read = false;
  DemoState outside;  // the match as nobody's eyes see it

  std::unique_ptr<DemoSounds> sounds;
  const ge::audio::Synth* heard_on = nullptr;
  int heard_level = -1;
  size_t heard_statics = 0;
  double heard_s = -1;
  // Read on a thread for a scene to come; last, so it is waited for before the rest goes.
  std::future<bool> job;

  const DemoState& read() const { return t.demo.state; }
};

MovieReel::MovieReel(ReelGame game) : game_(std::move(game)) {}
MovieReel::~MovieReel() {
  open_.clear();
  std::error_code ec;
  for (const std::string& f : made_) std::filesystem::remove(f, ec);
}

const SearchPath& MovieReel::files() {
  if (!std::exchange(mounted_, true)) {
    for (const KnownGame& g : game_.installed ? game_.installed() : std::vector<KnownGame>{})
      if (g.id != game_.id && lends_cast(client_module(g.id))) guests_.push_back(g);
    if (!guests_.empty() && game_.mixed != nullptr) {
      remix_.files = *game_.mixed;
    } else if (!guests_.empty()) {
      RemixState all;
      all.on = true;
      all.other = guests_.front().id, all.other_basedir = guests_.front().basedir;
      all.more.assign(guests_.begin() + 1, guests_.end());
      std::string why;
      if (!open_remix(remix_, all, game_.id, game_.basedir, game_.folder, why,
                      game_.files->multiplayer)) {
        ge::core::output::status("film: the other games' people stay out: " + why);
        remix_ = {};
        guests_.clear();
      }
    }
  }
  return guests_.empty() ? *game_.files : remix_.files;
}

const std::vector<KnownGame>& MovieReel::guests() {
  files();
  return guests_;
}

const ReadCast& MovieReel::cast() {
  if (std::exchange(cast_read_, true)) return cast_;
  read_cast(game_.module, *game_.adapter, *game_.files, cast_);
  for (const KnownGame& g : guests()) add_guest_cast(*client_module(g.id), files(), cast_);
  return cast_;
}

// `map` recorded with nobody in it, known as `name`.
bool MovieReel::record(const std::string& name, const std::string& map, std::string& error) {
  if (known(name) != nullptr) return true;
  std::error_code ec;
  const std::string file = (std::filesystem::temp_directory_path(ec) /
                            ("se-set-" + std::to_string(reinterpret_cast<uintptr_t>(this)) + "-" +
                             std::to_string(made_.size()) + ".ged"))
                               .string();
  if (game_.record_set == nullptr) {
    std::vector<uint8_t> store;
    const auto bytes = find_file(*game_.files, set_file(map), store);
    std::ofstream f(file, std::ios::binary);
    f.write(reinterpret_cast<const char*>(bytes.data()),
            static_cast<std::streamsize>(bytes.size()));
    if (bytes.empty() || !f) {
      error = "the level " + map + " did not come with the film";
      return false;
    }
  } else if (!game_.record_set(game_.id, game_.basedir, game_.folder, map, file, error)) {
    return false;
  }
  made_.push_back(file);
  auto k = std::make_unique<Known>();
  k->name = name, k->path = file;
  k->footage.map = map;
  known_.push_back(std::move(k));
  return true;
}

// The studio, opened: the game as it is on a map of its own (the film's, a recording's, any), and
// none of that map.
bool MovieReel::page(const gm::Plan& plan, std::string& error) {
  cast();
  std::string map = plan.script.map;
  if (map.empty() && !plan.footage.empty()) map = plan.footage.front().map;
  if (map.empty())
    if (const std::vector<std::string> all = game_.adapter->list_maps(*game_.adapter, *game_.files);
        !all.empty())
      map = all.front();
  if (known(kPages) == nullptr) {
    const Known* const same = known(set_name(map));
    if (same != nullptr) {
      auto k = std::make_unique<Known>();
      k->name = kPages, k->path = same->path, k->footage.map = map;
      known_.push_back(std::move(k));
    } else if (!record(kPages, map, error)) {
      return false;
    }
  }
  Open* const o = open(kPages, error);
  if (o == nullptr) return false;
  if (o->set != nullptr) return true;
  bool jumped = false;
  if (!read_to(*o, kSetAtS, -1, jumped, error)) return false;
  o->map = page_map(o->map->bsp.map.family, o->map_name, error);
  if (o->map == nullptr) return false;
  o->demo_fx = {};
  o->shown_s = -1;
  o->fx_state.on.ragdolls = false;
  o->set = std::make_unique<MovieSet>(cast(), o->read(), game_.adapter->pitch_down);
  if (spans_ == nullptr) spans_ = std::make_unique<ModelSpans>(files(), *game_.adapter);
  o->set->bare([this](const gm::ActorLine& who) {
    return -spans_->of(cast_, who.figure, who.model).low * static_cast<float>(who.scale);
  });
  return true;
}

double MovieReel::tall(std::string_view figure, std::string_view model) {
  if (spans_ == nullptr) spans_ = std::make_unique<ModelSpans>(files(), *game_.adapter);
  return static_cast<double>(spans_->of(cast(), std::string(figure), std::string(model)).tall());
}

bool MovieReel::set(const std::string& map, std::string& error) {
  const std::string name = own_ = set_name(map);
  cast();
  if (!record(name, map, error)) return false;
  Open* const o = open(name, error);
  if (o == nullptr) return false;
  if (o->set != nullptr) return true;
  bool jumped = false;
  if (!read_to(*o, kSetAtS, -1, jumped, error)) return false;
  o->demo_fx = {};
  o->shown_s = -1;
  o->fx_state.on.ragdolls = false;
  o->set = std::make_unique<MovieSet>(cast(), o->read(), game_.adapter->pitch_down);
  return true;
}

const MovieReel::Known* MovieReel::known(const std::string& name) const {
  for (const std::unique_ptr<Known>& k : known_)
    if (k->name == name) return k.get();
  return nullptr;
}

bool MovieReel::footage(const std::string& name, const std::string& path, gm::Footage& footage,
                        std::string& error) {
  if (const Known* k = known(name); k != nullptr && k->path == path) {
    footage = k->footage;
    return true;
  }
  auto k = std::make_unique<Known>();
  k->name = name, k->path = path;
  if (!read_footage(game_, path, k->footage, k->slots, error)) return false;
  footage = k->footage;
  // Another film's of the same name: the one open is not this one.
  std::erase_if(known_, [&](const std::unique_ptr<Known>& o) { return o->name == name; });
  for (const std::unique_ptr<Open>& o : open_)
    if (o->file == name) let_go(*o);
  std::erase_if(open_, [&](const std::unique_ptr<Open>& o) { return o->file == name; });
  known_.push_back(std::move(k));
  return true;
}

// The recording at `path` opened into `o`. Nothing of the reel's own is touched: it runs on a
// thread for one to come.
bool MovieReel::start(Open& o, const std::string& path, std::string& error) const {
  if (!timedemo_start(*game_.files, path, o.t, error, *game_.adapter)) return false;
  std::vector<std::string> said;
  o.from = &demo_program(o.program, game_.basedir, game_.folder, o.t.demo, *game_.files, said);
  // The film's own levels hold its guests too; `files()` was asked before there was one.
  if (o.from == game_.files && mounted_ && !guests_.empty() &&
      std::ranges::find(made_, path) != made_.end())
    o.from = &remix_.files;
  o.t.demo.named_effects = o.t.start.named_effects = true;
  o.t.smooth = o.t.lerp.curve = true;
  o.t.hear = true;
  o.t.snap_every_s = kReelSnapS;
  o.fx_state.on = fx_switches(*game_.picture);
  read_fx_palette(*o.from, o.fx_state.palette);
  std::vector<std::string> faults;
  load_effects(*o.from, o.book, faults);
  o.fx_state.book = &o.book;
  return true;
}

MovieReel::Open* MovieReel::open(const std::string& name, std::string& error) {
  const auto it = std::find_if(open_.begin(), open_.end(),
                               [&](const std::unique_ptr<Open>& o) { return o->file == name; });
  if (it != open_.end()) {
    std::rotate(it, it + 1, open_.end());  // the one drawn last at the end
    Open& o = *open_.back();
    if (o.job.valid()) o.job.wait();
    if (const Known* k = known(name);
        o.from == nullptr && !start(o, k != nullptr ? k->path : name, error))
      return nullptr;
  } else {
    auto o = std::make_unique<Open>();
    o->file = name;
    const Known* k = known(name);
    if (!start(*o, k != nullptr ? k->path : name, error)) return nullptr;
    open_.push_back(std::move(o));
  }
  // The worlds of those drawn longest ago let go: each holds a map's textures.
  size_t kept = 0;
  for (size_t i = open_.size(); i-- > 0;)
    if (open_[i]->world != nullptr && i + 1 < open_.size() && !open_[i]->ahead &&
        open_[i]->file != kPages && ++kept >= kReelWorlds)
      open_[i]->world.reset();
  return open_.back().get();
}

bool MovieReel::read_to(Open& o, double at_s, int track, bool& jumped, std::string& error) {
  const auto level = [&]() -> bool {
    if (o.map != nullptr && o.map_name == o.read().map) return true;
    o.world.reset();
    o.map = load_named_map(*o.from, o.read().map, error);
    o.map_name = o.read().map;
    if (o.map == nullptr) {
      error = "the recording's map " + o.map_name + ": " + error;
      return false;
    }
    jumped = true;
    return true;
  };
  o.t.demo.track = o.t.start.track = track;
  jumped = o.shown_s < 0 || at_s < o.shown_s - 1e-9 || at_s > o.shown_s + kReelJumpS;
  if (jumped && (o.shown_s >= 0 || at_s > kReelLeadS)) {
    const TimedemoStep st = demo_seek(o.t, std::max(0.0, at_s - kReelLeadS), error);
    if (st == TimedemoStep::error) return false;
    o.ended = st == TimedemoStep::end;
  }
  if (jumped) o.demo_fx = {};
  while (!o.ended && (o.t.timeline.t < at_s || o.read().map.empty())) {
    const TimedemoStep st = timedemo_step(o.t, error);
    if (st == TimedemoStep::error) return false;
    if (st == TimedemoStep::end) {
      o.ended = true;
      break;
    }
    if (st == TimedemoStep::new_level && !level()) return false;
    demo_fx_frame(o.read(), o.demo_fx);
  }
  return level();
}

// The players whose faces and limbs the film moves.
void MovieReel::move_made(const gm::Moment& moment, const Known& k, DemoState& s) const {
  for (const gm::Made& m : moment.made) {
    if (static_cast<size_t>(m.player) >= k.slots.size()) continue;
    const int slot = k.slots[static_cast<size_t>(m.player)];
    const std::shared_ptr<const MovedBody> moved = moved_body(m.face, m.limbs);
    if (moved == nullptr) continue;
    if (cast_.cast.moved != nullptr) cast_.cast.moved(s, slot, moved);
    if (DemoEntity* const e = player_body(s, slot); e != nullptr && !e->dead && !e->gib)
      e->face.told = true, e->face.moved = moved;
  }
}

// The players whom the film turns, or whose recording does not say where they look.
void MovieReel::turn_faced(const gm::Moment& moment, const Known& k, DemoState& s) const {
  for (const gm::Faced& f : moment.faced) {
    if (static_cast<size_t>(f.player) >= k.slots.size()) continue;
    const int slot = k.slots[static_cast<size_t>(f.player)];
    const sh::Vec3f look = {static_cast<float>(-f.pitch * kDegrees),
                            static_cast<float>(90 - f.yaw * kDegrees), 0};
    if (face_player(s, slot, look) && cast_.cast.face != nullptr) cast_.cast.face(s, slot, look);
  }
}

bool MovieReel::bring_to(const gm::Plan& plan, const gm::Moment& moment, int eyes, Stood& at,
                         std::string& error) {
  const gm::Source& source = moment.source;
  if (moment.page != nullptr ? !page(plan, error)
                             : source.footage == nullptr && !set(plan.script.map, error))
    return false;
  Open* const o = open(moment.page != nullptr      ? kPages
                       : source.footage != nullptr ? source.footage->file
                                                   : set_name(plan.script.map),
                       error);
  if (o == nullptr) return false;
  settle(*o);
  at.o = o;
  MovieSet* const own = o->set.get();
  at.at_s = own != nullptr ? moment.world_s : source.at_s;
  if (const Known* k = known(o->file);
      k != nullptr && eyes >= 0 && static_cast<size_t>(eyes) < k->slots.size())
    at.slot = k->slots[static_cast<size_t>(eyes)];
  o->t.heard.clear();
  at.new_from = at.since_s = o->shown_s;
  if (own != nullptr) {
    at.jumped = o->shown_s < 0 || at.at_s < o->shown_s - 1e-9 || at.at_s > o->shown_s + kReelJumpS;
    if (at.jumped) {
      o->demo_fx = {};
      double from = at.at_s - kSetWarmS;
      // The dead are followed from their deaths on, for the blood they left.
      for (const gm::ActorMoment& a : moment.actors)
        if (a.dead != nullptr && a.dead->how != gm::Death::How::clip && a.dead_s < kDeadWarmS)
          from = std::min(from, at.at_s - a.dead_s - kWarmStepS);
      at.since_s = from > 0 ? from : -1;
    }
    own->prepare(plan);
    at.read = at.seen = &own->level();
    return true;
  }
  if (!read_to(*o, at.at_s, at.slot, at.jumped, error)) return false;
  at.read = &o->read();
  at.seen = &lerp_at(o->t.lerp, *at.read, o->t.time - std::max(0.0, o->t.timeline.t - at.at_s));
  const bool outside = at.slot < 0 && cast().cast.outside != nullptr;
  if (!outside && moment.faced.empty() && moment.made.empty()) return true;
  o->outside = *at.seen;
  if (outside) cast_.cast.outside(o->outside);
  turn_faced(moment, *known(o->file), o->outside);
  move_made(moment, *known(o->file), o->outside);
  at.seen = &o->outside;
  return true;
}

// The recording or set `name` made ready to be drawn from `at_s` on, a step of it; the one drawn
// last stays last. True once it is, or when it cannot be: the scene itself says why.
bool MovieReel::load_ahead(ge::gpu::Device& device, const gm::Plan& plan, const std::string& name,
                           double at_s, const ReelTarget& to) {
  const Known* const k = known(name);
  if (k == nullptr) return true;
  auto it = std::find_if(open_.begin(), open_.end(),
                         [&](const std::unique_ptr<Open>& o) { return o->file == name; });
  if (it == open_.end()) {
    it = open_.insert(open_.begin(), std::make_unique<Open>());
    (*it)->file = name;
  }
  Open& o = **it;
  if (o.ahead_failed || (o.world != nullptr && !o.ahead)) return true;
  const auto over = [&](bool failed) {
    o.ahead = false, o.ahead_failed = failed;
    return true;
  };
  constexpr auto kNow = std::chrono::seconds(0);
  if (!std::exchange(o.ahead, true)) {
    // Read as far as the scene on a thread: a match may be minutes in.
    if (o.set == nullptr)
      o.job = std::async(std::launch::async, [this, &o, path = k->path, at_s] {
        std::string error;
        bool jumped = false;
        if ((o.from == nullptr && !start(o, path, error)) || !read_to(o, at_s, -1, jumped, error))
          return false;
        o.shown_s = -1;
        if (!std::exchange(o.hand_read, true)) o.hand.open(*game_.adapter, *o.from);
        return true;
      });
    return false;
  }
  if (o.job.valid()) {
    if (o.job.wait_for(kNow) != std::future_status::ready) return false;
    if (!o.job.get()) return over(true);
  }
  if (o.world != nullptr) {
    if (!world_settled(*o.world)) return false;
    settle_world(*o.world);
    if (!warm_world(device, *o.world, first_view(o), kWarmCubes, ++o.warmed >= kMostWarmFrames))
      return false;
    return over(false);
  }
  if (!busy(o.made)) {
    if (o.set != nullptr) {
      o.set->prepare(plan);
      if (!std::exchange(o.hand_read, true)) o.hand.open(*game_.adapter, *o.from);
    }
    const DemoState& s = o.set != nullptr ? o.set->level() : o.read();
    const ModelLoad models = demo_models(s, o.made);
    const std::vector<std::string> figures = o.made.figures;
    load_world(o.made, *o.from, *o.map, *game_.picture, models.names, *game_.adapter, 0,
               models.vweps, figures);
    o.models = s.models.size();
    return false;
  }
  LoadStep now = step_load(o.made, device, to.width, to.height, to.format, *game_.picture,
                           o.hand.models(), false);
  if (now.failed != LoadFailed::none) return over(true);
  if (now.world != nullptr) {
    o.world = std::move(now.world);
    o.width = to.width, o.height = to.height, o.format = to.format;
    o.warmed = 0;
  }
  return false;
}

// Where a world to come is drawn from unseen: somebody in the match, for the lights about them.
ge::render::FrameView MovieReel::first_view(const Open& o) {
  ge::render::FrameView view;
  view.fov_y = 1;
  const DemoState& s = o.read();
  const auto who = std::find_if(s.players.begin(), s.players.end(),
                                [](const DemoEntity& e) { return e.present; });
  if (who == s.players.end()) return view;
  view.eye[0] = static_cast<double>(who->origin.x * ge::bsp::kUnitM);
  view.eye[1] = static_cast<double>((who->origin.z + 22) * ge::bsp::kUnitM);
  view.eye[2] = static_cast<double>(who->origin.y * ge::bsp::kUnitM);
  return view;
}

// One wanted now that is still being loaded: its thread let finish, and its world read again.
void MovieReel::settle(Open& o) {
  // A recording it could not read says so when it is read.
  if (o.job.valid()) static_cast<void>(o.job.get());
  if (!std::exchange(o.ahead, false)) return;
  if (o.world != nullptr) return settle_world(*o.world);
  if (o.made.world.valid()) o.made.world.wait();
  o.made = {};
}

void MovieReel::read_again() {
  for (const std::unique_ptr<Open>& o : open_) {
    settle(*o);
    o->world.reset();
    o->ahead_failed = o->hand_read = false;
    let_go(*o);
  }
}

bool MovieReel::ready(ge::gpu::Device& device, const gm::Plan& plan, const gm::Moment& moment,
                      const ReelTarget& to) {
  bool there = true;
  if (moment.page == nullptr)
    there = moment.source.footage != nullptr
                ? load_ahead(device, plan, moment.source.footage->file, moment.source.at_s, to)
                : load_ahead(device, plan, own_, 0, to);
  // One thing at a time: what is wanted now first.
  if (!there) return false;
  if (moment.page != nullptr && !own_.empty() && moment.next.footage == nullptr)
    load_ahead(device, plan, own_, 0, to);
  if (moment.next.footage != nullptr)
    load_ahead(device, plan, moment.next.footage->file, moment.next.at_s, to);
  return true;
}

bool MovieReel::things(const gm::Plan& plan, const gm::Moment& moment, int eyes,
                       std::vector<gm::Drawn>& out, std::string& error) {
  out.clear();
  Stood at;
  if (!bring_to(plan, moment, eyes, at, error)) return false;
  Open& o = *at.o;
  if (at.jumped) o.trace.cut();
  if (o.set != nullptr) {
    std::vector<DemoSound> unheard;
    at.read = at.seen = &o.set->frame(
        plan, moment, at.since_s, moment.eyes,
        [this](const ge::core::Vec3& a, const ge::core::Vec3& b) { return clear(a, b, nullptr); },
        unheard);
  }
  o.trace.take(*at.seen, *at.read, at.at_s, at.slot, cast().cast, *game_.adapter, *o.from, out);
  DemoFx staged;
  if (o.set != nullptr)
    demo_fx_frame(*at.seen, staged);
  else
    demo_missiles_at(*at.seen, o.demo_fx);
  std::vector<ThingsTrace::Flying> flying;
  for (const Missile& m : o.set != nullptr ? staged.missiles : o.demo_fx.missiles)
    flying.push_back({.entity = m.entity, .at = m.origin});
  o.trace.tails(flying, out);
  o.shown_s = at.at_s;
  return true;
}

bool MovieReel::draw(ge::gpu::Device& device, const gm::Plan& plan, const gm::Moment& moment,
                     int eyes, const ge::ui::DrawList& overlay, const ReelTarget& target,
                     std::string& error) {
  Stood at;
  if (!bring_to(plan, moment, eyes, at, error)) return false;
  Open* const o = at.o;
  MovieSet* const own = o->set.get();
  const double at_s = at.at_s;
  const int slot = at.slot;
  const bool jumped = at.jumped;
  double since_s = at.since_s;  // what began after it is new in this picture
  const double new_from = at.new_from;
  const auto clearly = [this](const ge::core::Vec3& a, const ge::core::Vec3& b) {
    return clear(a, b, nullptr);
  };
  const DemoState& read = *at.read;
  const DemoState& s = *at.seen;

  // A page: drawn larger with no map, then laid over its colour or picture.
  const bool paged = moment.page != nullptr;
  if (o->set != nullptr) {
    o->staged_look = *game_.picture;
    o->staged_look.ce.ragdolls = false;
    if (paged) o->staged_look.q3fx.draw_world = false;
  }
  const ge::classic::look::Picture& look = o->set != nullptr ? o->staged_look : *game_.picture;
  const ge::gpu::Target* const drawn =
      paged ? &sheet_.drawn(device, target.width, target.height, target.format) : nullptr;
  ReelTarget to = target;
  if (drawn != nullptr) to.view = drawn->view, to.width = drawn->width, to.height = drawn->height;

  if (o->world == nullptr || s.models.size() != o->models || o->format != to.format ||
      (own != nullptr && figures_missing(o->made, read)) ||
      figures_due(o->world.get(), o->made, read, true)) {
    o->world.reset();
    if (!std::exchange(o->hand_read, true)) o->hand.open(*game_.adapter, *o->from);
    o->world =
        create_world_draw(device, *o->from, *o->map, to.width, to.height, to.format, look,
                          o->hand.models(), error, demo_models(read, o->made), *game_.adapter);
    if (o->world == nullptr) return false;
    o->models = s.models.size();
    o->width = to.width, o->height = to.height, o->format = to.format;
  }
  if (o->width != to.width || o->height != to.height) {
    resize_world(device, *o->world, to.width, to.height);
    o->width = to.width, o->height = to.height;
  }

  ge::render::FrameView view;
  const double unit = static_cast<double>(ge::bsp::kUnitM);
  view.eye[0] = moment.pose.eye.x * unit;
  view.eye[1] = moment.pose.eye.y * unit;
  view.eye[2] = moment.pose.eye.z * unit;
  view.heading = moment.pose.yaw;
  view.pitch = moment.pose.pitch;
  view.roll = moment.pose.roll;
  view.fov_y = moment.pose.fov_y;
  view.time_s = at_s;
  view.frame = o->frame++;

  o->demo_fx.draw_own = slot < 0;
  if (jumped) {
    demo_fx_jump(++o->jumps, read, o->demo_fx, o->fx_state, o->fx);
    // Back to before it was spilt: the walls are clean again (what came since is pressed anew).
    for (ge::detail::Decal& d : o->fx_state.marks.decals)
      if (d.born_s > std::min(since_s, at_s)) d.live = false;
  }
  o->demo_fx.draw_own = slot < 0;
  o->fx_state.models = &world_models(*o->world);
  // In a scene of the film's own only those it says are dead fall, as it says.
  o->fx.told_deaths = own != nullptr;
  if (own != nullptr) own->bodies(game_.picture->ce.ragdolls);
  thread_local FxScene scene;
  const auto step = [&](const DemoState& now, double t, double dt) {
    demo_fx_scene(now, o->demo_fx, o->map.get(), view, scene);
    // Who appears in a film's own scene is there at once: a teleport is asked for by name.
    if (own != nullptr) scene.bodies.clear();
    if (own != nullptr)  // before the effects, which hear them fall and bleed where they tear
      fall_told(*o->world, scene.models, fallen_level(*o->map, o->brushes), t);
    step_fx(scene, o->fx_state, t, dt, o->fx);
    demo_frame_things(now, o->fx);
  };
  // A held weapon drawn with the game's own scene hangs as in a picture this wide of the usual
  // shape: a film's wide ones would leave it under the edge.
  o->hand_look = *game_.hand;
  if (o->hand.models().empty() && o->hand_look.fov_deg <= 0) o->hand_look.fov_deg = kHandLens;
  o->fx_state.held = own != nullptr ? (moment.eyes >= 0 ? &o->hand_look : nullptr)
                                    : (slot >= 0 ? &o->hand_look : nullptr);
  double dt = jumped || o->shown_s < 0 ? 0.0 : at_s - o->shown_s;
  if (own != nullptr) {
    // A cut into the middle of a blast: the effects run up to it, unseen and unheard.
    std::vector<DemoSound> unheard;
    for (double t = std::max(0.0, since_s + kWarmStepS); jumped && t < at_s - 1e-9;
         t += kWarmStepS) {
      const DemoState& then = own->frame(plan, gm::moment_at(plan, plan.clock.film(t)), since_s,
                                         moment.eyes, clearly, unheard);
      demo_fx_frame(then, o->demo_fx);
      step(then, t, since_s < 0 ? 0 : t - since_s);
      dt = at_s - t;
      since_s = t;
    }
    const DemoState& now =
        own->frame(plan, moment, since_s, moment.eyes, clearly, o->t.heard.started);
    demo_fx_frame(now, o->demo_fx);
    step(now, at_s, dt);
    // Nothing of the game's is heard from here in a film but its bodies.
    hear_fx(o->fx, o->t.heard.started, o->t.heard.started.size() + kMostBodySounds);
  } else {
    demo_missiles_at(s, o->demo_fx);
    step(s, at_s, dt);
  }
  const int through = own != nullptr ? moment.eyes : slot;
  if (jumped || through != o->hand_of) o->hand.cut();
  o->hand_of = through;
  const view::HandFrame* hand = nullptr;
  if (through >= 0 && own != nullptr)
    hand = o->hand.staged(plan, moment, through, cast_.cast, read.format == DemoFormat::q2,
                          new_from, *game_.hand, view, at_s, jumped ? 0 : dt, o->fx_state, o->fx);
  else if (through >= 0)
    hand = o->hand.recorded(s, *game_.hand, view, at_s, dt, o->fx_state, o->fx);
  if (slot < 0) nobodys_eyes(o->fx);
  o->shown_s = at_s;
  // The lens: what stands before and behind its focus blurred (0: everything sharp).
  o->fx.lens = {.strength = moment.blur, .focus_m = moment.lens.focus * unit};
  // A game that lays its own dead (Quake III Arena) gives the window no level to fall on; another
  // game's people in its film fall on this one.
  if (own != nullptr && o->fx.hull == nullptr && o->fx.brushes == nullptr) {
    const FallenWorld level = fallen_level(*o->map, o->brushes);
    o->fx.hull = level.hull, o->fx.brushes = level.brushes;
  }
  if (!paged) {
    draw_world(device, *o->world, view, o->fx, hand, dt, overlay, to.view);
    return true;
  }
  WindowFrameGen* const between = world_frame_gen();  // no pictures are made between a page's
  set_world_frame_gen(nullptr);
  ge::ui::DrawList under, none;
  under.begin(static_cast<int>(target.width), static_cast<int>(target.height));
  none.begin(static_cast<int>(to.width), static_cast<int>(to.height));
  draw_page(*moment.page, target.page, moment.picture, under);
  draw_world(device, *o->world, view, o->fx, hand, dt, none, to.view);
  set_world_frame_gen(between);
  return sheet_.lay(device, world_depth(*o->world), under, overlay, target.view, error);
}

void MovieReel::sound(const gm::Moment& moment, ge::audio::Synth& synth, bool live) {
  retired_.prune();
  if (open_.empty()) return;
  if (moment.page != nullptr && moment.actors.empty()) {  // nothing of the game is there
    for (const std::unique_ptr<Open>& o : open_) let_go(*o);
    return;
  }
  Open& o = *open_.back();
  const gm::Footage* const footage = moment.source.footage;
  if (o.map == nullptr || (footage != nullptr ? o.file != footage->file : o.set == nullptr) ||
      (moment.page != nullptr) != (o.file == kPages))
    return;
  const double at = footage != nullptr ? moment.source.at_s : moment.t;
  // A saved film's synth goes with its save: those of the save before are let go without a word.
  if (!live && saving_ != &synth) {
    saved_.clear();
    for (const std::unique_ptr<Open>& other : open_)
      if (other->sounds != nullptr && other->heard_on == saving_) other->sounds.reset();
    saving_ = &synth;
  }
  // Another recording's sounds stop where the film cuts away from it.
  for (const std::unique_ptr<Open>& other : open_)
    if (other.get() != &o) let_go(*other);
  // A film saved is another synth, or one begun again (the time went back) at the same place.
  if (o.heard_on != &synth || (!live && at < o.heard_s - 1e-9)) let_go(o);
  if (o.sounds == nullptr) {
    o.sounds = std::make_unique<DemoSounds>(synth, *o.from, kDemoVolume, ge::audio::kBusEffects,
                                            *game_.adapter);
    o.sounds->drawn_from(game_.adapter->drawn);
    o.sounds->enhance_from(&game_.picture->ce.sounds);
    o.heard_on = &synth;
    o.heard_level = -1;
    o.heard_s = -1;
  }
  DemoState& s = o.set != nullptr ? o.set->shown() : o.t.demo.state;
  if (o.heard_level != s.levels || o.heard_statics != s.statics.size()) {
    o.sounds->level(s, &o.map->bsp.map);
    o.heard_level = s.levels, o.heard_statics = s.statics.size();
  }
  // Heard where the camera is, by nobody in the match.
  const sh::Vec3f eye = std::exchange(s.eye, map_place(moment.pose.eye));
  const sh::Vec3f angles =
      std::exchange(s.angles, sh::Vec3f{static_cast<float>(-moment.pose.pitch * kDegrees),
                                        static_cast<float>(90 - moment.pose.yaw * kDegrees), 0});
  const double dt = o.heard_s < 0 ? 0 : std::clamp(at - o.heard_s, 0.0, kMostPlayStep);
  o.sounds->frame(s, o.t.heard.started, o.t.heard.stopped, -1, static_cast<float>(dt));
  s.eye = eye, s.angles = angles;
  o.t.heard.clear();
  o.heard_s = at;
}

// A line through the level, by the clip hulls it has or else by its brushes.
static Reach reach(const LoadedMap& map, std::unique_ptr<ge::bsp::BrushTracer>& brushes,
                   const sh::Vec3f& a, const sh::Vec3f& b) {
  if (!map.spec.models.empty()) {
    const sh::Hull& hull = map.spec.models[0].hulls[0];
    if (hull.nodes == nullptr || hull.planes == nullptr) return {};
    const sh::HullTrace tr = sh::trace_hull(hull, a, b);
    return {tr.startsolid, tr.fraction};
  }
  const ge::bsp::Map& level = map.bsp.map;
  if (level.models.empty()) return {};
  if (brushes == nullptr) brushes = std::make_unique<ge::bsp::BrushTracer>(level);
  const float from[3] = {a.x, a.y, a.z}, to[3] = {b.x, b.y, b.z}, none[3] = {};
  const ge::bsp::Trace tr = brushes->trace(from, to, none, none, kStops);
  return {tr.start_solid, tr.fraction};
}

// The recording or the set whose walls are asked about, its map read; the one drawn last stays
// last. Null when it has none.
MovieReel::Open* MovieReel::walls(const gm::Footage* footage) {
  const std::string& name = footage != nullptr ? footage->file : own_;
  if (name.empty()) return nullptr;
  for (const std::unique_ptr<Open>& o : open_)
    if (o->file == name) {
      if (o->job.valid()) o->job.wait();
      if (o->map != nullptr) return o.get();
    }
  const bool alone = open_.empty();
  std::string error;
  Open* const o = open(name, error);
  if (o == nullptr) return nullptr;
  bool jumped = false;
  const bool read = o->map != nullptr || read_to(*o, 0, -1, jumped, error);
  if (!alone) std::rotate(open_.begin(), open_.end() - 1, open_.end());
  return read ? o : nullptr;
}

double MovieReel::clear(const ge::core::Vec3& from, const ge::core::Vec3& to,
                        const gm::Footage* footage) {
  Open* const in = walls(footage);
  if (in == nullptr) return 1;
  Open& o = *in;
  const sh::Vec3f a = map_place(from), b = map_place(to);
  const Reach tr = reach(*o.map, o.brushes, a, b);
  if (tr.inside || tr.share >= 1) return 1;
  const float dx = b.x - a.x, dy = b.y - a.y, dz = b.z - a.z;
  const float length = std::sqrt(dx * dx + dy * dy + dz * dz);
  return std::max(0.0, static_cast<double>(tr.share - kWallGap / std::max(length, kWallGap)));
}

bool MovieReel::above(const gm::MapAsk& ask, ge::overview::Picture& out) {
  Open* const in = walls(ask.footage);
  if (in == nullptr || in->map->file.empty()) return false;
  const DemoState& s = in->read();
  const SearchPath& files = in->from != nullptr ? *in->from : *game_.files;
  std::vector<uint8_t> store;
  std::string error;
  return livemap::level_above(
      in->map->file, in->map->name, livemap::recording_palette(files, s, store), ask.lo, ask.hi,
      ask.px, out, &error, &files,
      s.module != nullptr ? ge::classic::content::find_profile(s.module->id) : nullptr);
}

ge::core::Vec3 MovieReel::stand(const ge::core::Vec3& at) {
  Open* const in = walls(nullptr);
  if (in == nullptr) return at;
  Open& o = *in;
  // Let down from a little over the place: a mark on the floor itself, or just under it, counts.
  for (const float lift : {kFeet, 2 * kFeet, 1.0f, 0.0f}) {
    sh::Vec3f from = map_place(at);
    from.z += lift;
    const Reach tr = reach(*o.map, o.brushes, from, {from.x, from.y, from.z - kDrop});
    if (tr.inside || tr.share >= 1) continue;
    return {at.x, static_cast<double>(from.z - kDrop * tr.share + kFeet), at.z};
  }
  return at;
}

// Its sounds stopped, and kept while their synth may still read them.
void MovieReel::let_go(Open& o) {
  if (o.sounds == nullptr) return;
  if (o.heard_on != saving_) return retired_.retire(std::move(o.sounds));
  o.sounds->silence();
  saved_.push_back(std::move(o.sounds));
}

void MovieReel::silence() {
  // A save that has ended took its synth with it: its sounds are freed and nothing told to them.
  for (const std::unique_ptr<Open>& o : open_)
    if (o->sounds != nullptr && o->heard_on == saving_) o->sounds.reset();
  saved_.clear();
  saving_ = nullptr;
  for (const std::unique_ptr<Open>& o : open_) let_go(*o);
  retired_.prune();
}

}  // namespace shooters_edge::client
