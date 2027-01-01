// A film's figures blown to pieces (film_gibs.hpp).
//
// ge:summary FilmGibs: each piece stepped from the death on, against the map's floors and walls
// ge:keywords film gibs flight bounce settle floor pieces
// ge:skill shooter movie
// ge:test tests/shooters_edge_told_deaths_test.cpp
#include "shooters_edge/client/movie/film_gibs.hpp"

#include <algorithm>
#include <cmath>

namespace shooters_edge::client {

namespace {

namespace sh = ge::shooter;

constexpr float kFalls = 800;      // units a second a second
constexpr float kKept = 0.5f;      // of its speed into what it strikes, for one that bounces
constexpr float kRests = 60;       // one that comes down slower than this stays
constexpr float kFloorReach = 48;  // how far under it its floor is looked for
constexpr float kFromOver = 16;    // from so far over it
constexpr float kPieceHigh = 3;    // it lies this far over it
constexpr double kTraceGap = 8;    // the map's answer stops this short of a wall

ge::core::Vec3 engine(const sh::Vec3f& v) {
  return {static_cast<double>(v.x), static_cast<double>(v.z), static_cast<double>(v.y)};
}

void lay(FilmGib& g, const FilmGibs::Trace& clear) {
  g.still = true;
  g.velocity = {};
  sh::Vec3f over = g.at, down = g.at;
  over.z += kFromOver, down.z -= kFloorReach;
  const double share = clear(engine(over), engine(down));
  if (share < 1)
    g.at.z = over.z + kPieceHigh -
             static_cast<float>(share * static_cast<double>(kFromOver + kFloorReach) + kTraceGap);
}

void step(FilmGib& g, const FilmGibs::Trace& clear) {
  if (g.still) return;
  constexpr float dt = static_cast<float>(kGibStepS);
  g.velocity.z -= kFalls * dt;
  g.angles = g.angles + g.piece.spin * dt;
  const sh::Vec3f to = g.at + g.velocity * dt;
  const auto open = [&](const sh::Vec3f& b) {
    return !clear || clear(engine(g.at), engine(b)) >= 1;
  };
  if (open(to)) {
    g.at = to;
    return;
  }
  // What stopped it: the ground or a ceiling when it can still go sideways, else a wall.
  const bool upright = open({to.x, to.y, g.at.z});
  if (upright && g.velocity.z < 0) {
    if (!g.piece.bounces || -g.velocity.z * kKept < kRests) return lay(g, clear);
    g.velocity.z *= -kKept;
    g.velocity.x *= 0.9f, g.velocity.y *= 0.9f;
    return;
  }
  if (upright) {
    g.velocity.z = 0;
    return;
  }
  if (!open({to.x, g.at.y, g.at.z})) g.velocity.x *= -kKept;
  if (!open({g.at.x, to.y, g.at.z})) g.velocity.y *= -kKept;
  // In a corner too tight for either it stays where it is this step, and falls the next.
  if (!open({g.at.x, g.at.y, to.z}) && g.velocity.z < 0) lay(g, clear);
}

}  // namespace

const std::vector<FilmGib>& FilmGibs::of(const FilmCast& cast, const FilmFigure& figure, int actor,
                                         const ToldDeath& death, const sh::Vec3f& place,
                                         const Trace& clear) {
  const double since = std::clamp(death.since_s, 0.0, kGibFliesS);
  const auto steps = static_cast<int64_t>(std::floor(since / kGibStepS + 1e-6));
  auto f = std::ranges::find(flights_, actor, &Flight::actor);
  if (f == flights_.end()) f = flights_.insert(flights_.end(), Flight{.actor = actor, .gibs = {}});
  const sh::Vec3f off = f->place - place;
  if (f->gibs.empty() || f->seed != death.seed || f->steps > steps || sh::length(off) > 0.01f) {
    *f = {.actor = actor, .seed = death.seed, .place = place, .gibs = {}};
    if (cast.pieces != nullptr)
      for (FilmPiece& p : cast.pieces(figure, death.seed)) {
        FilmGib g;
        g.at = place + p.offset;
        g.velocity = p.velocity + death.velocity;
        g.piece = std::move(p);
        // One that would start in a wall starts in the middle of him.
        if (clear && clear(engine(place), engine(g.at)) < 1) g.at = place;
        f->gibs.push_back(std::move(g));
      }
  }
  for (; f->steps < steps; f->steps++)
    for (FilmGib& g : f->gibs) step(g, clear);
  // Between two steps it goes straight on.
  const float on = static_cast<float>(since - static_cast<double>(steps) * kGibStepS);
  now_ = f->gibs;
  for (FilmGib& g : now_) {
    if (g.still) continue;
    const sh::Vec3f to = g.at + g.velocity * on;
    if (!clear || clear(engine(g.at), engine(to)) >= 1) g.at = to;
    g.angles = g.angles + g.piece.spin * on;
  }
  return now_;
}

}  // namespace shooters_edge::client
