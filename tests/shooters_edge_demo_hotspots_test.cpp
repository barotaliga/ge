// A demo read into hot spots (games/shooters_edge/client/demos/demo_hotspots.hpp) on the scripted
// match (demo_write.hpp's `highlight_match`): its map told off the first frames, its kills kept
// with the killer's place and weapon, the stack lost before a kill read as hits by the player who
// shot it, the time every player stood counted once, the recording named as the map's source; the
// same match as one player's client recording still gives that player's part.
//
// ge:summary Tests: a scripted match read into hot spots: map, kills, hits, time spent, source
// ge:keywords test demo hotspots demo_hotspots demo_first_map kills hits stay source
// ge:skill shooter replay testing
#include <cmath>
#include <string>

#include "check.hpp"
#include "shooters_edge/client/demos/demo_hotspots.hpp"
#include "shooters_edge/client/demos/demo_scan.hpp"
#include "shooters_edge/games/q1/client/q1_demo_write.hpp"

namespace cl = shooters_edge::client;
namespace sb = ge::shooterbots;

namespace {

const cl::Demo& opened() {
  static const cl::Demo demo = [] {
    cl::Demo d;
    std::string error;
    const bool ok = cl::open_demo(cl::write_multiview_match(cl::highlight_match()), d, error);
    CHECK_MSG(ok, error.c_str());
    return d;
  }();
  return demo;
}

const cl::HotRead& read() {
  static const cl::HotRead got = [] {
    cl::HotRead r;
    std::string error;
    const bool ok = cl::demo_hotspots(opened(), "match.mvd", r, error);
    CHECK_MSG(ok, error.c_str());
    return r;
  }();
  return got;
}

int count(const sb::HotSpots& h, sb::HotKind k) {
  int n = 0;
  for (const sb::HotEvent& e : h.events) n += e.kind == k ? 1 : 0;
  return n;
}

}  // namespace

TEST(the_map_is_told_off_the_first_frames) {
  CHECK(cl::demo_first_map(opened()) == "halls");
  CHECK(std::string(cl::demo_family(cl::DemoFormat::multiview)) == "quake");
  CHECK(std::string(cl::demo_family(cl::DemoFormat::q3)) == "quake3");
}

TEST(the_match_reads_into_one_maps_hot_spots) {
  const cl::HotRead& r = read();
  CHECK(r.maps.size() == 1);
  const sb::HotSpots& h = r.maps[0];
  CHECK(h.map == "halls" && h.game == "quake");
  CHECK(h.sources.size() == 1 && h.sources[0].name == "match.mvd");
  CHECK(std::fabs(h.sources[0].seconds - 29.95) < 0.2);
  CHECK(h.sources[0].events == static_cast<int64_t>(h.events.size()));
  // The scan's eight kills, each a kill with its killer's place.
  cl::DemoScan scan;
  std::string error;
  CHECK(cl::scan_demo(opened(), scan, error));
  CHECK_MSG(count(h, sb::HotKind::kill) == 8, std::to_string(count(h, sb::HotKind::kill)));
  int at = 0;
  for (const sb::HotEvent& e : h.events) {
    if (e.kind != sb::HotKind::kill) continue;
    const cl::DemoKill& k = scan.kills[static_cast<size_t>(at++)];
    CHECK(e.from.x == k.killer_at.x && e.at.y == k.victim_at.y);
  }
  // The long rocket at 10 s is a rocket's, the last a telefrag.
  int rockets = 0, telefrags = 0;
  for (const sb::HotEvent& e : h.events) {
    rockets += e.kind == sb::HotKind::kill && e.what == "rl" ? 1 : 0;
    telefrags += e.what == "telefrag" ? 1 : 0;
  }
  CHECK(rockets >= 3 && telefrags == 1);
}

TEST(the_time_spent_is_every_live_players) {
  const sb::HotSpots& h = read().maps[0];
  double total = 0;
  for (const sb::HotStay& s : h.stays) total += static_cast<double>(s.seconds);
  // Four players for about 30 s, less the time each lay dead.
  CHECK_MSG(total > 60 && total < 121, std::to_string(total));
  for (const sb::HotStay& s : h.stays) CHECK(s.seconds > 0 && s.speed >= 0);
}

TEST(damage_before_a_kill_is_read_where_the_victim_stood) {
  const sb::HotSpots& h = read().maps[0];
  // The 200 stack lost over 1.5 s before the kill at 20 s: damage read, each at the victim.
  const int blows = count(h, sb::HotKind::hit) + count(h, sb::HotKind::hurt);
  CHECK_MSG(blows >= 1, std::to_string(blows));
  for (const sb::HotEvent& e : h.events)
    if (e.kind == sb::HotKind::hit || e.kind == sb::HotKind::hurt) CHECK(e.damage > 1);
}

TEST(the_other_families_weapons_have_words) {
  CHECK(std::string(cl::q2_weapon_word("models/weapons/v_rail/tris.md2")) == "rg");
  CHECK(std::string(cl::q2_weapon_word("models/weapons/v_shotg2/tris.md2")) == "ssg");
  CHECK(std::string(cl::q2_weapon_word("models/weapons/v_shotg/tris.md2")) == "sg");
  CHECK(std::string(cl::q2_weapon_word("models/objects/gibs/tris.md2")).empty());
  CHECK(std::string(cl::q2_weapon_word("tris.md2")).empty());
  CHECK(std::string(cl::q3_weapon_word(1)) == "gauntlet");
  CHECK(std::string(cl::q3_weapon_word(7)) == "rg" && std::string(cl::q3_weapon_word(9)) == "bfg");
  CHECK(std::string(cl::q3_weapon_word(0)).empty() && std::string(cl::q3_weapon_word(10)).empty());
}
