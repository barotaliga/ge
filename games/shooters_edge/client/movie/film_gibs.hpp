// A FIGURE BLOWN TO PIECES IN A FILM, where no body of its own tears (client/movie/movie_set.hpp):
// the pieces its game throws (`FilmCast::pieces`), flown by the map alone. Each picture works them
// out from the moment of the death in even steps, so they are where they were however that moment
// is come to; a step done once is kept for the picture after.
//
// ge:summary The pieces of a film's figure blown apart: thrown by its game, flown, bounced, at rest
// ge:keywords film gibs pieces gibbed movie dies thrown bounce film_gibs
// ge:skill shooter movie
// ge:test tests/shooters_edge_told_deaths_test.cpp
#pragma once

#include <cstdint>
#include <functional>
#include <vector>

#include "core/quat.hpp"
#include "shooter/vec.hpp"
#include "shooters_edge/client/figures/told_death.hpp"
#include "shooters_edge/client/movie/film_cast.hpp"

namespace shooters_edge::client {

inline constexpr double kGibStepS = 1.0 / 60;
inline constexpr double kGibFliesS = 20;  // none is followed for longer

struct FilmGib {
  FilmPiece piece{};
  ge::shooter::Vec3f at{}, velocity{}, angles{};  // the map's axes, units
  bool still = false;
};

class FilmGibs {
 public:
  using Trace = std::function<double(const ge::core::Vec3& from, const ge::core::Vec3& to)>;

  // What `figure`, dead at `place` as `death` says, is now, `clear` the map's walls.
  const std::vector<FilmGib>& of(const FilmCast& cast, const FilmFigure& figure, int actor,
                                 const ToldDeath& death, const ge::shooter::Vec3f& place,
                                 const Trace& clear);

 private:
  struct Flight {
    int actor = -1;
    uint32_t seed = 0;
    ge::shooter::Vec3f place{};
    int64_t steps = 0;
    std::vector<FilmGib> gibs;
  };
  std::vector<Flight> flights_;
  std::vector<FilmGib> now_;
};

}  // namespace shooters_edge::client
