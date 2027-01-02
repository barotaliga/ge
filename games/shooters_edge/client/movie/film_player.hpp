// A FILM PLAYED (docs/movies.md; movie/deck.hpp has the commands): what the film deck asks of the
// game, answered the same in the window and on a hub's page. A film's recordings are the reel's
// (movie_reel.hpp); here they are found beside the film, in its pack or among the game's own, the
// level of its own scenes is set up, and each moment is drawn into the picture it is given.
//
// Whoever shows films says which game is open and why none may play now; a picture at a time:
//
//   player.window = {.width, .height, .format};
//   if (const movie::Moment* m = player.frame(dt)) player.shown(*m, view, synth, error);
//
// ge:summary The player of .ges films that both the window and the hub's page show them with
// ge:keywords film_player film-player movie-host movie_play machinima films window page hub stage
// ge:skill movie shooter
#pragma once

#include <filesystem>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "audio/synth.hpp"
#include "console/console.hpp"
#include "gpu/device.hpp"
#include "gpu/target.hpp"
#include "movie/deck.hpp"
#include "shooters_edge/client/movie/movie_reel.hpp"
#include "ui/draw.hpp"

namespace shooters_edge::client {

// The game films are made in, as it is open now.
struct FilmGame {
  ReelGame reel = {};
  ge::gpu::Device* device = nullptr;
  int rounds = 0;  // moves when the files it is drawn with were made again (enhance/queue.hpp)
};

struct FilmSeat {
  std::function<const FilmGame*()> game;  // null: still being opened
  // Why no level can be set up for a film's own scenes now, in a player's words; "": it can. Null:
  // always.
  std::function<std::string()> busy = nullptr;
};

class FilmPlayer {
 public:
  explicit FilmPlayer(FilmSeat seat);
  ~FilmPlayer();
  FilmPlayer(const FilmPlayer&) = delete;
  FilmPlayer& operator=(const FilmPlayer&) = delete;

  // The deck, its commands on `console`. Of `host` the caller fills who may play (`refuses`), the
  // folder, the synth, and what follows a film (`left`, `to_game`); the rest is answered here.
  ge::movie::MovieDeck& open(ge::console::Console& console, ge::movie::MovieHost host);
  ge::movie::MovieDeck& deck() { return *deck_; }

  ReelTarget window = {};  // what films are shown in: its size and format, no view of it
  // Whoever shows films draws this over them, last (a play bar); no film holds it. Null: nothing.
  std::function<void(ge::ui::DrawList&)> over = nullptr;

  // `dt` seconds on. Null: no film is up.
  const ge::movie::Moment* frame(double dt);
  // Whether this frame made a picture for a file.
  bool drew() const { return drew_; }
  // `m` with what lies over it drawn into `view`, and heard. False with the reason.
  bool shown(const ge::movie::Moment& m, wgpu::TextureView view, ge::audio::Synth& synth,
             std::string& error);
  // Everything let go. The synth's voices read sounds held here: it has stopped before.
  void close();

 private:
  MovieReel& reel();
  std::string recording(const ge::movie::FilmFiles& files, const std::string& file);
  // The maps of the film's own scenes and of its recordings, for a pack's checksums.
  std::vector<std::string> plays_on(const ge::movie::Script& script,
                                    const ge::movie::FilmFiles& files);
  ge::movie::MovieHost::Load stage(const ge::movie::Script& script,
                                   const ge::movie::FilmFiles& files, ge::movie::Stage& s,
                                   std::string& why);
  int eyes(const ge::movie::Moment& m) const;
  bool draw(const ge::movie::Moment& m, ge::lab::Picture& out, std::string& error);
  const ge::ui::Image* behind(const ge::movie::Moment& m) const;
  bool ready(const ge::movie::Moment& m);
  bool keep(ge::ui::Image& out);
  bool show(const ge::movie::Moment& m, ReelTarget to, std::string& error,
            const std::function<void(ge::ui::DrawList&)>& on_top = nullptr);
  void things(const ge::movie::Moment& m, std::vector<ge::movie::Drawn>& out);
  void left();

  FilmSeat seat_;
  int rounds_ = 0;      // the game's when the reel last read it
  std::string opened_;  // the game and folder the reel reads from
  std::unique_ptr<MovieReel> reel_;
  std::vector<std::filesystem::path> unpacked_;  // a pack's recordings, written out to be read
  ge::gpu::Target still_ = {};                   // a saved picture's
  ge::gpu::Target kept_ = {};                    // the last picture shown, for a dissolve
  std::optional<ge::movie::Moment> shown_;       // what is on the screen
  bool drew_ = false;
  std::unique_ptr<ge::movie::MovieDeck> deck_;
};

}  // namespace shooters_edge::client
