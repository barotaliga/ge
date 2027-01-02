// The practice hall and its film (practice.hpp).
//
// ge:summary The practice hall's floor, door, sounds and figure, and the film played in it
// ge:keywords movie practice stage floor door figure sample-film
// ge:skill movie
// ge:test tests/movie_plan_test.cpp
#include "movie/practice.hpp"

#include <algorithm>
#include <cmath>

#include "core/libm/libm.hpp"
#include "core/math.hpp"
#include "movie/footage.hpp"

namespace ge::movie {
namespace {

constexpr double kWall = 320, kDoor0 = 160, kDoor1 = 240;

bool through_wall(const Vec3& a, const Vec3& b, double* at) {
  if ((a.x < kWall) == (b.x < kWall)) return false;
  const double t = (kWall - a.x) / (b.x - a.x), z = a.z + (b.z - a.z) * t;
  *at = t;
  return z < kDoor0 || z > kDoor1;
}

constexpr std::string_view kFilm = R"(# A short film in the practice hall.
movie "Night watch"
by "the practice hall"
game practice
map hall
picture 2.39

mark lamp 80 200 0
mark door 320 200 0
mark table 520 120 0 facing 180
mark stairs 610 330 0 facing 200

actor rook figure guard at lamp facing 0
actor knox figure guard at table
prop crate model crate at 560 60 0

camera wide at 40 40 120 looks at rook lens 24
camera low at 420 40 40 looks at knox lens 50 aperture 2
camera chase behind rook 110 up 24 side 30
camera close at 400 80 60 looks at rook and knox lens 24 handheld 0.6

scene "The round"
  fade in over 0.5 meanwhile
  cut to wide
  title "Night watch" for 1.5 meanwhile
  wide pushes in 50 over 3
  rook walks to door
  cut to chase
  rook walks to 440 200 0
  knox looks at rook
  cut to close
  rook looks at knox
  rook raises an eyebrow
  rook says "Did you hear that?" voice rook-01.wav
  knox says "It is only the lift. It has done that every night since they put it in, and nobody has ever come up in it." 
  effect explosion at stairs
  close shakes 0.8 for 0.7 meanwhile
  cut to low
  low dolly zooms to 0.45 over 1.5
  knox looks at stairs
  knox looks scared over 0.2
  wait 1.5
  together
    rook runs to stairs
    knox plays wave
    low focuses on rook over 1
    low looks at rook over 1
  end
  rook fires at knox
  knox plays fall and stays
  fade out over 1
)";

constexpr std::string_view kCuts = R"(# A frag movie cut from the practice hall's recording.
movie "Round and round"
demo first round.demo
picture 16 to 9

player ada "Ada"
player bo "Bo"

mark corner 40 40 90
camera high at corner looks at ada and bo lens 20
camera chase behind ada 110 up 26 lens 28
camera slow at 320 200 40 looks at bo lens 40 aperture 2.8

scene "The chase" from first 0:02 to 0:06
  music theme.flac volume 0.7
  cut to chase
  at 2 cut to eyes of ada
  on 0:05 cut to high
scene "The catch" from first 0:12 to 0:15
  cut to slow
  on 0:13 speed to 0.25 over 0.3
  slow moves to 200 200 60 over 4
  slow looks at ada over 3
  title "Caught" for 2
  on 0:14.5 speed to 1 over 0.2
  on 0:14 slow orbits bo 60 over 2
scene "Again" from first 0:03 to 0:05 at speed 0.5
  cut to high
  high zooms to 2 over 3
)";

constexpr std::string_view kPages =
    R"(# Pages, titles and transitions round the practice hall's recording.
movie "At home"
demo first round.demo
player ada "Ada"
actor rook figure guard at 0 0 0
camera high at 40 40 90 looks at ada lens 20
titles font square colour gold

page "Opening" over 101c28
  rook shown at 0.76 0.52 size 0.8 turned 60 turning -12
  together
    rook plays run for 4
    title "The practice hall" at 0.32 0.42 size 0.085 comes sliding right goes fading for 4
    at 1 title "presents" at 0.32 0.56 size 0.06 colour white font typewriter comes typing for 3
  end
page "Chapter one" over black with black 1
  title "At home" size 0.16 font gothic colour e0d8c0 comes growing 0.8 for 2.5
scene "The chase" from first 0:02 to 0:05 with dissolve 1
  cut to high
page "Card" over 7a1f18 with wipe left 0.8
  title "Meanwhile," "in the same hall" for 2
scene "The catch" from first 0:12 to 0:14 with flash
page "The end" over black with dissolve 0.6
  credits over 6 colour white
    "Directed by" "Rook"
    "Filmed by" "Knox"
    ""
    "Nobody was hurt."
  end
)";

void practice_recording(Footage& f) {
  f.map = "hall";
  f.seconds = 20;
  f.events = {{4.5, "Ada caught Bo at the door"}, {13, "Bo fell"}};
  f.players = {{"Ada", 22, {}}, {"Bo", 22, {}}};
  // Ada shoots across the hall at 0:13; the ball she throws at 0:17 comes down on the far side.
  f.flights = {{"rocket", 0, {}}, {"grenade", 0, {}}};
  for (int i = 0; i <= 24; i++)
    f.flights[0].frames.push_back({13 + i / 30.0, {120 + 20.0 * i, 40, 200}});
  for (int i = 0; i <= 40; i++) {
    const double t = i / 30.0;
    f.flights[1].frames.push_back({17 + t, {120 + 300 * t, 24 + 533 * t - 400 * t * t, 120}});
  }
  for (int i = 0; i <= 20 * 30; i++) {
    const double t = i / 30.0;
    for (int k = 0; k < 2; k++) {
      const double a = t * 1.3 + (k ? 0.9 : 0) + (k && t > 9 ? 2.0 : 0);
      Taken p;
      p.at_s = t;
      p.pos = {320 + 180 * core::libm::sin(a), 24, 200 + 120 * core::libm::cos(a)};
      p.yaw = core::libm::atan2(180 * core::libm::cos(a), -120 * core::libm::sin(a));
      f.players[size_t(k)].frames.push_back(p);
    }
  }
}

}  // namespace

std::string_view practice_cuts() { return kCuts; }
std::string_view practice_pages() { return kPages; }
std::string_view practice_film() { return kFilm; }

double practice_floor(double x, double z) {
  if (z < 260 || x < 540) return 0;
  return std::min(24.0, 8.0 * (1 + std::floor((x - 540) / 16)));
}

bool practice_above(const MapAsk& ask, overview::Picture& out) {
  const overview::Frame fr = overview::frame_for(ask.lo, ask.hi, ask.px);
  overview::Floors floors = overview::empty_floors(fr, 2);
  for (int j = 0; j < floors.h; j++)
    for (int i = 0; i < floors.w; i++) {
      const double x = fr.lo[0] + ((i + 0.5) / floors.ss - fr.pad) / fr.scale;
      const double y = fr.hi[1] - ((j + 0.5) / floors.ss - fr.pad) / fr.scale;
      const bool wall = std::fabs(x - kWall) < 6 && (y < kDoor0 || y > kDoor1);
      if (x < 0 || x > 640 || y < 0 || y > 400 || wall) continue;
      const size_t at = size_t(j) * size_t(floors.w) + size_t(i);
      floors.top[at] = static_cast<float>(practice_floor(x, y));
      floors.rgb[at * 3] = 0.52f, floors.rgb[at * 3 + 1] = 0.5f, floors.rgb[at * 3 + 2] = 0.46f;
    }
  overview::picture_from_floors(floors, fr, &out);
  return true;
}

// Somebody's run through the door with a jump over nothing in the next room.
std::string_view practice_motion() {
  return R"(ge-motion 1
map hall
0    120 200 0   0   0
0.4  200 200 0   0   0
1.4  400 200 0   0   0
1.6  440 200 0   0  10  air
1.85 490 200 26  0  10  air
2.1  540 200 0  40   0
2.5  560 216 0  90   0  fires
3.3  560 216 0  90   0
)";
}

Stage practice_stage() {
  Stage s;
  s.axes = Axes::z_up;
  s.unit_m = 1.0 / 32;
  Figure f;
  f.name = "guard";
  f.clips = {{"stand", 2, true},  {"walk", 0.8, true},  {"run", 0.6, true},
             {"talk", 1.1, true}, {"wave", 1.4, false}, {"fall", 0.9, false}};
  f.idle = "stand";
  f.talk = "talk";
  f.walk = {"walk", 60, 80};
  f.run = {"run", 110, 200};
  f.eyes = 52;
  f.deaths = {"fall"};
  f.limp = f.gibs = true;
  f.face = f.limbs = true;
  s.figures = {f};
  s.sounds = {"bell.wav"};
  s.effects = {{"explosion", 0.8, 0}, {"rocket", 5, 900}};
  s.things = {"torch", "shotgun"};
  s.stand = [](const Vec3& at) { return Vec3{at.x, practice_floor(at.x, at.z), at.z}; };
  s.way = [](const Vec3& a, const Vec3& b, std::vector<Vec3>& way) {
    double t = 0;
    way = {a};
    if (through_wall(a, b, &t)) way.push_back({kWall, 0, (kDoor0 + kDoor1) / 2});
    way.push_back(b);
    return true;
  };
  s.clear = [](const Vec3& a, const Vec3& b, const Footage*) {
    double t = 1;
    return through_wall(a, b, &t) ? t : 1.0;
  };
  s.sound_length = [](std::string_view file, Loudness* loud) {
    if (file == "theme.flac") return 60.0;
    if (file != "rook-01.wav") return -1.0;
    if (loud) {
      loud->per_second = 10;
      loud->levels = {0, 0.8f, 0.3f, 0.9f, 0.2f, 0.7f, 0.9f, 0.4f, 0.6f, 0.1f, 0, 0, 0};
    }
    return 1.3;
  };
  s.text = [](const std::string& file, std::string& text) {
    if (file != "run.motion") return false;
    text = practice_motion();
    return true;
  };
  s.footage = [](const std::string& file, Footage& shot, std::string& error) {
    if (file != "round.demo") {
      error = "there is no such file";
      return false;
    }
    practice_recording(shot);
    return true;
  };
  return s;
}

}  // namespace ge::movie
