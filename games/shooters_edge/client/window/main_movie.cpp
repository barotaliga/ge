// FILMS IN THE WINDOW (docs/movies.md; movie/deck.hpp has the commands): what the film deck asks of
// the game. A film's recordings are the reel's (client/movie/movie_reel.hpp); here they are found
// beside the film or among the game's own, and its picture is put in the window or in a video.
//
// ge:summary The window's answers to the film deck: may a film play, its recordings, its pictures
// ge:keywords window_films main_movie movie_play movie_save film machinima window-films films_frame
// ge:skill shooter replay
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <memory>
#include <string>
#include <system_error>
#include <utility>
#include <vector>

#include "gpu/target.hpp"
#include "movie/deck.hpp"
#include "movie/look.hpp"
#include "movie/words.hpp"
#include "shooters_edge/client/demos/demo_video.hpp"
#include "shooters_edge/client/listen/host_local.hpp"
#include "shooters_edge/client/movie/movie_reel.hpp"
#include "shooters_edge/client/window/main_internal.hpp"

namespace shooters_edge::client::detail::main_window {
namespace {

namespace gm = ge::movie;
namespace fs = std::filesystem;

// A picture held up longer than this (a map being made ready) holds the film with it.
constexpr double kMostFrameS = 0.1;
constexpr double kSavingSaidS = 0.5;  // how far a video is, said this often while it is made

}  // namespace

struct WindowFilms {
  MainEarly& e;
  MainRun* const& stages;
  std::string opened = {};  // the game and folder the reel reads from
  std::unique_ptr<MovieReel> reel = {};
  std::vector<fs::path> unpacked = {};   // a pack's recordings, written out to be read
  ge::gpu::Target still = {};            // a saved picture's
  ge::gpu::Target kept = {};             // the window's last picture, for a dissolve
  ReelTarget window = {};                // the window's size and format, no view of it
  bool drew = false;                     // a picture of the film was made for a file in this frame
  std::optional<gm::Moment> shown = {};  // what the window holds
  bool watched = false;                  // this film was played in the window
  double said_s = 0;
  std::unique_ptr<gm::MovieDeck> deck = {};

  std::string refuses() const {
    if (e.remote.active && !local_is(local_server(), e.remote.server_name))
      return "Films can't be played on someone else's server. Leave it first.";
    if (e.remote.active && e.remote.rulesets != nullptr)
      if (const ge::console::Ruleset* const r = e.remote.rulesets->current();
          r != nullptr && r->name != "default")
        return "The ruleset " + std::string(r->name) +
               " doesn't allow films in a match. Leave the match first.";
    return "";
  }

  // The reel over the game open now; another game's, or its files opened again, is a new one.
  MovieReel& reel_now() {
    const std::string now =
        stages->args.profile + "\n" + stages->args.basedir + "\n" + stages->args.game;
    if (reel == nullptr || now != opened) {
      reel = std::make_unique<MovieReel>(ReelGame{
          .files = &e.files,
          .basedir = stages->args.basedir,
          .folder = stages->args.game,
          .id = stages->args.profile,
          .module = client_module(stages->args.profile),
          .adapter = &stages->adapter,
          .picture = &e.picture,
          .hand = &e.view_settings,
          .installed = known_games(stages->base, stages->args.profile, stages->args.basedir)});
      opened = now;
    }
    return *reel;
  }

  // Where the film's recording `file` is read from: beside the film, out of its pack, or the name
  // as the game finds its own.
  std::string recording(const gm::FilmFiles& files, const std::string& file) {
    if (!files.has(file)) return file;
    if (const fs::path p = files.path(file); !p.empty()) return fs::absolute(p).string();
    std::vector<uint8_t> bytes;
    std::error_code ec;
    const fs::path out = fs::temp_directory_path(ec) /
                         ("se-film-" + std::to_string(this_process()) + "-" +
                          std::to_string(unpacked.size()) + fs::path(file).extension().string());
    if (!files.read(file, bytes)) return file;
    std::ofstream f(out, std::ios::binary);
    f.write(reinterpret_cast<const char*>(bytes.data()),
            static_cast<std::streamsize>(bytes.size()));
    if (!f) return file;
    unpacked.push_back(out);
    return out.string();
  }

  // The maps of the film's own scenes and of its recordings, for a pack's checksums.
  std::vector<std::string> plays_on(const gm::Script& script, const gm::FilmFiles& files) {
    std::vector<std::string> maps;
    add_map(script.map, maps);
    if (stages == nullptr) return maps;
    std::string error;  // one that cannot be read is for the film's own check to tell
    for (const gm::DemoLine& d : script.demos)
      read_maps(reel_now().game(), recording(files, d.file), maps, error);
    return maps;
  }

  gm::MovieHost::Load stage(const gm::Script& script, const gm::FilmFiles& files, gm::Stage& s,
                            std::string& why) {
    if (stages == nullptr) return gm::MovieHost::Load::loading;
    MovieReel* const r = &reel_now();
    s.axes = gm::Axes::z_up;
    s.unit_m = static_cast<double>(ge::bsp::kUnitM);
    if (stages->adapter.game != nullptr) {
      const ge::classic::content::Profile& packs = profiles::content_of(*stages->adapter.game);
      s.maps = map_names(e.files, packs);
      s.models = files_below(e.files, packs.models.dir, packs.models.ext);
      s.sounds = files_below(e.files, packs.sounds.dir, packs.sounds.ext);
      for (const KnownGame& g : r->guests()) {  // the other games' models and sounds too
        const ge::classic::content::Profile* const p = ge::classic::content::find_profile(g.id);
        if (p == nullptr) continue;
        for (auto& [all, kind] : {std::pair{&s.models, &p->models}, {&s.sounds, &p->sounds}})
          for (std::string& f : files_below(r->files(), kind->dir, kind->ext))
            if (std::ranges::find(*all, f) == all->end()) all->push_back(std::move(f));
      }
    }
    std::vector<std::pair<std::string, std::string>> read_at;
    read_at.reserve(script.demos.size());
    for (const gm::DemoLine& d : script.demos)
      read_at.emplace_back(d.file, recording(files, d.file));
    s.footage = [r, at = std::move(read_at)](const std::string& file, gm::Footage& out,
                                             std::string& error) {
      const auto it =
          std::find_if(at.begin(), at.end(), [&](const auto& a) { return a.first == file; });
      return r->footage(file, it != at.end() ? it->second : file, out, error);
    };
    // Scenes of the film's own, on its map; and pages somebody stands on, which need no map.
    const bool own =
        std::any_of(script.scenes.begin(), script.scenes.end(),
                    [](const gm::SceneLines& scene) { return scene.demo.empty() && !scene.page; });
    const bool pages =
        !script.actors.empty() &&
        std::any_of(script.scenes.begin(), script.scenes.end(),
                    [](const gm::SceneLines& scene) { return scene.page.has_value(); });
    s.tall = [r](std::string_view figure, std::string_view model) {
      return r->tall(figure, model);
    };
    if (own || pages) {
      if (own && script.map.empty()) {
        why = "The film has scenes of its own but no map. Name one: map <map>.";
        return gm::MovieHost::Load::failed;
      }
      if (local_running(local_server())) {
        why =
            "A film with scenes of its own can't be made during a match of yours. Leave it first.";
        return gm::MovieHost::Load::failed;
      }
      stage_cast(r->cast(), s);
      if (s.figures.empty()) {
        why =
            "This game has no figures for a film's own scenes yet. Scenes from its demos can be "
            "filmed.";
        return gm::MovieHost::Load::failed;
      }
      if (own && !r->set(script.map, why)) return gm::MovieHost::Load::failed;
      if (own) s.stand = [r](const ge::core::Vec3& at) { return r->stand(at); };
    }
    s.clear = [r](const ge::core::Vec3& from, const ge::core::Vec3& to,
                  const gm::Footage* footage) { return r->clear(from, to, footage); };
    return gm::MovieHost::Load::ready;
  }

  // The footage's player whose eyes the shot is through; -1: a camera of the film's own.
  int eyes(const gm::Moment& m) const {
    const gm::Plan* plan = deck->plan();
    if (plan == nullptr || m.eyes < 0 || m.source.index < 0 ||
        static_cast<size_t>(m.eyes) >= plan->actors.size())
      return -1;
    const std::vector<int>& in = plan->actors[static_cast<size_t>(m.eyes)].in;
    return static_cast<size_t>(m.source.index) < in.size() ? in[static_cast<size_t>(m.source.index)]
                                                           : -1;
  }

  bool draw(const gm::Moment& m, ge::lab::Picture& out, std::string& error) {
    const auto w = static_cast<uint32_t>(out.width), h = static_cast<uint32_t>(out.height);
    if (still.width != w || still.height != h)
      still = ge::gpu::create_target(*stages->device, "film.picture", w, h);
    ge::ui::DrawList none;
    none.begin(out.width, out.height);
    if (!reel_now().draw(*stages->device, *deck->plan(), m, eyes(m), none,
                         {.view = still.view, .width = w, .height = h, .page = behind(m)}, error))
      return false;
    drew = true;
    out.rgba = ge::gpu::read_now(*stages->device, still).rgba;
    return true;
  }

  // The picture behind a page's figures; null: its colour alone.
  const ge::ui::Image* behind(const gm::Moment& m) const {
    if (m.page == nullptr || m.page->over->picture.empty()) return nullptr;
    return deck->art().picture(m.page->over->picture);
  }

  bool ready(const gm::Moment& m) {
    if (stages == nullptr || deck->plan() == nullptr || window.width == 0) return true;
    return reel_now().ready(*stages->device, *deck->plan(), m, window);
  }

  // The window's last picture, drawn again to be read back: the screen's own cannot be.
  bool keep(ge::ui::Image& out) {
    const bool readable = window.format == wgpu::TextureFormat::RGBA8Unorm ||
                          window.format == wgpu::TextureFormat::BGRA8Unorm;
    if (!shown || !readable || deck->plan() == nullptr) return false;
    if (kept.width != window.width || kept.height != window.height || kept.format != window.format)
      kept = ge::gpu::create_target(*stages->device, "film.kept", window.width, window.height,
                                    window.format);
    std::string error;
    if (!show(*shown,
              {.view = kept.view,
               .width = window.width,
               .height = window.height,
               .format = window.format},
              error))
      return false;
    ge::gpu::Image img = ge::gpu::read_now(*stages->device, kept);
    out.width = static_cast<int>(window.width), out.height = static_cast<int>(window.height);
    out.rgba = std::move(img.rgba);
    return true;
  }

  // The deck's moment with what lies over it, into the window.
  bool show(const gm::Moment& m, ReelTarget to, std::string& error) {
    ge::ui::DrawList over;
    over.begin(static_cast<int>(to.width), static_cast<int>(to.height));
    deck->draw(over);
    if (m.page != nullptr && m.actors.empty())
      return reel_now().fill(*stages->device, over, to, error);
    to.page = behind(m);
    return reel_now().draw(*stages->device, *deck->plan(), m, eyes(m), over, to, error);
  }

  // What the moment's picture would hold, for a trace (movie/trace.hpp).
  void things(const gm::Moment& m, std::vector<gm::Drawn>& out) {
    std::string error;
    if (!reel_now().things(*deck->plan(), m, eyes(m), out, error)) out.clear();
  }

  void left() {
    // Where a video went, or why a film could not play, is said in the console: a menu over it
    // (the film was picked there) would hide that.
    if (!std::exchange(watched, false) && stages != nullptr && !stages->args.hidden)
      e.con_view.set_open(true);
    shown.reset();
    if (reel != nullptr) reel->silence();
    std::error_code ec;
    for (const fs::path& p : unpacked) fs::remove(p, ec);
    unpacked.clear();
  }

  void to_game() const {
    e.con_view.set_open(false);
    if (e.game_menu.open()) e.game_menu.hide();
  }
};

void WindowFilmsDeleter::operator()(WindowFilms* f) const { delete f; }

WindowFilmsPtr window_films(MainEarly& early, MainRun* const& stages) {
  WindowFilmsPtr films(new WindowFilms{.e = early, .stages = stages});
  WindowFilms* const f = films.get();
  gm::MovieHost host;
  host.refuses = [f] { return f->refuses(); };
  host.stage = [f](const gm::Script& script, const gm::FilmFiles& files, gm::Stage& s,
                   std::string& why) { return f->stage(script, files, s, why); };
  host.left = [f] { f->left(); };
  // The picture's brightness is the games' own setting, by a name the engine does not know.
  host.allows = [](const ge::console::Cvar& v) { return gm::looks_only(v) || v.name == "gamma"; };
  host.to_game = [f] { f->to_game(); };
  host.folder = [f] { return fs::path(f->e.files.own); };
  host.synth = &early.synth;
  host.ready = [f](const gm::Moment& m) { return f->ready(m); };
  host.keep = [f](ge::ui::Image& out) { return f->keep(out); };
  host.hooks.letters = [f](ge::ui::Image& out) {
    if (f->stages == nullptr) return false;
    std::string from;
    caption_type(f->e.files, f->stages->adapter, out, from);
    return !out.rgba.empty();
  };
  host.drawn = [f](const gm::Moment& m, std::vector<gm::Drawn>& out) { f->things(m, out); };
  host.above = [f](const gm::MapAsk& ask, ge::overview::Picture& out) {
    return f->reel_now().above(ask, out);
  };
  host.plays_on = [f](const gm::Script& script, const gm::FilmFiles& files) {
    return f->plays_on(script, files);
  };
  host.hooks.draw = [f](const gm::Moment& m, ge::lab::Picture& out, std::string& error) {
    return f->draw(m, out, error);
  };
  host.hooks.sounds = [f](const gm::Moment& m, double, double, ge::audio::Synth& effects) {
    f->reel_now().sound(m, effects, false);
  };
  host.hooks.read = [f](const std::string& file, std::vector<uint8_t>& out) {
    std::vector<uint8_t> store;  // another game's sounds are the film's too, as `stage` lists them
    const auto bytes =
        find_file(f->stages != nullptr ? f->reel_now().files() : f->e.files, file, store);
    out.assign(bytes.begin(), bytes.end());
    return !out.empty();
  };
  f->deck = std::make_unique<gm::MovieDeck>(early.console, std::move(host));
  return films;
}

bool films_frame(MainRun& r, double t, double wall) {
  WindowFilms& f = *r.films;
  if (r.late.input.tapped(ge::platform::Key::escape) && (f.deck->playing() || f.deck->saving()) &&
      !r.early.con_view.open())
    r.early.console.insert("movie_stop\n");
  f.drew = false;
  f.window.width = static_cast<uint32_t>(r.w);
  f.window.height = static_cast<uint32_t>(r.h);
  f.window.format = world_format(r.late.frame_gen.get(), r.late.surface.format());
  const gm::Moment* const m = f.deck->frame(std::min(wall, kMostFrameS));
  if (m == nullptr) return false;
  ++r.late.presented;
  if (f.deck->saving() || f.drew) {  // the pictures go into a file: how far it is, now and then
    if (r.args.hidden || t < f.said_s + kSavingSaidS) return true;
    f.said_s = t;
    const gm::Plan* plan = f.deck->plan();
    const double done = plan != nullptr && plan->seconds > 0 ? f.deck->at() / plan->seconds : 0;
    r.title_frame(t, wall, {}, 0, false, true,
                  "Saving the film: " + std::to_string(std::lround(100 * std::min(done, 1.0))) +
                      "%. ESCAPE stops it.");
    return true;
  }
  f.watched = true;
  const wgpu::TextureView target = r.acquire_frame();
  if (!target) return true;
  std::string error;
  ReelTarget to = f.window;
  to.view = target;
  if (!f.show(*m, to, error)) {
    r.early.console.print("The film stopped: " + error + ".");
    r.early.console.insert("movie_stop\n");
    return true;
  }
  f.shown = *m;
  f.reel->sound(*m, r.early.synth, true);
  r.shot_copy.frame(*r.device, shown_target(r.late.frame_gen.get(), r.late.surface), r.shots,
                    r.early.console);
  r.present_frame();
  return true;
}

void close_films(WindowFilms& f, ge::platform::AudioOut* speaker) {
  f.deck->close();
  // The voices fade on the audio thread, out of sounds the reel holds: it stops before they go.
  if (speaker != nullptr) ge::platform::pause_audio(*speaker);
  f.reel.reset();
  f.still = {};
}

}  // namespace shooters_edge::client::detail::main_window
