// LOOKING ROUND FROM A PLACE: every leg a body can go from where it stands, felt out by sweeping it
// over the level as it is now (way_level.hpp), with the body's own numbers for what it can do.
//
// ON FOOT, to the eight columns round him (way_look.cpp): lifted a step, across, down to the floor.
// Where he does not get through so, the same without the lift (a beam overhead), then stooped. A
// floor within a step makes a walk, a lower one a fall, and a slope past his footing (its normal
// under `WayWalker::floor`) a slide. Not through at all: up by his jump's height, across and down,
// a hop.
//
// A GAP HARDLY WIDER THAN HE IS seldom lies on a column's middle. Where the way straight on is shut
// to his body but open to a bare line, the walls to either side of that line are felt for just
// past where his body was stopped, and the spot square before the gap's own middle becomes a place,
// held to exactly (`kWayTight`); from there he goes straight on. The same finds a hole in a floor
// hardly wider than he is.
//
// THROUGH THE AIR (way_leap.cpp), where the floor beside him ends: his jump is flown at four
// speeds, from a standing hop off to nearly his full run (as far as the floor behind him gives him
// the run-up), along the curve his own gravity makes. Where it comes down on floor he can stay on
// is a leap, whether that is over a gap, onto the next crate or onto a floor far below.
//
// ON LADDERS (way_ladder.cpp), of any facing: up the rungs to the first floor over their top and to
// each floor beside them on the way; and, over an edge, down onto rungs under it.
//
// IN WATER (way_water.cpp): two columns at a time, up and down by the same, up to the air, out onto
// a floor or a bank. An opening he fits only at one height, or off his column's middle, is come to
// by the very spot before it (`kWayTight` again). Wide, deep water is felt out along its top and
// its floor only. Lava and slime are never gone into; one who
// stands in them gets out.
//
// Each leg's time is its length at the speed it is gone at, and what a mishap there is likely to
// cost him, in seconds (`kSpare` and the rest below).
//
// ge:summary Looking round from a place: the legs a body can go, felt by sweeps over the level
// ge:keywords way look-round stride stoop hop fall slide gap tight leap arc ladder climb descend
// ge:keywords swim bank zone carry brink way_look
// ge:skill shooterbots
// ge:test tests/shooterbots_way_test.cpp
#pragma once

#include <vector>

#include "shooterbots/way_memory.hpp"

namespace ge::shooterbots {

// What the dangers of a leg are held to be worth, seconds.
inline constexpr float kSpareWall = 0.02f;   // beside a wall: he catches on it
inline constexpr float kSpareBrink = 0.12f;  // beside a deep or burning drop
inline constexpr float kSpareHop = 0.25f, kSpareLeap = 0.6f, kSpareFall = 0.15f, kSpareClimb = 0.4f;
inline constexpr float kSpareCorner = 1.5f;  // a landing with nothing under his middle
inline constexpr float kSlopeTimes = 5;      // a floor less than sure: this many times the time
inline constexpr float kUnderTimes = 1.5f;   // swimming with the head under

// Whether a body going straight from a to b goes through the zone.
bool way_crosses(const WayLevel& level, const WayWalker& body, const WayZone& zone,
                 ge::shooter::Vec3f a, ge::shooter::Vec3f b, WayPose pose);

class WayLook {
 public:
  WayLook(const WayLevel& level, WayMemory& memory);

  // Looks round from the place and keeps what was found in the memory.
  void look(int32_t place);
  // Where he is, which need not be a place at all: falls him to his floor, or lifts him to the
  // water's top, and looks round from there. False: there is no floor under him.
  struct Start {
    WayPlace at;
    std::vector<WayLeg> legs;
  };
  bool start(Vec3f from, Start& out);

  // A spot in the water he is to come to: a place of its own, with the ways to it that he would
  // take from it. In open water his places stand too far apart to meet it by themselves.
  void meet(Vec3f spot);

  // What stands at a spot: whether he swims there, and his marks for it.
  [[nodiscard]] uint16_t marks_at(Vec3f at, WayPose pose);

 private:
  // A body come down on something.
  struct Landing {
    bool ok = false;
    Vec3f at;
    Vec3f normal;
    WayPose pose = WayPose::stand;
    WayTouch met;  // what stopped it across, when it did not get there
  };
  struct Ladder {
    Vec3f at;        // his origin against the rungs
    Vec3f into;      // level, toward the face
    float lean = 0;  // how far the face draws back for each unit up it
  };

  WayTouch sweep(Vec3f from, Vec3f to, WayPose pose);
  [[nodiscard]] bool fits(Vec3f at, WayPose pose) { return sweep(at, at, pose).free(); }
  [[nodiscard]] WayLiquid liquid(Vec3f p) const { return level_.liquid(level_.ctx, p); }
  [[nodiscard]] bool swims(Vec3f at) const {
    return liquid(at + Vec3f{0, 0, body_.waist}) == WayLiquid::water;
  }
  [[nodiscard]] bool burns(Vec3f at) const {
    return liquid(at + Vec3f{0, 0, body_.mins.z + 2}) == WayLiquid::burning;
  }
  // The origin of one resting at the top of the water that `under` lies in and `over` lies above.
  [[nodiscard]] float top_of_water(Vec3f under, float over) const;

  void round(WayPlace p);  // every leg from it
  void finish(const WayPlace& p);
  // Keeps a leg to there, in the place of a dearer one to the same place. Null: it was not kept.
  WayLeg* add(const Vec3f& to, uint16_t marks, WayGait gait, float seconds, float harm,
              Vec3f corner);

  // On foot.
  void on_foot(int way);
  Landing across(Vec3f to, float lift, WayPose pose, float down);
  bool treads(const Landing& l);
  bool take(const Landing& l, WayGait gait);
  void gap(Vec3f dir, float drop_to);
  bool gap_at(Vec3f dir, float deep, float drop_to);
  void strip(Vec3f dir, const Landing& l);
  bool stand_aside(Vec3f dir, float aside, float drop_to);
  void hop(Vec3f to);
  bool has_middle(Vec3f at);

  // Through the air.
  void leaps(Vec3f dir);
  bool fly(Vec3f dir, float speed);

  // Ladders.
  bool rungs_ahead(Vec3f at, Vec3f dir, float reach, Ladder& out);
  void climb(const Ladder& l);
  void descend(Vec3f dir);

  // Water.
  void in_water();
  void swim_to(Vec3f to, uint16_t tight);
  void opening(Vec3f dir);
  bool open_water(float& floor, float& top);
  void across_open(float floor, float top);
  void bank(Vec3f to);

  void rides();

  const WayLevel& level_;
  WayMemory& memory_;
  const WayWalker& body_;
  // The place being looked round from.
  WayPlace p_;
  int32_t self_ = -1;
  std::vector<WayLeg> legs_;
  uint16_t marks_ = 0;
  Vec3f lo_, hi_;
  float raised_[2] = {-1, -1};  // how far he can be lifted here: a step, a jump (-1: not felt yet)
  int walled_ = 0;              // ways round him that are shut
};

}  // namespace ge::shooterbots
