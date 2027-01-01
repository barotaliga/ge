// SCENES A FILM MAKES ITSELF (docs/movies.md): a level with nobody in it, and the game's own
// figures put on it by the film.
//
// - THE LEVEL is one moment of the game's own server run on the map alone (`record_set`): the
//   server is played for `kSetS` with no socket and nobody in it, recorded to a file, and that
//   recording's last frame is what stands there: its items, its lights, its doors. So a set is
//   whatever the game itself puts on the map, and is drawn as any recording is.
// - THE FIGURES (`MovieSet`) are written into a copy of that frame at each moment: a player's in a
//   player's slot (his colours, his skin, what he carries), any other as an entity of its own, its
//   frame that of the animation the film plays.
// - SHOTS AND EFFECTS are the film's happenings turned into what the game's protocol would have
//   told: an explosion's message, a missile's entity on its way, a sound started.
//
// ge:summary A film's own scenes: a level recorded empty, figures, shots and effects put on it
// ge:keywords movie set film actors figures movie_set record_set empty-level machinima staged-scene
// ge:skill shooter replay render
// ge:test tests/shooters_edge_movie_set_test.cpp
#pragma once

#include <functional>
#include <string>
#include <utility>
#include <vector>

#include "movie/moment.hpp"
#include "movie/plan.hpp"
#include "shooters_edge/client/content/files.hpp"
#include "shooters_edge/client/demos/demo.hpp"
#include "shooters_edge/client/module/client_module.hpp"
#include "shooters_edge/client/module/game_adapter.hpp"
#include "shooters_edge/client/movie/film_cast.hpp"
#include "shooters_edge/client/movie/film_gibs.hpp"

namespace shooters_edge::client {

inline constexpr double kSetS = 1.5;      // the level's own time a set is recorded for
inline constexpr double kSetWarmS = 1.2;  // effects begun this long before a cut still show
inline constexpr double kShotMostS = 8;   // a missile is not followed for longer

// The game's server run on `map` with nobody in it and recorded into `file`; `folder`: the mod's
// ("": the game's own). False with the reason in a player's words.
bool record_set(const std::string& game, const std::string& basedir, const std::string& folder,
                const std::string& map, const std::string& file, std::string& error);

// A game's cast with the animations its files hold; what they do not hold left out.
struct ReadCast {
  FilmCast cast;
  std::vector<std::vector<FilmClip>> clips;  // a figure's, in the cast's order
};
bool read_cast(const ClientModule* module, const GameAdapter& adapter, const SearchPath& files,
               ReadCast& out);
// The stage's figures, effects and things of it.
void stage_cast(const ReadCast& cast, ge::movie::Stage& stage);

// What is in the hands of `who`, whose figure is `f`, when his track says `said`
// (ActorMoment::holds or one of its `held`): that, his game's first weapon when the film never
// said, or null: nothing.
const FilmShot* held_by(const FilmCast& cast, const FilmFigure* f, const ge::movie::ActorTrack& who,
                        const std::string* said);

class MovieSet {
 public:
  using Trace = std::function<double(const ge::core::Vec3& from, const ge::core::Vec3& to)>;

  // The models the film needs put after those of `level` (an empty level's frame). `cast` and
  // `level` are kept as they are given.
  MovieSet(const ReadCast& cast, const DemoState& level, bool pitch_down);
  // For a film's pages: nothing of `level` is there but its game. `lift`: how far an actor's place
  // is over its lowest point (units); a page puts them by that point.
  using Lift = std::function<float(const ge::movie::ActorLine&)>;
  void bare(Lift lift);
  // Whether the dead with known bones fall and tear as bodies here (v_ragdoll, and a look that has
  // them); else one blown apart is the pieces its game throws. A limp one is always a body.
  void bodies(bool on) { bodies_ = on; }

  // The models `plan`'s figures, shots and effects need, listed before the world is made with them.
  void prepare(const ge::movie::Plan& plan);
  const DemoState& level() const { return level_; }  // nobody in it
  DemoState& shown() { return now_; }                // the last frame made

  // The level with the film's figures at `now` and what began after `since_s` in its effects,
  // `started` the sounds that did. `hide`: an actor not shown (whose eyes the camera is; -1 none).
  const DemoState& frame(const ge::movie::Plan& plan, const ge::movie::Moment& now, double since_s,
                         int hide, const Trace& clear, std::vector<DemoSound>& started);

 private:
  int model(const std::string& name);
  void figure(const ge::movie::Plan& plan, const ge::movie::ActorMoment& now, double t, int& slot,
              const Trace& clear);
  void gibs(const FilmFigure& f, const ge::movie::ActorMoment& a, const ToldDeath& death,
            const ge::shooter::Vec3f& place, const Trace& clear);
  void missile(const std::string& name, int bits, const std::string& home, const ge::core::Vec3& at,
               const ge::core::Vec3& vel, int id);
  // A guest stood in the frame as an entity (film_guests.hpp), its weapon in its hand beside it.
  void guest(const FilmFigure& f, const ge::movie::ActorLine& who, const FilmShot* held,
             DemoEntity body, const ge::movie::ActorMoment& a);
  // Something of a guest's landing, as the window's own game shows it where it has the like.
  void guest_lands(const DemoEffect& what, const ge::core::Vec3& from, const ge::core::Vec3& to,
                   int id, int by);
  DemoEntity& entity(int id);
  void find_taken(const ge::movie::Plan& plan);

  // A thing of the map somebody in the film walks over, and when (film seconds).
  struct Taken {
    size_t entity = 0;
    double at_s = 0;
  };
  const ReadCast& cast_;
  DemoState level_, now_;
  FilmScene scene_;  // for a game that puts it into the frame itself
  std::vector<Taken> taken_;
  FilmGibs gibs_;
  int gib_ = 0;  // this frame's pieces so far
  bool bodies_ = true;
  double longest_dead_s_ = 0;  // dead for longer, one is drawn lying: every body's place is taken
  bool pitch_down_ = false;
  Lift lift_;     // a page's; null: a level's set
  int base_ = 0;  // the first entity number of the film's own
};

}  // namespace shooters_edge::client
