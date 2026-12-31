// A hosted module's films (films.hpp): opened by name, stepped by the wall clock, placed, their
// pictures kept for the drawer.
//
// ge:summary A hosted Quake III Arena module's .roq films: opened by name, stepped by the clock
// ge:keywords film cinematic roq play-cinematic run-cinematic menu-film
// ge:skill gen3 quakec ui
// ge:test tests/gen3_films_test.cpp
#include "gen3/films.hpp"

#include <algorithm>
#include <span>
#include <utility>

#include "gen3/text.hpp"

namespace ge::gen3 {

namespace {

constexpr int64_t kPicturesPerSecond = 30;

Film* slot(Films& films, int32_t handle) {
  if (handle < 0 || handle >= kFilmSlots) return nullptr;
  Film& f = films.slots[static_cast<size_t>(handle)];
  return f.path.empty() ? nullptr : &f;
}

bool rewind(Film& f) {
  std::string error;
  f.shown = -1;
  f.roq = {};
  return open_roq(
      std::span<const uint8_t>(reinterpret_cast<const uint8_t*>(f.store.data()), f.store.size()),
      f.path, &f.roq, &error);
}

// One more picture decoded; false at the film's end or a damaged chunk.
bool next(Film& f) {
  std::string error;
  if (next_roq_frame(f.roq, &f.frame, &error) != RoqStep::frame) return false;
  ++f.shown;
  return true;
}

void keep_picture(Film& f) {
  const uint64_t revision = f.image.revision + 1;  // a GPU copy is uploaded again
  f.image.width = f.roq.width;
  f.image.height = f.roq.height;
  f.image.rgba = f.frame.rgba;
  f.image.revision = revision;
}

}  // namespace

std::string film_path(std::string_view name) {
  std::string path(name);
  if (name.find_first_of("/\\") == std::string_view::npos) path.insert(0, "video/");
  return path;
}

int32_t film_play(Films& films, const FilmRead& read, std::string_view name, int32_t x, int32_t y,
                  int32_t w, int32_t h, int32_t bits, int32_t now_ms) {
  const std::string path = film_path(name);
  for (int32_t i = 0; i < kFilmSlots; ++i)
    if (same_text(films.slots[static_cast<size_t>(i)].path, path)) return i;
  int32_t free_slot = -1;
  for (int32_t i = 0; i < kFilmSlots && free_slot < 0; ++i)
    if (films.slots[static_cast<size_t>(i)].path.empty()) free_slot = i;
  if (free_slot < 0 || !read) return -1;
  Film f;
  f.path = path;
  if (!read(path, f.store) || !rewind(f)) return -1;
  f.start_ms = now_ms;
  f.loop = (bits & kFilmLoop) != 0;
  f.x = static_cast<float>(x), f.y = static_cast<float>(y);
  f.w = static_cast<float>(w), f.h = static_cast<float>(h);
  films.slots[static_cast<size_t>(free_slot)] = std::move(f);
  return free_slot;
}

FilmState film_stop(Films& films, int32_t handle) {
  if (Film* f = slot(films, handle)) *f = Film{};
  return FilmState::ended;
}

FilmState film_run(Films& films, int32_t handle, int32_t now_ms) {
  Film* f = slot(films, handle);
  if (f == nullptr || f->ended) return FilmState::ended;
  const int64_t target =
      std::max<int64_t>(0, (int64_t{now_ms} - f->start_ms) * kPicturesPerSecond / 1000);
  const int64_t was = f->shown;
  if (target < f->shown && !rewind(*f)) f->ended = true;
  while (!f->ended && f->shown < target) {
    if (next(*f)) continue;
    if (!f->loop || f->shown < 0 || !rewind(*f) || !next(*f)) {
      f->ended = true;
      break;
    }
    f->start_ms = now_ms;  // started over from this moment
    break;
  }
  if (f->ended) return FilmState::ended;
  if (f->shown != was && f->shown >= 0) keep_picture(*f);
  return FilmState::playing;
}

void film_place(Films& films, int32_t handle, int32_t x, int32_t y, int32_t w, int32_t h) {
  if (Film* f = slot(films, handle)) {
    f->x = static_cast<float>(x), f->y = static_cast<float>(y);
    f->w = static_cast<float>(w), f->h = static_cast<float>(h);
  }
}

const ge::ui::Image* film_picture(const Films& films, int32_t handle) {
  if (handle < 0 || handle >= kFilmSlots) return nullptr;
  const Film& f = films.slots[static_cast<size_t>(handle)];
  if (f.path.empty() || f.ended || f.image.empty()) return nullptr;
  return &f.image;
}

}  // namespace ge::gen3
