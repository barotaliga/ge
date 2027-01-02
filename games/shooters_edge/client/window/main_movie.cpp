// FILMS IN THE WINDOW (docs/movies.md; movie/deck.hpp has the commands): the film player
// (client/movie/film_player.hpp) over the window's game: when a film may play, its picture put in
// the window, how far a video of it is, and the game back after it.
//
// ge:summary Films played in the window: when one may play, its picture on the screen, the way back
// ge:keywords window_films main_movie movie_play movie_save film machinima window-films films_frame
// ge:skill shooter replay
#include <algorithm>
#include <cmath>
#include <filesystem>
#include <memory>
#include <string>
#include <utility>

#include "movie/deck.hpp"
#include "shooters_edge/client/listen/host_local.hpp"
#include "shooters_edge/client/movie/film_player.hpp"
#include "shooters_edge/client/window/main_internal.hpp"

namespace shooters_edge::client::detail::main_window {
namespace {

namespace gm = ge::movie;

// A picture held up longer than this (a map being made ready) holds the film with it.
constexpr double kMostFrameS = 0.1;
constexpr double kSavingSaidS = 0.5;  // how far a video is, said this often while it is made

}  // namespace

struct WindowFilms {
  MainEarly& e;
  MainRun* const& stages;
  FilmGame open = {};
  bool watched = false;  // this film was played in the window
  double said_s = 0;
  FilmPlayer player{{.game = [this] { return game(); }, .busy = in_a_match}};

  static std::string in_a_match() {
    return local_running(local_server())
               ? "A film with scenes of its own can't be made during a match of yours. Leave it "
                 "first."
               : "";
  }

  const FilmGame* game() {
    if (stages == nullptr) return nullptr;
    open = {.reel = {.files = &e.files,
                     .basedir = stages->args.basedir,
                     .folder = stages->args.game,
                     .id = stages->args.profile,
                     .module = client_module(stages->args.profile),
                     .adapter = &stages->adapter,
                     .picture = &e.picture,
                     .hand = &e.view_settings,
                     .record_set = record_set,
                     .installed =
                         [this] {
                           return known_games(stages->base, stages->args.profile,
                                              stages->args.basedir);
                         }},
            .device = &*stages->device,
            .rounds = e.game_menu.enhanced_rounds()};
    return &open;
  }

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

  // A game's first run enhances it beside the window: a picture to keep is taken with all of it.
  std::string unfinished() const {
    return e.game_menu.enhancing() && ge::classic::reads_made_files(e.picture.ce)
               ? "textures are being enhanced"
               : "";
  }

  void left() {
    // Where a video went, or why a film could not play, is said in the console: a menu over it
    // (the film was picked there) would hide that.
    if (!std::exchange(watched, false) && stages != nullptr && !stages->args.hidden)
      e.con_view.set_open(true);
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
  host.left = [f] { f->left(); };
  host.unfinished = [f](const gm::Moment&) { return f->unfinished(); };
  host.to_game = [f] { f->to_game(); };
  host.folder = [f] { return std::filesystem::path(f->e.files.own); };
  host.synth = &early.synth;
  f->player.open(early.console, std::move(host));
  return films;
}

bool films_frame(MainRun& r, double t, double wall) {
  WindowFilms& f = *r.films;
  gm::MovieDeck& deck = f.player.deck();
  if (r.late.input.tapped(ge::platform::Key::escape) && (deck.playing() || deck.saving()) &&
      !r.early.con_view.open())
    r.early.console.insert("movie_stop\n");
  f.player.window.width = static_cast<uint32_t>(r.w);
  f.player.window.height = static_cast<uint32_t>(r.h);
  f.player.window.format = world_format(r.late.frame_gen.get(), r.late.surface.format());
  const gm::Moment* const m = f.player.frame(std::min(wall, kMostFrameS));
  if (m == nullptr) return false;
  ++r.late.presented;
  if (deck.saving() ||
      f.player.drew()) {  // the pictures go into a file: how far it is, now and then
    if (r.args.hidden || t < f.said_s + kSavingSaidS) return true;
    f.said_s = t;
    const gm::Plan* plan = deck.plan();
    const double done = plan != nullptr && plan->seconds > 0 ? deck.at() / plan->seconds : 0;
    r.title_frame(t, wall, {}, 0, false, true,
                  "Saving the film: " + std::to_string(std::lround(100 * std::min(done, 1.0))) +
                      "%. ESCAPE stops it.");
    return true;
  }
  f.watched = true;
  const wgpu::TextureView target = r.acquire_frame();
  if (!target) return true;
  if (std::string error; !f.player.shown(*m, target, r.early.synth, error)) {
    r.early.console.print("The film stopped: " + error + ".");
    r.early.console.insert("movie_stop\n");
    return true;
  }
  r.shot_copy.frame(*r.device, shown_target(r.late.frame_gen.get(), r.late.surface), r.shots,
                    r.early.console);
  r.present_frame();
  return true;
}

void close_films(WindowFilms& f, ge::platform::AudioOut* speaker) {
  // The voices fade on the audio thread, out of sounds the player holds: it stops before they go.
  if (speaker != nullptr) ge::platform::pause_audio(*speaker);
  f.player.close();
}

}  // namespace shooters_edge::client::detail::main_window
