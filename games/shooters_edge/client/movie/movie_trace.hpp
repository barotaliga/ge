// WHAT A FILM'S PICTURE HAS IN IT, AS NUMBERS (docs/movies.md § Debug mode): every player, thing
// and held weapon of the moment, with its place, its turn, its animation and its frame, for a trace
// that tells a smooth move from a jump. No picture is drawn for it.
//
// - THE PLACES are those the picture is drawn with, between two frames of a recording.
// - A JUMP THE GAME MADE (a teleporter, a respawn) is told apart from one the drawing makes: the
//   recording's own frames are farther apart than anything moves (`moved`).
// - A FRAME is mixed out of the last one as long as the games show a pose (`kFilmFrameS`).
//
// ge:summary Every model of a film's moment as numbers: place, turn, animation, frame
// ge:keywords things_trace movie_trace movie-debug drawn smoothness model-place animation-frame
// ge:skill shooter replay debug
// ge:test tests/shooters_edge_movie_set_test.cpp
#pragma once

#include <map>
#include <memory>
#include <span>
#include <string>
#include <vector>

#include "movie/trace.hpp"
#include "shooters_edge/client/content/files.hpp"
#include "shooters_edge/client/demos/demo.hpp"
#include "shooters_edge/client/effects/missile_way.hpp"
#include "shooters_edge/client/module/game_adapter.hpp"
#include "shooters_edge/client/movie/film_cast.hpp"

namespace shooters_edge::client {

class ThingsTrace {
 public:
  struct Flying {
    int entity = 0;
    sh::Vec3f at;
  };
  void cut();  // another recording or moment: nothing carries over
  // What `drawn` shows at `t` s, told apart by `read`, the recording's frame it is drawn towards.
  // `eyes`: the player whose eyes it is seen through, his weapon with it (-1: nobody's).
  void take(const DemoState& drawn, const DemoState& read, double t, int eyes, const FilmCast& cast,
            const GameAdapter& game, const SearchPath& files, std::vector<ge::movie::Drawn>& out);
  // What the missiles among `out` trail: where their smoke and flames start and point, as the
  // effects are told of them.
  void tails(std::span<const Flying> missiles, std::vector<ge::movie::Drawn>& out);

 private:
  struct Known {
    sh::Vec3f read;
    int frame = 0, last = 0;
    double since = -1, seen = -1;
  };
  const std::vector<FilmClip>& clips(const GameAdapter& game, const SearchPath& files,
                                     const std::string& model);

  std::map<std::string, Known> known_;
  std::map<std::string, std::vector<FilmClip>> clips_;
  std::shared_ptr<void> told_;                  // the game's own (FilmCast::tell)
  std::map<int, MissileWay> ways_, ways_next_;  // each missile's, by its entity
  double last_ = -1;
};

}  // namespace shooters_edge::client
