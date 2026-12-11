// FILMS ON A MAP'S SURFACES: a material that plays a video (`videoMap`, a Team Arena arena's
// screens) shows the film's frames on its surfaces, looping, at its own frame rate by the
// frame's clock. The material scene gives each film a picture row (`ba::SceneVideo`) made from
// its first frame, which the picture source answers (`film_first_frame`); each frame the films
// are stepped to the clock and the frame they reach written over their picture.
//
//   source answers "*.roq" with film_first_frame(files, name, &image);
//   open_world_films(films, files, scene);                        // after the scene is built
//   play_world_films(device, films, draw, scene.look, seconds);   // each frame, before its draw
//
// ge:summary A map's films: the videos its materials play, stepped by the clock onto their pictures
// ge:keywords world-films videomap video film roq screen jumbotron material-video loop
// ge:keywords film_first_frame open_world_films play_world_films show_video_frame team-arena
// ge:skill render classic
// ge:test tests/shooters_edge_world_films_test.cpp
#pragma once

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

#include "assets/image.hpp"
#include "brush/app/material_draw.hpp"
#include "brush/app/material_scene.hpp"
#include "gpu/device.hpp"
#include "shooters_edge/classic/content/roq.hpp"
#include "shooters_edge/client/files.hpp"

namespace shooters_edge::client {

// One film a material plays, as it runs.
struct WorldFilm {
  std::string name;
  uint32_t picture = 0;
  std::vector<uint8_t> store;  // the file, which `roq` reads from
  ge::classic::content::Roq roq;
  ge::classic::content::RoqFrame frame;
  int64_t shown = -1;  // the frame last decoded, counted from the film's first
  int64_t count = 0;   // its frames, once it has run to its end once (0: not known yet)
  bool broken = false;
};

struct WorldFilms {
  std::vector<WorldFilm> films;
};

// The file a material's video name opens: a bare name lies in the films' folder.
std::string film_path(std::string_view name);

// The first frame of the film `name` names, as a picture, or false.
bool film_first_frame(const SearchPath& files, std::string_view name, ge::assets::Image* out);

// The films of `scene`'s videos, each at its start.
void open_world_films(WorldFilms& films, const SearchPath& files,
                      const ge::brush::app::MaterialScene& scene);

// The frame each film shows at `seconds` (looping): `film`'s number of it.
int64_t film_frame_at(const WorldFilm& film, double seconds);

// Each film stepped to `seconds`, its frame written over its picture in `draw` when it moved.
void play_world_films(ge::gpu::Device& device, WorldFilms& films,
                      ge::brush::app::MaterialDraw& draw, const ge::brush::app::MaterialLook& look,
                      double seconds);

// Step `film` to frame `target` (from its start again when `target` is behind it); false when it
// cannot reach it (damaged).
bool step_film(WorldFilm& film, int64_t target);

}  // namespace shooters_edge::client
