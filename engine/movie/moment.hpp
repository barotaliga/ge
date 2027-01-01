// ONE MOMENT OF A FILM, worked out from its timeline (movie/plan.hpp) and the time alone: every
// actor's place, turn, look, animation and mouth; the camera with its lens; the words on the
// picture. The game draws it as it draws a recording's frame. Nothing is kept between two moments,
// so 0:40 shows the same picture whether it was played to, jumped to or come to backwards.
//
// THE LENS is a real one: a focal length over a sensor gives the field of view, and the focus
// distance and the aperture give the blur (`Moment::blur`, what engine/render/dof.hpp takes): with
// a long lens wide open only the one in focus is sharp.
//
// ge:summary A film's moment as a pure function of time: actors, clips, camera, lens blur, words
// ge:keywords movie film moment frame pose actor camera lens depth-of-field focal-length aperture
// ge:keywords faced facing look_pitch
// ge:keywords dolly-zoom vertigo moment_at mouth gait clip-mix subtitle letterbox fade
// ge:skill movie
// ge:test tests/movie_moment_test.cpp
#pragma once

#include <vector>

#include "camera/pose.hpp"
#include "movie/plan.hpp"

namespace ge::movie {

// A clip and how far into it: `last_s` of `last` still shows by `last_share` (a change of
// animation runs over a few frames).
struct Playing {
  int clip = -1;  // -1: the figure has none
  double at_s = 0;
  int last = -1;
  double last_s = 0;
  double last_share = 0;
};

struct ActorMoment {
  int actor = 0;
  Vec3 pos{0, 0, 0};
  Vec3 vel{0, 0, 0};    // units a second of the world's
  double yaw = 0;       // the body's
  double look_yaw = 0;  // the head's, held to what a neck does
  double look_pitch = 0;
  Playing legs, upper;  // the same but on a figure whose body is free of its legs
  bool moving = false;
  // Dead for `dead_s` of the world's seconds, `legs` the pose it died in when it is limp or gibbed:
  // the game draws that body, or the pieces, as they are so long after `dead->pos` and `dead->vel`.
  const Death* dead = nullptr;
  double dead_s = 0;
  bool speaking = false;
  double mouth = 0;                  // 0 shut .. 1
  face::Expression face;             // all of it, the mouth's speech too (Figure::face)
  std::vector<ragdoll::Bent> limbs;  // over what its animation does (Figure::limbs); often none
  const std::string* holds;          // never null
};

// A player of the recording whom the film turns (`ada looks up 20`), or whose recording does not
// say where they look: the game draws them so, body, weapon and view, in place of what it read.
struct Faced {
  int player = 0;  // Footage::players
  double yaw = 0, pitch = 0;
};

// A player of the recording whose face or limbs the film moves.
struct Made {
  int player = 0;  // Footage::players
  face::Expression face;
  std::vector<ragdoll::Bent> limbs;
};

struct Lens {
  double mm = 35;       // the focal length the picture is seen through
  double aperture = 0;  // 0: everything sharp
  double focus = 0;     // units
  double open = 1;      // how much of a following camera's distance the walls leave it
};

// A happening (plan.hpp) that is under way.
struct Under {
  const Happening* what = nullptr;
  double age_s = 0;   // the world's seconds: slowed with it
  Vec3 pos{0, 0, 0};  // where it is now: its place, or how far it has flown
  Vec3 vel{0, 0, 0};  // of one that flies: its nose points that way
};

// The recording to show: which, when and how fast it runs. A film cuts back and to other
// recordings, so a time may be before the last one asked for.
struct Source {
  const Footage* footage = nullptr;  // null: the stage's own world
  int index = -1;
  double at_s = 0, speed = 1;
};

// Something flat on the picture as it is now (words.hpp draws it).
struct Flat {
  const Block* block = nullptr;
  double alpha = 1, scale = 1;
  double dx = 0, dy = 0;  // off its place, over the picture's width and height
  double letters = 1;     // the share of its letters typed
};

// A scene coming in over the last picture of the one before.
struct Joined {
  Turn turn = Turn::cut;  // `cut`: none under way
  double share = 0;       // of a dissolve or a wipe: how much of the new one shows
};

struct Moment {
  double t = 0;
  std::vector<ActorMoment> actors;  // those that are there
  std::vector<Faced> faced;
  std::vector<Made> made;
  int shot = 0;    // Plan::shots
  int camera = 0;  // -1: through the eyes of
  int eyes = -1;   // this actor; -1 too: a page as it lies
  Source source;
  // The staged world's clock and how fast it runs (a scene's `speed to`): what the game itself
  // keeps going, a trail or smoke, goes by it.
  double world_s = 0, pace = 1;
  // A page: no world is drawn, only `actors` over its colour or picture. With no actors on it the
  // game draws nothing at all (words.hpp fills it).
  const Page* page = nullptr;
  // The next recording the film goes to, for a game to load behind what is up now; and in how long.
  Source next;
  double next_in_s = 0;
  camera::Pose pose;    // the eye in units
  camera::Pose steady;  // the same without the hand that holds it and its shakes
  Lens lens;
  double blur = 0;   // the widest circle, DofSettings::strength
  double fade = 0;   // 1: black
  double white = 0;  // 1: white
  Joined join;
  double picture = 0;                  // width over height; 0: the window's
  std::vector<Under> under;            // effects, shots and the map's own things
  std::vector<const Subtitle*> words;  // up now, the oldest first
  std::vector<Flat> flats;             // the same
};

Moment moment_at(const Plan& plan, double t);

// The pieces, for an editor and the lab.
Vec3 actor_place(const Plan& plan, int actor, double t);
double actor_yaw(const Plan& plan, int actor, double t);
camera::Pose camera_pose(const Plan& plan, int camera, double t, Lens* lens = nullptr,
                         camera::Pose* steady = nullptr);
// The strength of the blur a lens gives something far behind its focus (render/dof.hpp).
double lens_blur(const Lens& lens, double unit_m, double sensor_mm);

}  // namespace ge::movie
