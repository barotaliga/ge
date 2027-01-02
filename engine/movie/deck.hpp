// FILMS PLAYED AND SAVED FROM THE CONSOLE (docs/movies.md § Playing one): the commands and the one
// call a windowed game makes. Whoever writes a film keeps the game open beside the text: saved, the
// film goes on from the same moment with its new words, and a line that does not read is named
// while the last good film stays up.
//
//   movie_play <file> [time]    a .ges or .gesz of the movies folder, or by path
//   movie_stop    movie_pause   again: on
//   movie_seek <time>           2:05, or +5 and -5 from here
//   movie_speed <n>             0.25 to look closely
//   movie_where                 the time, the shot, and where the camera is as the film writes it
//   movie_save <file> [upload|editor|prores] [size] [from] [to]    1080p60, 4k60, 2560x1440@30
//   movie_pack <file>           the film and its files as one .gesz beside it
//   movie_list
//   movie_scene <scene> [once]  that scene over and over while its lines are changed; `all`: on
//   movie_still [time] [size]   a picture of now, or of a time, in movies/stills
//   movie_sheet [film] [scene <scene>] [cuts|<n>]    many on one picture, labelled
//   movie_trace [film] [scene <scene>] [from] [to]
//                               the camera and the models in numbers, and what looks wrong in them
//                               (trace.hpp), in movies/traces
//   movie_map [file] [scene <s>] everyone's way and the camera's on the map from above
//   movie_has <file> [word]     what the game has for it: figures, animations, effects, recordings
//   movie_then <command>        once what was asked is done (a script: movie_then quit)
//
// A GAME makes one with its `MovieHost` and calls `frame` once a picture: what it returns is the
// moment to draw in place of its own view; null is its own view again.
//
// ge:summary Console commands that play, seek, save and pack a .ges film, with the game's hooks
// ge:keywords movie_play movie_seek movie_pause movie_save movie_pack movie_speed movie_where
// ge:keywords movie_scene movie_still movie_sheet movie_has movie_then contact-sheet
// ge:keywords movie_trace movie_map movie deck console host live-reload machinima preview
// ge:skill movie console
// ge:test tests/movie_deck_test.cpp
#pragma once

#include <cstdint>
#include <filesystem>
#include <functional>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "console/console.hpp"
#include "movie/film.hpp"
#include "movie/film_map.hpp"
#include "movie/look.hpp"
#include "movie/pack.hpp"
#include "movie/shots.hpp"
#include "movie/trace.hpp"

namespace ge::movie {

struct MovieHost {
  // Why no film may play now (joined to a server someone else runs, a competition's rules), in a
  // player's words; "" when it may. Asked every picture.
  std::function<std::string()> refuses;
  enum class Load : uint8_t { loading, ready, failed };
  // The film's map loaded and the stage filled, its settings already in force. Asked every picture
  // until it is ready; again when the film's words changed.
  std::function<Load(const Script&, const FilmFiles&, Stage&, std::string& why)> stage;
  // The settings a film may have besides the engine's own answer (look.hpp); null: that.
  Allows allows;
  // The game's own view back; its settings already are.
  std::function<void()> left;
  // Whether what this moment shows can be drawn now; while a recording's map is still loading (it
  // was named in `Moment::next`) the film waits where it is. Null: always.
  std::function<bool(const Moment&)> ready;
  // What of this moment's picture is not final yet, in a player's words ("textures are being
  // enhanced"); "" when it is as it will stay. A still, a sheet and a saved film wait for that, the
  // film as it plays does not. Null: always final.
  std::function<std::string(const Moment&)> unfinished;
  // The whole picture last shown, for a scene that dissolves or wipes in over it. Null: it cuts.
  std::function<bool(ui::Image&)> keep;
  std::function<void()> to_game;                  // the console and the menus closed
  std::function<std::filesystem::path()> folder;  // the game's, with `movies` in it; "" till known
  audio::Synth* synth = nullptr;                  // what is heard now; null: a silent film
  // Everything the game would draw in this moment, nothing drawn (trace.hpp). Null: the film's own
  // actors are all that is known.
  DrawnAt drawn;
  // The map from above for `movie_map`, asked once `ready` said yes to a moment on it. Null: a
  // grid.
  MapFrom above;
  // The game's own files a film plays on besides those it names, as `hooks.read` reads them: its
  // maps, a recording's too. A pack notes their checksums, and a film made with another version of
  // one says so as it starts. Null: only the files it names.
  std::function<std::vector<std::string>(const Script&, const FilmFiles&)> plays_on;
  // Drawing and the game's own sounds for a film being saved, and a file of the game's (a sound).
  FilmHooks hooks;
};

class MovieDeck {
 public:
  MovieDeck(console::Console& console, MovieHost host);
  ~MovieDeck();
  MovieDeck(const MovieDeck&) = delete;
  MovieDeck& operator=(const MovieDeck&) = delete;

  // `dt` seconds on. Null: no film is up.
  const Moment* frame(double dt);
  void close();
  // What lies over the picture, over the frame the game drew from the moment.
  void draw(ui::DrawList& list) const { draw_over(now_, list, {true, &art_, &held_}); }
  const Art& art() const { return art_; }  // a page's picture, behind those shown on it

  bool playing() const { return phase_ == Phase::playing; }
  bool saving() const { return save_ != nullptr; }
  const Plan* plan() const { return plan_.get(); }
  double at() const { return at_; }

 private:
  enum class Phase : uint8_t { off, loading, playing };
  struct Kept {  // a film let go that the synth still reads
    std::unique_ptr<Plan> plan;
    std::unique_ptr<Soundtrack> track;
  };
  void play(const console::Args& a);
  void seek(const std::string& word);
  void where();
  void save(const console::Args& a);
  void pack(const std::string& word);
  void list();
  void scene(const console::Args& a);
  void still_of(const console::Args& a);
  void sheet(const console::Args& a);
  void has(const std::string& about) const;
  void begin(const console::Args& a, const std::string& film);
  void take_sheet();
  bool waits_for_pictures();
  void trace(const console::Args& a);
  void take_trace();
  void map(const console::Args& a);
  void take_map();
  void done();
  bool busy() const;
  void go_on();
  FilmHooks hooks() const;
  std::filesystem::path free_name(const std::string& folder, const std::string& name,
                                  const char* ending) const;
  void stage();
  void read_look();
  void end(const std::string& why);
  void let_go();
  std::filesystem::path find(const std::string& word) const;
  Stems stems() const { return {host_.synth, host_.synth, host_.synth}; }

  console::Console& console_;
  MovieHost host_;
  FilmFiles files_;
  std::filesystem::path file_;
  Script script_;
  FilmLook look_;
  std::unique_ptr<Plan> plan_;
  std::unique_ptr<Soundtrack> track_;
  std::vector<Kept> kept_;
  std::unique_ptr<SaveFilm> save_;
  FilmOptions save_as_;
  // What was asked of a film not staged yet, or again as its text changes.
  std::string scene_, save_scene_;
  std::string sheet_scene_;
  std::unique_ptr<Sheet> sheet_;
  std::string trace_scene_;
  std::vector<double> trace_times_;
  std::unique_ptr<Trace> trace_;
  std::string map_scene_;
  std::unique_ptr<FilmMap> map_;
  struct MapPart {
    Span span;
    std::string title, name;  // `name`: after the film's in its file's
  };
  std::vector<MapPart> map_left_;  // still to be drawn, the last first
  std::string then_, has_about_;
  std::vector<std::function<void()>> next_;  // asked for while another was being made
  Moment now_;
  Art art_;
  ui::Image held_;
  bool shown_ = false;  // `now_` is this film's and was drawn
  double at_ = 0, speed_ = 1, since_look_ = 0;
  Look sheet_look_;
  Phase phase_ = Phase::off;
  console::Args still_asked_;  // waits for the film to be up
  bool waits_told_ = false;
  bool save_asked_ = false, sheet_asked_ = false, trace_asked_ = false, map_asked_ = false,
       has_asked_ = false, once_ = false;
  bool upright_ = false;  // the film named next is for a phone
  bool starting_ = false, close_after_ = false, paused_ = false;
};

}  // namespace ge::movie
