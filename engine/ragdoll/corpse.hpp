// A BODY THAT HAS DIED: every part of a physique (engine/ragdoll/physique.hpp) as a solid with its
// own place, turn and speed, held together by its joints, with muscles that still hold for a while
// and joints that tear. The game makes one from the pose its creature died in, strikes it with the
// killing blow, and steps it through its world; the mesh follows the parts
// (engine/ragdoll/hide.hpp).
//
// THE STEP (corpse_step.cpp, corpse_solve.cpp). Each step is cut into small ones, and in each the
// parts move freely, then every joint, range and touch is put right once, and the speeds are what
// the parts then did. That is the whole trick to a body with no wobble: a joint is as stiff as the
// steps are small, nothing is a spring, and what a solid keeps (its spin, its weight at the hip
// and not at the ankle) it keeps by itself. From the blow on its energy only falls (`energy`).
//
// PIECES. A torn joint is only a joint no longer held. Both sides stay in the same corpse, so an
// arm that comes off keeps its elbow and its wrist, and a body in five pieces costs what it did in
// one. Each piece (`island`) rests and wakes by itself.
//
// WHAT THE GAME HEARS. `Corpse::events` lists what happened in the last step: a joint tore, a part
// hit something hard, a piece came to rest. Sounds, blood and decals hang on those.
//
// ge:summary A dead body as jointed solids: made from a pose, struck, stepped, torn, resting
// ge:keywords ragdoll corpse limp body death blow strike step joint tear gib island rest event
// ge:keywords rigid-body substep contact friction muscle nerve
// ge:skill assets
// ge:test tests/ragdoll_corpse_test.cpp
#pragma once

#include <array>
#include <cstdint>
#include <span>

#include "core/prng.hpp"
#include "ragdoll/nerves.hpp"
#include "ragdoll/physique.hpp"
#include "ragdoll/world.hpp"

namespace ge::ragdoll {

inline constexpr int32_t kMaxPairs = 40;
inline constexpr int32_t kMaxEvents = 24;

// Where a part is: its centre and its frame.
struct Placed {
  Quat q{0, 0, 0, 1};
  Vec3 p{0, 0, 0};
};

struct FleshPart {
  Placed at;
  Vec3 v{0, 0, 0};  // its centre's speed
  Vec3 w{0, 0, 0};  // its spin, world axes, rad/s
};

struct Joint {
  bool torn = false;
  bool hanging = false;           // torn but for a strip of skin: any angle, little strength
  double wear = 0;                // 0 whole .. 1 nothing left to tear
  std::array<double, 3> angle{};  // flex, side, twist now
  std::array<double, 3> spare_lo{}, spare_hi{};  // how far past its range the death pose had it
  double over = 0;                               // how far past its range it was left, radians
  double pull = 0;  // the impulse it carried in the last step, of mass 1
};

struct Touch {
  bool on = false;
  Vec3 at{0, 0, 0};  // where the ball's centre stops
  Vec3 normal{0, 1, 0};
  double sunk = 0;  // how far inside it the ball was found; it is let out slowly
  int32_t age = 0;  // steps since a sweep confirmed it
};

struct Event {
  enum Kind : uint8_t { tore, landed, rested, let_go, opened } kind = tore;
  int32_t part = -1;  // the part below a torn joint; the part that landed
  Vec3 at{0, 0, 0};
  Vec3 normal{0, 1, 0};
  double speed = 0;
};

struct CorpseSettings {
  Vec3 gravity{0, -800, 0};
  double grip = 0.75;  // friction of flesh on the ground
  int32_t substeps = 8;
  double rest_speed = 0.025;  // heights/s, the mean under which a piece counts as still
  double rest_s = 0.35;       // for this long
};

// The killing blow, or any blow a dead body takes.
struct Blow {
  enum Kind : uint8_t {
    round,  // a bullet, a nail: a point
    shot,   // pellets: a point, wider
    blade,  // an axe, a chainsaw, claws
    beam,   // lightning, a rail: through and through
    blast,  // from `at` outward: every part by the side it shows
    fall,   // no blow: a fall, drowning, bleeding out
  } kind = round;
  Vec3 at{0, 0, 0};    // where it struck; a blast's centre
  Vec3 push{0, 0, 0};  // the speed it gives a whole body (mass 1); a blast's only its size
  double reach = 0;    // a blast's radius; 0: two body heights
  double harm = 0;     // what it does to the joints near it, 0..1 (an axe much, a nail little)
  int32_t part = -1;   // the part it struck; -1: the nearest to `at`
};

struct Corpse {
  const Physique* body = nullptr;  // outlives the corpse
  int32_t parts = 0;
  double height = 0;
  std::array<FleshPart, kMostParts> part;
  std::array<Joint, kMostParts> joint;  // to each part's parent
  std::array<std::array<Touch, 2>, size_t{kMostParts} * kPartBalls> touch;
  std::array<Vec3, size_t{kMostParts} * kPartBalls> clear{};  // where each ball last was outside
  std::array<Vec3, kMostParts> clear_p{};                     // and each part's centre
  std::array<bool, kMostParts> touching{};                    // some ball of it bears on something
  std::array<double, kMostParts> landed_at{};                 // when it last hit hard
  std::array<int32_t, kMostParts> island{};                   // the root part of its piece
  std::array<bool, kMostParts> down{};                        // by island root: its trunk lies
  std::array<double, kMostParts> lain_s{};                    // by island root: how long down
  std::array<double, kMostParts> still_s{};                   // by island root: how long still
  std::array<bool, kMostParts> asleep{};                      // by island root
  int32_t pairs = 0;                                          // parts that may meet each other
  std::array<std::array<uint8_t, 2>, kMaxPairs> pair{};
  std::array<double, kMaxPairs> pair_spare{};  // the overlap they died with
  std::array<bool, kMaxPairs> pair_near{};     // near enough to meet this step
  Nerves nerves;
  core::Rng rng{1};
  double time = 0;
  int32_t steps = 0;
  int32_t events_n = 0;     // since the step before the last one ended, blows' among them
  bool lying = false;       // every piece is borne and slow: fewer small steps do
  bool arched = false;      // it has just landed, its trunk still off the ground
  bool squats = false;      // its folded legs hold its trunk up
  double squat_s = 0;       // how long they have
  Vec3 squat_way{0, 0, 0};  // and the way he is tipped
  int32_t told = 0;         // how many of them the last step left
  std::array<Event, kMaxEvents> events;
};

// A corpse of `body` in the pose `now`, which it reached from `before` over `dt` s (the parts'
// speeds; an empty `before` or dt 0 is none), the whole of it moving at `velocity`.
Corpse make_corpse(const Physique& body, std::span<const Placed> now,
                   std::span<const Placed> before, double dt, const Vec3& velocity, uint32_t seed);

// A blow: its push spread over the parts from where it landed, the joints near it worn, and those
// it was too much for torn. The first one a corpse takes also decides how it dies (nerves.hpp).
void strike(Corpse& c, const Blow& blow);

// The body torn open where it stands with `force` (heights/s): 1 takes a limb or two off, 6
// leaves nothing joined. For a game whose rules say the creature is gibbed. Centre `at`.
void burst(Corpse& c, const Vec3& at, const Vec3& push, double force);

// The joint above `part` torn through; or torn but for a strip of skin, which then holds it.
void tear(Corpse& c, int32_t part);
void hang(Corpse& c, int32_t part);

void step_corpse(Corpse& c, const World& world, const CorpseSettings& settings, double dt);

// Every piece at rest.
bool resting(const Corpse& c);
// Wakes the whole body (the floor moved, something ran into it).
void wake(Corpse& c);

// How fast the body's own parts and pieces move: kinetic energy, per unit of mass, heights^2/s^2.
double liveliness(const Corpse& c);

// All the energy it has, its speed and its height over the world's origin, as a share of its
// weight times its height. After the blow it only ever falls: a step that raises it is a bug,
// unless `squats` says the body was tipped over.
double energy(const Corpse& c, const Vec3& gravity);

}  // namespace ge::ragdoll
