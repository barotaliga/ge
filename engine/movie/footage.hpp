// FOOTAGE: a recording (a demo) a film cuts from. The game reads its recording once and hands over
// who was in it and where each stood and looked, frame by frame; the film then asks for anyone at
// any moment, so its own cameras can follow, circle and look at them. The game draws the recording
// itself, at the moment and the speed a film's moment names (moment.hpp's `Source`).
//
// THE CLOCK (`Stretch`): a scene plays a stretch of a recording, at a speed that may change as it
// goes (`speed to 0.25 over 0.5`). Film time to the recording's time is worked out in closed form,
// and back, so a line may be placed by either clock.
//
// ge:summary A recording a film cuts from: its players' places by time, the clock of slow motion
// ge:keywords movie footage recording demo frag-movie player track slow-motion speed clock stretch
// ge:skill movie
// ge:test tests/movie_footage_test.cpp
#pragma once

#include <string>
#include <string_view>
#include <vector>

#include "core/quat.hpp"

namespace ge::movie {

using core::Vec3;

// One frame of a player, on the recording's clock, in the engine's axes.
struct Taken {
  double at_s = 0;
  Vec3 pos{0, 0, 0};          // the game's own origin of a player
  double yaw = 0, pitch = 0;  // where they look; pitch up is positive
  bool there = true;          // in the world: false while dead, watching or gone
  double way = 0;             // the yaw of the way they go, kept as they stop (`find_ways`)
};

struct FootagePlayer {
  std::string name;  // as read, without colours
  double eyes = 22;  // over its place, units
  std::vector<Taken> frames;
  // The recording does not say where they look (some do not, of whoever made them): `find_ways`
  // turned them the way they go.
  bool guessed = false;
};

// Something worth a scene in a recording, in the game's words: "Ada killed Bo with a rocket in the
// air", "Bo took the quad".
struct FootageEvent {
  double at_s = 0;
  std::string what;
};

// Something shot: a rocket, a grenade, a nail, from when it is first seen until it is gone.
struct FootageFlight {
  std::string what;  // "rocket", in the game's words
  int by = -1;       // who shot it, in `players`; -1: not known
  struct At {
    double at_s = 0;
    Vec3 pos{0, 0, 0};
  };
  std::vector<At> frames;
};

struct Footage {
  std::string name, file, map;
  double seconds = 0;
  std::vector<FootagePlayer> players;
  std::vector<FootageEvent> events;    // in order; may be left empty
  std::vector<FootageFlight> flights;  // the same

  // By name in any case, or by number (`#3`, from 1); -1: nobody.
  int player(std::string_view named) const;
};

// Where a player was, between two frames too; a leap (a teleporter, a new life) is not drawn out.
// It was moved there, it did not run: a teleporter, or back from the dead somewhere else.
bool leapt(const Taken& from, const Taken& to);
// Works out `Taken::way`, and turns whoever never turns in the whole recording that way.
void find_ways(FootagePlayer& player);
Taken taken_at(const FootagePlayer& player, double at_s);

// A scene's piece of a recording.
struct Stretch {
  int footage = 0;
  double from_s = 0, to_s = 0;  // of the film
  double start = 0;             // of the recording
  struct Pace {
    double from_s = 0, to_s = 0;  // the change begins and is done
    double from = 1, to = 1;      // the recording's seconds a second
  };
  std::vector<Pace> paces;  // the first at `from_s`

  double at(double film_s) const;     // the recording's time
  double speed(double film_s) const;  // how fast it runs then
  double film(double at) const;       // the film's time
};

}  // namespace ge::movie
