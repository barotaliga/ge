// A FILM SEEN FROM ABOVE (docs/movies.md § From above): the map with a line for everyone's way
// through a scene, the camera's own way and where it looks, and the time along every line, so one
// sees who is where when without playing the film. Under it the same from the side, when height
// matters. For whoever stages a film: the numbers along the edges are the map's own places, as the
// film's file has them.
//
// It goes through the film as a trace does, nothing drawn, and draws one picture a map it visits.
//
// ge:summary movie_map: a scene or film from above and the side: ways, camera views, times on a map
// ge:keywords movie film_map map overview from-above top-down side-view path way camera-path wedge
// ge:keywords field-of-view time-marks staging blocking who-is-where storyboard movie_map plan-view
// ge:skill movie debug
// ge:test tests/movie_film_map_test.cpp
#pragma once

#include <functional>
#include <string>
#include <vector>

#include "lab/raster.hpp"
#include "movie/moment.hpp"
#include "movie/shots.hpp"
#include "movie/trace.hpp"
#include "overview/plate.hpp"

namespace ge::movie {

// The part of a map a film uses, in the map's units with the height last whatever the film's axes:
// x as the engine has it, then its z, then the height.
struct MapAsk {
  const Footage* footage = nullptr;  // whose map; null: the film's own
  double lo[3] = {}, hi[3] = {};     // floors over hi[2] would hide what goes on under them
  int px = 1400;                     // the picture's longer side, about
};
// The level from above, that part or more of it (its `frame` says which). False: none to be had.
using MapFrom = std::function<bool(const MapAsk&, overview::Picture&)>;

// Someone or something on its way, or a shot's camera.
struct Route {
  struct Dot {
    double t = 0;
    Vec3 at{0, 0, 0};  // the engine's axes
    double yaw = 0, pitch = 0, fov_y = 0, mm = 0;
    bool joined = false;  // came here from the dot before
  };
  enum class Kind : uint8_t { cast, other, thing, camera } kind = Kind::cast;
  std::string name;
  int shot = -1;      // a camera's
  std::string wears;  // the film's words for their skin and colours
  std::vector<Dot> dots;
};

class FilmMap {
 public:
  // `drawn` and `above` may be empty: no rockets, and a grid for a map.
  FilmMap(const Plan& plan, Span span, std::string title, DrawnAt drawn = {}, MapFrom above = {});
  bool finished() const { return next_ > last_ && drawn_levels_ >= levels_.size(); }
  // The moment whose map must be there for the next step.
  double time() const;
  void next();

  size_t pictures() const { return drawn_levels_; }
  const lab::Picture& picture(size_t i) const { return levels_[i].picture; }
  const std::string& map(size_t i) const { return levels_[i].map; }
  const std::vector<Route>& ways(size_t i) const { return levels_[i].ways; }

 private:
  struct Mark {  // an effect, a shot fired
    double t = 0;
    Vec3 at{0, 0, 0};
    std::string name;
    const Happening* what = nullptr;
  };
  struct Told {
    double t = 0;
    std::string what;
  };
  struct Level {
    std::string map;
    const Footage* footage = nullptr;
    double first_s = 0;
    std::vector<Route> ways;
    std::vector<Mark> marks;
    std::vector<Told> events;
    lab::Picture picture;
  };
  class Drawing;
  Level& level_of(const Moment& m);
  void sample(const Moment& m);
  void draw(Level& level) const;

  const Plan& plan_;
  Span span_;
  std::string title_;
  DrawnAt drawn_;
  MapFrom above_;
  int64_t next_ = 0, last_ = 0;
  Source source_;       // the sample's before
  int level_ = -1;      // and its level
  double sampled_ = 0;  // and its time
  std::vector<Level> levels_;
  size_t drawn_levels_ = 0;
};

// Round times inside the span for marks along the lines, `most` of them or fewer.
std::vector<double> mark_times(Span span, int most = 8);

}  // namespace ge::movie
