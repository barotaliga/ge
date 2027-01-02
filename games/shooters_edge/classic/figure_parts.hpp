// A FIGURE OF THREE PARTS JOINED INTO ONE, for a classic window that draws a player as one model
// stepping through its frames (classic remix's `cr_player q3` in Quake's and Quake II's windows):
// the third family's figure (legs, torso, head, each its own model, the torso hung on the legs'
// `tag_torso`, the head on the torso's `tag_head`, the legs and the torso each playing a clip of
// their own from the figure's animation table) baked into runs of whole-body frames.
//
//   content::OpenedModel joined;
//   if (ge::classic::figure_parts(files, "sarge", joined, error, &book)) ...
//
// - **The runs**, each named so the window's frame map knows its kind (classic/figure_frames.hpp):
//   `stand` (legs idle, torso standing), `run` (legs running, torso standing), `attack` (legs
//   idle, torso attacking), `jump` (legs jumping), and `deatha`, `deathb`, `deathc` (the three
//   deaths of the whole body). The part that drives a run (the torso in `attack`, the legs in the
//   rest) gives the run its length, at most `kMostRunFrames` (a longer clip is sampled evenly);
//   the other part plays its own clip round meanwhile.
// - **The place**: the legs stand at the figure's origin; the torso and the head hang on their
//   tags at the frames their parts stand on. No turn, lean or pitch: the window turns the whole.
// - **The pictures**: each part's skin file (`<part>_default.skin`) names its surfaces' pictures,
//   joined into one as classic/held_parts.hpp joins a weapon's.
//
// ge:summary A third-family figure (legs, torso, head) baked into one model of whole-body runs
// ge:keywords figure_parts q3-figure joined-figure cr_player remix tag_torso tag_head runs bake
// ge:keywords stand run attack jump death md3 third-family
// ge:skill classic morph
// ge:test tests/classic_held_parts_test.cpp
#pragma once

#include <string>
#include <string_view>
#include <vector>

#include "bsp/material.hpp"
#include "shooters_edge/classic/content/files.hpp"
#include "shooters_edge/classic/content/open.hpp"

namespace ge::classic {

// The most frames a baked run holds.
inline constexpr int kMostRunFrames = 16;
inline constexpr int kMostFilmFrames = 40;  // and one a film plays, smooth in a slow shot
struct Q3AnimTable;

// A figure asked for in full: in a skin of its own ("" its default), with a weapon in its hand (a
// model's file; "": none), and for a film, whose runs (`figure_runs`) are more and longer.
struct FigureBake {
  std::string model{}, skin{}, weapon{};
  bool film = false;
};
// A film's runs of a figure, known from its animation table with nothing baked.
struct FilmRun {
  std::string name{};
  int first = 0, count = 1;
  double seconds = 0;
  bool loops = false;
};
std::vector<FilmRun> figure_runs(const Q3AnimTable& table);

// The figure `model` ("sarge", in its default skin) baked into `out` (form morph, `skins[0]` the
// one picture; `book` the game's materials, or null). False with `error` empty when the files do
// not hold the figure, else with why it was not joined.
bool figure_parts(const content::SearchPath& files, std::string_view model,
                  content::OpenedModel& out, std::string& error,
                  const bsp::MaterialBook* book = nullptr);
bool figure_parts(const content::SearchPath& files, const FigureBake& bake,
                  content::OpenedModel& out, std::string& error,
                  const bsp::MaterialBook* book = nullptr);

}  // namespace ge::classic
