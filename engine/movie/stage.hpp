// WHAT THE GAME ANSWERS A FILM: which figures it has and what each can do, where feet stand on its
// map and how to walk from one place to another, how long a sound is. The film's timeline
// (movie/plan.hpp) is worked out from these once; after that a moment is asked of the timeline
// alone.
//
// AXES. A film's file counts as its game does (`Axes`: the height last, or in the middle). Inside
// the engine every place is x, HEIGHT, z and every yaw is 0 along +z and turns toward +x
// (engine/core/math.hpp); `to_engine`, `to_file`, `yaw_of` and `degrees_of` are the one place that
// turns one into the other. Lengths stay the game's units everywhere; `unit_m` says how many metres
// one is, for a lens.
//
// ge:summary What a game tells a film: its figures and their clips, footing, ways, sound lengths
// ge:keywords movie film stage figure clip animation stride ground way path axes z-up unit
// ge:keywords to_engine to_file degrees_of voice-length envelope
// ge:skill movie
// ge:test tests/movie_plan_test.cpp
#pragma once

#include <cstdint>
#include <functional>
#include <string>
#include <string_view>
#include <vector>

#include "core/quat.hpp"

namespace ge::movie {

using core::Vec3;

enum class Axes : uint8_t { y_up, z_up };

Vec3 to_engine(Axes axes, const Vec3& file);
Vec3 to_file(Axes axes, const Vec3& engine);
// A file's yaw in degrees (z_up: 0 along +x, growing toward +y) as the engine's, and back.
double yaw_of(Axes axes, double degrees);
double degrees_of(Axes axes, double yaw);

struct Clip {
  std::string name;
  double seconds = 1;
  bool loops = false;
};

// A figure's walk or run: the clip, how far its feet carry it in one round, its usual speed.
struct Gait {
  std::string clip;
  double stride = 0;  // units a round; 0: the clip runs at its own pace
  double speed = 0;   // units a second
};

struct Figure {
  std::string name;
  std::vector<Clip> clips;
  std::string idle;  // the clip it stands in
  std::string talk;  // the one it speaks in; "" goes on standing
  std::string air;   // the one it is in the air with; "" as it stands
  Gait walk, run;
  double eyes = 0;  // its eyes over its place, units
  // How it can die: its death animations; as a limp body (engine/ragdoll); blown to pieces.
  std::vector<std::string> deaths;
  bool limp = false, gibs = false;
  bool face = false;        // it has one that moves: drawn by ActorMoment::face
  bool limbs = false;       // its joints bend: ActorMoment::limbs
  bool upper_free = false;  // the body can do one thing while the legs do another

  int clip(std::string_view named) const;  // -1: none
};

// A voice's loudness, 0..1, `per_second` values a second: what a mouth moves by.
struct Loudness {
  std::vector<float> levels;
  double per_second = 60;
};

// Something the game can show at a place: an explosion, blood, a rocket on its way.
struct Effect {
  std::string name;
  double seconds = 1;  // how long it lasts
  double speed = 0;    // one that flies: its usual speed, units a second
};

struct Footage;  // footage.hpp

struct Stage {
  Axes axes = Axes::z_up;
  double unit_m = 1.0 / 32;
  double gravity = 800;  // units a second a second: what a jump or a throw falls by
  std::vector<Figure> figures;
  std::vector<Effect> effects;
  std::vector<std::string> things;  // what an actor can hold; empty: anything

  // For whoever writes a film (`movie_has`): the files a film may name. All may be left empty.
  std::vector<std::string> maps, models, sounds;

  // Every one may be left out. Places are the engine's (x, height, z).
  // Where a body standing nearest to `at` is; without it, `at` itself.
  std::function<Vec3(const Vec3& at)> stand;
  // The corners of a way on foot from `a` to `b`, both ends in it; false when there is none.
  // Without it, or when it fails, the actor goes straight.
  std::function<bool(const Vec3& a, const Vec3& b, std::vector<Vec3>& way)> way;
  // The open share (0..1) of a line: a following camera stays this side of a wall. Whose walls: the
  // map `footage` was taken on, or the film's own when null, whichever was drawn last.
  std::function<double(const Vec3& from, const Vec3& to, const Footage* footage)> clear;
  // A sound file's length in seconds, negative when there is none; a voice's loudness into
  // `loudness` when it is given.
  std::function<double(std::string_view file, Loudness* loudness)> sound_length;

  // A text file of the film's or the game's (a movement); false when there is none.
  std::function<bool(const std::string& file, std::string& text)> text;

  // A recording read through: its map, its length and its players (footage.hpp). False with the
  // reason. A film with no `demo` needs none.
  std::function<bool(const std::string& file, Footage& footage, std::string& error)> footage;
  // How tall a model of an actor's or a prop's stands, units, for a page; without it, a figure's by
  // its eyes and a prop as a crate.
  std::function<double(std::string_view figure, std::string_view model)> tall;
  const Figure* figure(std::string_view named) const;
  const Effect* effect(std::string_view named) const;
};

}  // namespace ge::movie
