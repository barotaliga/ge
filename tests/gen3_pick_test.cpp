// Tests: what a client is sent (kits/gen3/pick.hpp).
// The flag word's bars, sent to everyone, portals with and without a range, camera mode, both
// kinds of stand-in, entities sent unseen, the cap, the areas' mask and the client's own entity.
//
// ge:summary Test: the snapshot pick's flags, portals, camera, stand-ins, unseen sends and cap
// ge:keywords test pick snapshot-entities portal camera stand-in master sent-unseen cap
// ge:skill gen3 testing
#include <cstdint>
#include <span>
#include <vector>

#include "check.hpp"
#include "gen3/pick.hpp"

namespace {

using ge::gen3::Picked;
using ge::gen3::PickEnt;
using ge::gen3::PickEye;
using ge::gen3::PickRules;
using ge::shooter::Vec3f;
using Numbers = std::vector<int32_t>;

constexpr int32_t kNobody = 0x1, kOne = 0x2, kAllButOne = 0x4, kMask = 0x8, kEveryone = 0x10,
                  kPortal = 0x20, kStandIn = 0x40, kStandInMany = 0x80;

PickRules rules_of(bool range, bool unseen, int cap = 0) {
  PickRules r;
  r.flags = {kNobody, kOne, kAllButOne, kMask, kEveryone, kPortal, kStandIn, kStandInMany};
  r.portal_range = range;
  r.unseen = unseen;
  r.cap = cap;
  return r;
}

// A world on a line: an eye sees the entities within 100 units of it in x; area n's bit is
// cleared by an eye at x = 1000 n.
struct Line {
  std::vector<PickEnt> ents;
  PickEnt& add(float x) {
    PickEnt e;
    e.linked = true;
    e.origin = {x, 0, 0};
    ents.push_back(e);
    return ents.back();
  }
};
struct LineLook {
  const Line& line;
  Vec3f eye(Vec3f at) const { return at; }
  bool sees(Vec3f e, int32_t n) const {
    const float d = line.ents[size_t(n)].origin.x - e.x;
    return d > -100 && d < 100;
  }
  int show(Vec3f e, std::span<uint8_t> mask) const {
    const int area = int(e.x / 1000);
    mask[0] &= uint8_t(~(1u << area));
    return 1;
  }
};

Picked pick(const Line& line, const PickRules& rules, PickEye eye) {
  Picked out;
  uint8_t areas[4] = {};
  const auto read = [&line](int32_t n) { return line.ents[size_t(n)]; };
  ge::gen3::sight_pick(rules, eye, int32_t(line.ents.size()), read, LineLook{line}, areas, out);
  out.area_bytes = areas[0];  // the mask itself, for the tests
  return out;
}

PickEye at(float x, int32_t self = -1, bool camera = false) {
  PickEye e;
  e.at = {x, 0, 0};
  e.self = self;
  e.camera = camera;
  return e;
}

TEST(seen_entities_are_listed_in_order_and_the_own_entity_never) {
  Line w;
  w.add(50);                 // 0
  w.add(500);                // 1: unseen
  w.add(-50);                // 2
  w.add(0);                  // 3: the client's own
  w.add(10).linked = false;  // 4
  const Picked p = pick(w, rules_of(false, false), at(0, 3));
  CHECK(p.numbers == (Numbers{0, 2}));
  CHECK(p.eyes == 1);
  CHECK(p.area_bytes == 0xfe);
  CHECK(p.unseen.empty());
}

TEST(the_flag_word_bars_and_broadcasts) {
  Line w;
  w.add(0).flags = kNobody;  // 0
  w.add(0).flags = kOne;     // 1: to client 7
  w.ents.back().single_client = 7;
  w.add(0).flags = kOne;  // 2: to client 5
  w.ents.back().single_client = 5;
  w.add(0).flags = kAllButOne;  // 3: not to 5
  w.ents.back().single_client = 5;
  w.add(0).flags = kMask;  // 4: clients 5 and 6
  w.ents.back().single_client = (1 << 5) | (1 << 6);
  w.add(0).flags = kMask;  // 5: client 4
  w.ents.back().single_client = 1 << 4;
  w.add(9999).flags = kEveryone;            // 6: far off, sent anyway
  w.add(9999).flags = kEveryone | kNobody;  // 7
  const Picked p = pick(w, rules_of(false, false), at(0, 5));
  CHECK(p.numbers == (Numbers{2, 4, 6}));
  // A client numbered 32 or more is in no mask.
  CHECK(pick(w, rules_of(false, false), at(0, 40)).numbers == (Numbers{3, 6}));
}

TEST(portals_add_eyes_with_and_without_a_range) {
  Line w;
  PickEnt& door = w.add(50);  // 0: a portal looking at x = 3000
  door.flags = kPortal;
  door.far = {3000, 0, 0};
  door.portal_range = 40;        // the eye is 50 away
  w.add(3050);                   // 1: seen only through the portal
  PickEnt& again = w.add(3020);  // 2: a portal met there, looking at 5000
  again.flags = kPortal;
  again.far = {5000, 0, 0};
  w.add(5010);  // 3
  // No range: looked through at once, and on through the second.
  Picked p = pick(w, rules_of(false, false), at(0));
  CHECK(p.numbers == (Numbers{0, 1, 2, 3}));
  CHECK(p.eyes == 3);
  CHECK(p.area_bytes == uint8_t(0xFFu ^ (1u | 8u | 32u)));
  // With a range the first portal is listed but not looked through.
  p = pick(w, rules_of(true, false), at(0));
  CHECK(p.numbers == (Numbers{0}));
  CHECK(p.eyes == 1);
  w.ents[0].portal_range = 60;
  CHECK(pick(w, rules_of(true, false), at(0)).numbers == (Numbers{0, 1, 2, 3}));
}

TEST(camera_mode_sees_only_through_portals) {
  Line w;
  w.add(10);                   // 0: beside the eye, not sent
  PickEnt& cam = w.add(9000);  // 1: a portal out of sight, listed and looked through anyway
  cam.flags = kPortal;
  cam.far = {2000, 0, 0};
  w.add(2010);                    // 2
  w.add(7000).flags = kEveryone;  // 3: not from the first eye; not from the camera's either...
  const Picked p = pick(w, rules_of(false, true), at(0, -1, true));
  // ...but sent to everyone, so the camera's walk lists it.
  CHECK(p.numbers == (Numbers{1, 2, 3}));
  CHECK(p.eyes == 2);
}

TEST(stand_ins_list_their_masters_never_themselves) {
  Line w;
  PickEnt& one = w.add(0);  // 0: stands in for 2
  one.flags = kStandIn;
  one.master = 2;
  w.add(9000);  // 1: names 3 as master
  w.ents.back().master = 3;
  w.add(9000);               // 2: the single kind's master, far off
  PickEnt& many = w.add(0);  // 3: stands in for every entity naming it
  many.flags = kStandInMany;
  w.add(9000);  // 4: names 3, sent to nobody
  w.ents.back().master = 3;
  w.ents.back().flags = kNobody;
  w.add(9000);  // 5: names 3, sent to one other client: still sent
  w.ents.back().master = 3;
  w.ents.back().flags = kOne;
  w.ents.back().single_client = 9;
  const Picked p = pick(w, rules_of(false, false), at(0, 7));
  CHECK(p.numbers == (Numbers{1, 2, 5}));
}

TEST(entities_the_game_names_are_sent_unseen_when_the_rules_ask) {
  Line w;
  w.add(5000).unseen = true;  // 0
  w.add(5000);                // 1
  PickEnt& s = w.add(0);      // 2: a stand-in, seen, but sent unseen itself
  s.flags = kStandIn;
  s.master = 1;
  s.unseen = true;
  w.add(5000).unseen = true;  // 3: sent to nobody stays unsent
  w.ents.back().flags = kNobody;
  const Picked p = pick(w, rules_of(false, true), at(0));
  CHECK(p.numbers == (Numbers{0, 1, 2}));
  CHECK(p.unseen == (Numbers{0, 2}));
  CHECK(pick(w, rules_of(false, false), at(0)).numbers == (Numbers{1}));
}

TEST(the_cap_keeps_the_lowest_numbers_and_counts_the_rest) {
  Line w;
  for (int i = 0; i < 6; i++) w.add(float(i));
  const Picked p = pick(w, rules_of(false, false, 4), at(0));
  CHECK(p.numbers == (Numbers{0, 1, 2, 3}));
  CHECK(p.kept_back == 2);
}

}  // namespace
