// A HOSTED MODULE'S FILMS: the `.roq` films a mod's menus (or its HUD) play in a square of the
// screen: Team Arena's main menu runs its intro in a window, its map, team and power pages a
// film each. The module opens a film by name, asks each frame for it to run, places it and draws
// it; the host keeps a handle a film.
//
// - **Opening** (`film_play`): a bare name lies in the films' folder (`video/`), a name with a
//   folder is that file. A film already open by that name gives its handle again, still running.
//   At most `kFilmSlots` play at once; a missing or damaged file gives -1.
// - **Running** (`film_run`): the film is stepped to the wall clock, 30 pictures a second from
//   when it opened, whatever its file says. At its end a looping film starts over from that
//   moment; any other stops. The answer is the film's state as the module numbers it.
// - **Placing and drawing** (`film_place`, `film_draw`): a square in the module's 640 by
//   480 screen, drawn as the picture it has reached, untinted, stretched over the square scaled
//   to the real screen.
// - Each film decodes on its own, so two playing at once (a page's two map previews) each keep
//   their place. Their sound is not played: the menus open every film silent.
//
// ge:summary A hosted Quake III Arena module's .roq films: opened by name, stepped by the clock
// ge:keywords film cinematic roq play-cinematic run-cinematic draw-cinematic set-extents
// ge:keywords menu-film team-arena mpintro hosted-module loop
// ge:skill gen3 quakec ui
// ge:test tests/gen3_films_test.cpp
#pragma once

#include <array>
#include <cstdint>
#include <functional>
#include <string>
#include <string_view>

#include "gen3/roq.hpp"
#include "ui/image.hpp"

namespace ge::gen3 {

inline constexpr int kFilmSlots = 16;
inline constexpr int32_t kFilmLoop = 2;  // the opening bit that makes a film start over

// A film's state as the module numbers it.
enum class FilmState : uint8_t { idle = 0, playing = 1, ended = 2 };

struct Film {
  std::string path;   // the file it was opened from; empty: the slot is free
  std::string store;  // the file, which `roq` reads from
  Roq roq;
  RoqFrame frame;
  int64_t shown = -1;  // the picture last decoded, counted from the film's first
  int32_t start_ms = 0;
  bool loop = false, ended = false;
  float x = 0, y = 0, w = 0, h = 0;  // its square in the 640 by 480 screen
  ge::ui::Image image;               // the picture it has reached
};

struct Films {
  std::array<Film, kFilmSlots> slots;
};

using FilmRead = std::function<bool(std::string_view path, std::string& bytes)>;

// The file a film's name opens.
std::string film_path(std::string_view name);

// A film opened at wall-clock `now_ms` in the square x, y, w, h; its handle, or -1.
int32_t film_play(Films& films, const FilmRead& read, std::string_view name, int32_t x, int32_t y,
                  int32_t w, int32_t h, int32_t bits, int32_t now_ms);
// The film stopped and its slot freed; always `ended`.
FilmState film_stop(Films& films, int32_t handle);
// The film stepped to `now_ms`.
FilmState film_run(Films& films, int32_t handle, int32_t now_ms);
void film_place(Films& films, int32_t handle, int32_t x, int32_t y, int32_t w, int32_t h);
// The picture a playing film shows, or null (no such film, ended, nothing decoded yet).
const ge::ui::Image* film_picture(const Films& films, int32_t handle);

}  // namespace ge::gen3
