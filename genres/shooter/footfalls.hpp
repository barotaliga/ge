// A FOOT LANDED HERE: the steps of everybody on foot, one event each, whatever game they are from.
// The water rings where it happens (client/world_extras_steps.cpp); a print or a puff of dust would
// read the same list. A look only: it moves, sends and sounds nothing.
//
// The caller tells where each body stands and, when its figure has feet it can read
// (kits/morph/feet.hpp), where they are in the pose drawn; `step_footfalls` watches them from
// frame to frame:
// - **A step** is a foot that was lifted and is down again, while its owner moves over the ground.
//   So it falls where and when the drawn foot does, in any run or walk of any model.
// - **A foot's word from the game** (`told`) goes before the pose: a player looking out of his own
//   eyes sees no feet but hears his game's footsteps, so his steps fall with the sound.
// - **No feet to read** (a figure of another kind, a recording's player with no body), or feet the
//   pose keeps on the ground while he runs (one that fires as he goes, drawn standing): a person's
//   stride, a longer one the faster he goes, left and right in turn.
// - **On the ground** is the caller's word (`floor`), or a height that has not changed for a while
//   (a lift, a bridge the caller cannot see). In the air nothing steps, though a run plays on.
// - **A landing** brings every foot down at once, with the speed of the fall.
//
// ge:summary Steps as events: which foot landed where, how fast, off a pose, a sound or a stride
// ge:keywords footfall footfalls step footstep gait stride landing foot-landed step_footfalls
// ge:keywords water-ripples footprints dust left right
// ge:skill shooter
// ge:test tests/shooter_footfalls_test.cpp
#pragma once

#include <array>
#include <cstddef>
#include <span>
#include <vector>

namespace ge::shooter {

inline constexpr size_t kMostBodyFeet = 4;

// A foot in the pose drawn: where it is (world m, y up) and how far over where it stands.
struct BodyFoot {
  float at[3] = {0, 0, 0};
  float lift = 0;
};

struct WalkingBody {
  int id = 0;
  double at[3] = {0, 0, 0};  // the middle of where it stands (world m, y up)
  double height = 1.4;       // how tall it is, m
  double across = 0.2;       // how far apart a person's feet are, m (for a stride of our own)
  bool floor = false;        // there is floor right under it
  std::span<const BodyFoot> feet;
  bool person = false;  // without feet to read it strides as a person does
  int told = -1;        // the game's own count of its steps so far; -1: it says nothing
};

struct Footfall {
  int id = 0;
  double at[3] = {0, 0, 0};
  double speed = 0;        // m/s over the ground
  double fall = 0;         // m/s down: a landing's; 0 a step's
  double way[2] = {0, 0};  // the way it goes on the plan (x, z), of length 1; 0 standing
};

struct Footfalls {
  struct Track {
    int id = 0;
    bool seen = false;
    double t = 0;
    double at[3] = {0, 0, 0};
    double v[2] = {0, 0};  // m/s on the plan, eased
    double level_t = 0;    // since when its height has not changed
    double level = 0;      // that height
    double air_t = -1;     // since when it is in the air; -1: it stands
    double fall = 0;       // the fastest it came down since
    std::array<bool, kMostBodyFeet> up{};
    std::array<double, kMostBodyFeet> last{};  // when each last came down
    int told = -1;
    double told_t = -1e300;   // when the game last told a step
    double posed_t = -1e300;  // when a foot was last seen off the ground
    double stride = 0;        // the share of a stride of our own gone by
    int side = 1;             // the foot that comes down next: 1 left, -1 right
  };
  std::vector<Track> tracks;
};

// The feet that landed since the last call into `out` (emptied first). A body missing for a call is
// forgotten; one that jumped further than it can run is watched anew.
void step_footfalls(Footfalls& s, std::span<const WalkingBody> bodies, double t_s,
                    std::vector<Footfall>& out);
// Whether `id` stood on the ground at the last call.
bool on_foot(const Footfalls& s, int id);

}  // namespace ge::shooter
