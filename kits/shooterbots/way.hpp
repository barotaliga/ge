// THE WAY SEARCH. Given a start, a goal and what a sweep answers right now (way_level.hpp), it
// gives back the quickest list of paces between them, or none; no file is built for the map. It
// complements the nav
// graph (nav.hpp), which is built for a map beforehand and proven by the move: this one is for the
// places such a graph leaves out, for levels that have none, and for a level that doors, lifts and
// breakable walls have changed since.
//
// THE SEARCH (`WaySearch`) is the quickest way first, over places a memory keeps (way_memory.hpp)
// and legs felt out only when the search gets to them (way_look.hpp). Its measure is seconds. What
// is left is guessed by the straight line across the ground to the nearest side of the goal at his
// full run, which nothing beats, so the way found is the quickest there is by those measures. A
// hurt is worth more the less health he has (`kHurtSeconds` for all of it), and one that would kill
// him is no way: so the weak take the stairs, and jump where there are none. Time under water is
// counted along the way, and a dive longer than his breath is none.
//
// THE GOAL (`WayGoal`): his body touching a box (`touch`; a trigger's true shape may be asked for
// on top), his origin in one (`stand`), a place no eye sees (`hidden`), a place with a clear shot
// at a mark (`sight`). A thing worked from a distance is touched and `seen`: a switch on the far
// side of a wall is not got at. What is passed on the way down a fall or up a ladder is touched
// too.
//
// SPREAD OUT. `find` answers at once. A first look round a large level takes a while: `begin` and
// then `work` with so many places a frame do the same search in pieces, and begin again by
// themselves if the level changed meanwhile. A goal that can not be got to costs a look at
// everything only once: the memory keeps which places hang together until something moves.
//
// WHAT SHUTS IT OFF (`way_barred`): the same search with every bar of the level let through at a
// high price. The bars on the cheapest such way, in order, are what he must open.
//
// The same past gives the same way: nothing here asks a clock or a die.
//
// ge:summary A way through any level felt out with the player's body: search, goals, what bars it
// ge:keywords way way-finding pathfinder path search a-star no-bot-map level-as-it-is way_search
// ge:keywords way_goal way way_pace cover hidden sight barrier shut-off locked-door dive breath
// ge:keywords weak hurting-fall spread-over-frames way_barred
// ge:skill shooterbots bots
// ge:test tests/shooterbots_way_test.cpp
#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

#include "ai/path.hpp"
#include "shooterbots/way_look.hpp"
#include "shooterbots/way_memory.hpp"

namespace ge::shooterbots {

inline constexpr float kHurtSeconds = 12;    // what losing all his health is held to be worth
inline constexpr float kBreathShare = 0.8f;  // of his air a dive may use
inline constexpr float kBarSeconds = 600;    // a bar's price when they are let through

enum class WayAim : uint8_t { touch, stand, hidden, sight };

// A place he has found he does not get to, though it looks as if he could: no leg that ends within
// `across` of it is taken, or no leap, when it was a leap that kept missing it.
struct WayShun {
  Vec3f at;
  float across = 12;
  bool leaps = false;
};

struct WayGoal {
  WayAim aim = WayAim::touch;
  Vec3f lo, hi;  // touch, stand: the box
  // touch: the thing's true shape, asked of a body at `at` once its box is met. Null: the box is
  // it.
  bool (*shape)(const void* ctx, Vec3f at, WayPose pose) = nullptr;
  const void* ctx = nullptr;
  bool seen = false;                   // touch: and a clear line from his eyes to the box
  std::span<const Vec3f> eyes;         // hidden: from these,
  float spare = 20;                    // and so far past each shoulder, for he stops a little off
  Vec3f mark;                          // sight: a clear line to this, from
  float nearest = 0, furthest = 8192;  // between so near and so far
  // And no way longer than this: what is too far off to be got to in it is not looked at, so a
  // goal out of reach is given up sooner.
  float most_s = kWayNever;
  // What experience has taught him: ends that did not serve, each with everything `apart` round
  // it, and places he does not get to. The spans live as long as the goal.
  std::span<const Vec3f> in_vain;
  float apart = 28;
  std::span<const WayShun> shuns;
};

// His origin within `across` and `up` of a spot.
WayGoal way_to_spot(Vec3f at, float across = 8, float up = 12);
// His body against a box.
WayGoal way_to_box(Vec3f lo, Vec3f hi);

struct WayPace {
  Vec3f at;
  WayGait gait = WayGait::start;  // how he comes here from the step before
  Vec3f corner;                   // see WayLeg
  float into_x = 0, into_y = 0;
  float seconds = 0, harm = 0, speed = 0;
  int32_t thing = -1;  // the zone or carry gone through on the way here
  bool barred = false;
  uint16_t marks = 0;  // the place's (kWayTight, kWayBrink, kWayWet ...)
};

struct Way {
  bool found = false;
  std::vector<WayPace> steps;  // where he is first; empty when none was found
  double seconds = 0;
  float harm = 0;
  size_t opened = 0;  // places the search took up
};

class WaySearch {
 public:
  explicit WaySearch(WayMemory& memory) : memory_(memory) {}

  // The whole search at once. `health` is his, in the measure of `WayWalker::fall_harm`.
  const Way& find(const WayLevel& level, Vec3f from, const WayGoal& goal, float health = 100);

  // The same in pieces: at most `places` taken up a call. True: it is done, `way()` holds it. The
  // goal's spans must live until then.
  void begin(const WayLevel& level, Vec3f from, const WayGoal& goal, float health = 100);
  bool work(const WayLevel& level, size_t places);
  [[nodiscard]] const Way& way() const { return way_; }
  [[nodiscard]] const WayWalker& body() const { return memory_.body(); }

 private:
  struct Seen {
    float cost = 0;
    float under = 0;    // how long he has been without air
    int32_t from = -1;  // the node before
    int32_t leg = -1;   // and which of its legs
    uint32_t stamp = 0;
  };
  Seen& node(int32_t n);
  [[nodiscard]] const WayPlace& place_of(int32_t n) const {
    return n == 0 ? start_.at : memory_.place(n - 1);
  }
  [[nodiscard]] std::span<const WayLeg> legs_of(int32_t n) const {
    return n == 0 ? std::span<const WayLeg>(start_.legs) : memory_.legs(n - 1);
  }
  void restart(const WayLevel& level);
  void open(const WayLevel& level, int32_t n);
  [[nodiscard]] float left(Vec3f at) const;
  [[nodiscard]] bool met(const WayLevel& level, int32_t n);
  [[nodiscard]] bool touches(Vec3f at, WayPose pose) const;
  [[nodiscard]] bool shut_off() const;
  [[nodiscard]] bool shunned(Vec3f at, WayGait gait) const;
  void trace_back(int32_t n);
  void exhausted();

  WayMemory& memory_;
  WayLook::Start start_;
  bool done_ = true;
  Vec3f from_;
  WayGoal goal_;
  float health_ = 100;
  float carry_near_ = 0;
  std::vector<Vec3f> carries_;
  uint32_t stamp_ = 0, revision_ = 0;
  std::vector<Seen> seen_;
  ge::ai::Heap queue_;
  Way way_;
  // The last look at everything: the places that hang together, while nothing moves.
  std::vector<bool> whole_;
  uint32_t whole_revision_ = 0;
  float whole_health_ = -1;
  bool short_of_air_ = false;
};

struct WayBars {
  bool reached = false;         // with the bars let through he gets there
  std::vector<int32_t> things;  // the bars on the way, the first he comes to first
  Way way;                      // that way
};
WayBars way_barred(const WayLevel& level, const WayWalker& body, Vec3f from, const WayGoal& goal,
                   float health = 100);
// The same for whoever asks often, with a search of his own whose memory lasts from call to call:
// `search` and its memory are asked nothing else. The bars of `walls` are let through for nobody
// (what opens them is known to be out of reach): when those change from one call to the next, clear
// the memory.
WayBars way_barred(const WayLevel& level, WaySearch& search, Vec3f from, const WayGoal& goal,
                   float health, std::span<const int32_t> walls);

// The same question spread out, for a level too large to be looked over between two frames.
class WayBarAsk {
 public:
  // `search`, its memory and the goal's spans must live until it is answered or begun anew.
  void begin(const WayLevel& level, WaySearch& search, Vec3f from, const WayGoal& goal,
             float health, std::span<const int32_t> walls);
  // At most `places` more. True: `bars` holds the answer.
  bool work(const WayLevel& level, size_t places);
  // Enough of it: what was asked for counts as out of reach.
  void give_up() { search_ = nullptr; }
  [[nodiscard]] const WayBars& bars() const { return bars_; }
  [[nodiscard]] size_t opened() const;  // places taken up so far

 private:
  [[nodiscard]] WayLevel let_through(const WayLevel& level);
  WaySearch* search_ = nullptr;
  std::vector<int32_t> walls_;
  std::vector<WayZone> zones_;
  WayBars bars_;
};

}  // namespace ge::shooterbots
