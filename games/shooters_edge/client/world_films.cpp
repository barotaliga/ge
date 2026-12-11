// ge:summary A map's films: the videos its materials play, stepped by the clock onto their pictures
// ge:keywords world-films videomap film roq step_film film_frame_at
// ge:skill render classic
// ge:test tests/shooters_edge_world_films_test.cpp
#include "shooters_edge/client/world_films.hpp"

#include <algorithm>
#include <span>
#include <utility>

namespace shooters_edge::client {

namespace ba = ge::brush::app;
namespace cc = ge::classic::content;

namespace {

bool restart(WorldFilm& film) {
  std::string error;
  film.shown = -1;
  film.roq = {};
  return cc::open_roq(std::span<const uint8_t>(film.store), film.name, &film.roq, &error);
}

}  // namespace

std::string film_path(std::string_view name) {
  std::string path(name);
  if (name.find_first_of("/\\") == std::string_view::npos) path.insert(0, "video/");
  return path;
}

bool film_first_frame(const SearchPath& files, std::string_view name, ge::assets::Image* out) {
  WorldFilm film;
  film.name = std::string(name);
  const std::span<const uint8_t> bytes = find_file(files, film_path(name), film.store);
  if (bytes.empty()) return false;
  if (film.store.empty()) film.store.assign(bytes.begin(), bytes.end());
  if (!restart(film) || !step_film(film, 0)) return false;
  out->width = film.roq.width;
  out->height = film.roq.height;
  out->rgba = std::move(film.frame.rgba);
  return true;
}

void open_world_films(WorldFilms& films, const SearchPath& files, const ba::MaterialScene& scene) {
  films.films.clear();
  for (const ba::SceneVideo& v : scene.videos) {
    WorldFilm& film = films.films.emplace_back();
    film.name = v.name;
    film.picture = v.picture;
    const std::span<const uint8_t> bytes = find_file(files, film_path(v.name), film.store);
    if (film.store.empty()) film.store.assign(bytes.begin(), bytes.end());
    film.broken = !restart(film);
  }
}

int64_t film_frame_at(const WorldFilm& film, double seconds) {
  const auto at = int64_t(std::max(seconds, 0.0) * double(std::max(film.roq.fps, 1)));
  return film.count > 0 ? at % film.count : at;
}

bool step_film(WorldFilm& film, int64_t target) {
  if (film.broken) return false;
  if (target < film.shown && !restart(film)) return film.broken = true, false;
  std::string error;
  while (film.shown < target) {
    const cc::RoqStep step = cc::next_roq_frame(film.roq, &film.frame, &error);
    if (step == cc::RoqStep::frame) {
      ++film.shown;
      continue;
    }
    if (step == cc::RoqStep::fault || film.shown < 0) return film.broken = true, false;
    // Its end: now its length is known, and it loops.
    film.count = film.shown + 1;
    target %= film.count;
    if (target < film.shown && !restart(film)) return film.broken = true, false;
  }
  return true;
}

void play_world_films(ge::gpu::Device& device, WorldFilms& films, ba::MaterialDraw& draw,
                      const ba::MaterialLook& look, double seconds) {
  for (WorldFilm& film : films.films) {
    const int64_t was = film.shown;
    if (!step_film(film, film_frame_at(film, seconds)) || film.shown == was) continue;
    ge::assets::Image frame;
    frame.width = film.roq.width;
    frame.height = film.roq.height;
    frame.rgba = film.frame.rgba;
    ba::show_video_frame(device, draw, film.picture,
                         ba::prepare_picture(frame, false, false, look));
  }
}

}  // namespace shooters_edge::client
